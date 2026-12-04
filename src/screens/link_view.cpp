#include "screens/link_view.hpp"

#include <cstdarg>
#include <cstdio>
#include <ctime>

extern "C" {
#include "sync_config.h"
#include "sync_queue.h"
#include "ui_utils.h"
}

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

namespace {

// While syncing, the copy loop owns the frame: redrawing a percentage 60 times a second would
// spend a good third of the wall time in the renderer instead of in the transfer.
constexpr uint32_t kSyncRedrawMs = 250;

std::string format(const char* pattern, ...) __attribute__((format(printf, 1, 2)));

std::string format(const char* pattern, ...) {
    char buffer[512];
    va_list args;
    va_start(args, pattern);
    vsnprintf(buffer, sizeof(buffer), pattern, args);
    va_end(args);
    return buffer;
}

std::string plural(int n, const char* singular, const char* pluralForm) {
    return format("%d %s", n, n > 1 ? pluralForm : singular);
}

void setState(LinkPresentation& view, const char* word, const char* chip, ThemeRole role) {
    view.word = word;
    view.chip = chip;
    view.role = role;
    view.look = role == THEME_ROLE_STATUS_ERROR     ? ChipLook::Error
                : role == THEME_ROLE_STATUS_SUCCESS ? ChipLook::Success
                                                    : ChipLook::Pill;
}

std::string formatWhen(int time) {
    const time_t t = time;
    char when[32];
    strftime(when, sizeof(when), "%d/%m at %H:%M", localtime(&t));
    return when;
}

void describeChecked(int index, LinkPresentation& view) {
    const LinkCheck* check = sync_queue_check(index);
    if (!check->ok) {
        setState(view, "Error", "ERROR", THEME_ROLE_STATUS_ERROR);
        view.detail     = check->message;
        view.detailRole = THEME_ROLE_STATUS_ERROR;
    } else if (check->to_copy_count == 0 && check->to_delete_count == 0) {
        setState(view, "Up to date", "UP TO DATE", THEME_ROLE_STATUS_SUCCESS);
        view.detail  = "Nothing to copy";
        view.percent = 100;
    } else {
        // Just "there is something to do"; the counts and what mirror mode would delete are on
        // the detail page
        setState(view, "New", "NEW", THEME_ROLE_SECONDARY);
        view.detail = plural(check->to_copy_count, "file to copy", "files to copy");
        if (check->to_delete_count > 0) view.detail += " · " + plural(check->to_delete_count, "to delete", "to delete");
        view.detailRole = THEME_ROLE_PRIMARY;
        view.right      = formatBytes(check->to_copy_bytes);
    }
}

void describeSyncing(LinkPresentation& view) {
    const SyncState state = sync_engine_state();
    const SyncProgress p  = sync_engine_progress();
    setState(view, "", "SYNCING", THEME_ROLE_SECONDARY);
    if (state != SYNC_STATE_COPYING && state != SYNC_STATE_DELETING) {
        view.word   = "Connecting…";
        view.detail = "Connecting…";
        return;
    }
    // Progress by volume of data only: files vary wildly in size, and deletions cost no transfer
    // at all, so they stay out of the percentage (deleting means 100 %)
    int percent = 100;
    if (state == SYNC_STATE_COPYING && p.to_copy_bytes > 0) {
        percent = static_cast<int>(p.bytes_done * 100 / p.to_copy_bytes);
        if (percent > 100) percent = 100;
    }
    view.percent    = percent;
    view.word       = format("%d%%", percent);
    view.right      = format("%d %%", percent);
    view.left       = format("%d / %d files", p.files_done, p.to_copy_count);
    view.detail     = state == SYNC_STATE_DELETING ? "Deleting files missing remotely"
                      : p.current_file[0]          ? p.current_file
                                                   : "Copying…";
    view.detailRole = THEME_ROLE_PRIMARY;
}

void describeSynced(int index, LinkPresentation& view) {
    // A finished link says whether it worked; the counts are on the detail page, next to the
    // errors that explain them
    const LinkState* last = sync_queue_last(index);
    if (last->status == LINK_STATUS_ERROR) {
        setState(view, "Failed", "FAILED", THEME_ROLE_STATUS_ERROR);
        view.detail     = last->error_count > 0 ? last->errors[0].reason : "failed";
        view.detailRole = THEME_ROLE_STATUS_ERROR;
    } else if (last->status == LINK_STATUS_CANCELLED) {
        setState(view, "Cancelled", "CANCELLED", THEME_ROLE_SECONDARY);
        view.detail = "Cancelled · " + plural(last->files_copied, "file copied", "files copied");
    } else if (last->status == LINK_STATUS_PARTIAL) {
        setState(view, "Partial", "PARTIAL", THEME_ROLE_STATUS_ERROR);
        view.detail     = "Synced with " + plural(last->error_total, "error", "errors");
        view.detailRole = THEME_ROLE_STATUS_ERROR;
        view.percent    = 100;
    } else if (last->files_copied == 0 && last->files_deleted == 0) {
        setState(view, "Up to date", "UP TO DATE", THEME_ROLE_STATUS_SUCCESS);
        view.detail  = "Nothing to copy";
        view.percent = 100;
    } else {
        setState(view, "Done", "DONE", THEME_ROLE_STATUS_SUCCESS);
        view.detail  = plural(last->files_copied, "file copied", "files copied");
        view.percent = 100;
    }
}

bool paused             = false;
uint32_t generation     = 1;
uint32_t lastSyncRedraw = 0;
bool changeWaiting      = false;

}  // namespace

std::string formatBytes(long long bytes) {
    char text[32];
    UI_formatBytes(bytes, text, sizeof(text));
    return text;
}

PendingDeletes describePendingDeletes(int index) {
    PendingDeletes deletes;
    std::string names;
    int links = 0;
    for (int i = 0; i < sync_config_link_count(); i++) {
        if (index >= 0 && i != index) continue;
        const Link* link = sync_config_link_get(i);
        // Only a mirror link deletes, and only a check says how much: a link that failed its
        // check or was not checked shows no figure (its sync checks again, and deletes only
        // after every copy succeeded)
        if (link->config_error[0] || link->mode != LINK_MODE_MIRROR) continue;
        if (sync_queue_phase(i) != LINK_PHASE_CHECKED) continue;
        const LinkCheck* check = sync_queue_check(i);
        if (!check->ok || check->to_delete_count <= 0) continue;
        deletes.files += check->to_delete_count;
        if (links++ > 0) names += ", ";
        names += format("%s (%d)", link->name, check->to_delete_count);
    }
    if (deletes.files == 0) return deletes;
    const std::string files = plural(deletes.files, "local file", "local files");
    if (links == 1 && index >= 0)
        deletes.message = format("Mirror mode will delete %s from “%s”, missing on the server.", files.c_str(),
                                 sync_config_link_get(index)->name);
    else
        deletes.message = format("Mirror mode will delete %s, missing on the server: %s.", files.c_str(), names.c_str());
    return deletes;
}

std::string describeLastSync(const LinkState& last) {
    if (last.status == LINK_STATUS_NEVER) return "Never synced";
    return "Last sync " + formatWhen(last.time) + (link_state_failed(&last) ? " · failed" : "");
}

LinkPresentation describeLink(int index) {
    LinkPresentation view;
    const Link* link = sync_config_link_get(index);
    view.left        = describeLastSync(*sync_queue_last(index));

    if (link->config_error[0]) {
        setState(view, "Invalid", "INVALID", THEME_ROLE_STATUS_ERROR);
        view.detail     = link->config_error;
        view.detailRole = THEME_ROLE_STATUS_ERROR;
        return view;
    }
    switch (sync_queue_phase(index)) {
        case LINK_PHASE_IDLE:
            setState(view, "Not checked", "NOT CHECKED", THEME_ROLE_SECONDARY);
            view.detail = "Not checked yet";
            break;
        case LINK_PHASE_CHECK_PENDING:
        case LINK_PHASE_SYNC_PENDING:
            setState(view, "Waiting", "WAITING", THEME_ROLE_SECONDARY);
            view.detail = "Waiting for its turn";
            break;
        case LINK_PHASE_CHECKING:
            setState(view, "Checking…", "CHECKING", THEME_ROLE_SECONDARY);
            view.detail = "Comparing both sides…";
            break;
        case LINK_PHASE_CHECKED: describeChecked(index, view); break;
        case LINK_PHASE_SYNCING: describeSyncing(view); break;
        case LINK_PHASE_SYNCED: describeSynced(index, view); break;
        case LINK_PHASE_SYNC_CANCELLED:
            setState(view, "Cancelled", "CANCELLED", THEME_ROLE_SECONDARY);
            view.detail = "The run was cancelled before this link";
            break;
    }
    return view;
}

void QueueTicker::tick() {
    if (!paused && sync_queue_tick()) changeWaiting = true;
    if (!changeWaiting) return;
    // Anything but a sync in progress (a check finishing, the run ending) is a one-off change and
    // shows right away
    const uint32_t now = SDL_GetTicks();
    if (sync_queue_mode() == QUEUE_SYNCING && now - lastSyncRedraw < kSyncRedrawMs) return;
    lastSyncRedraw = now;
    changeWaiting  = false;
    generation++;
}

void QueueTicker::setPaused(bool newPaused) {
    paused = newPaused;
}

uint32_t QueueTicker::getGeneration() {
    return generation;
}

void QueueTicker::bump() {
    generation++;
}
