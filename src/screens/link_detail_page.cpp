#include "screens/link_detail_page.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#include "screens/link_view.hpp"
#include "ui/confirm_dialog_page.hpp"
#include "ui/view/chip_view.hpp"
#include "ui/view/multiline_text_view.hpp"
#include "ui/view/screen_view.hpp"
#include "ui/view/scroll_view.hpp"
#include "ui/view/text_view.hpp"
#include "ui_fonts.h"
#include "ui_theme.h"

extern "C" {
#include "sync_config.h"
#include "sync_queue.h"
}

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

using namespace input;

namespace {

constexpr const char* kControlsHint[] = {"START", "CONTROLS", nullptr};
constexpr const char* kSyncBack[]     = {"A", "SYNC", "B", "BACK", nullptr};
constexpr const char* kRetryBack[]    = {"A", "RETRY", "B", "BACK", nullptr};
constexpr const char* kBack[]         = {"B", "BACK", nullptr};

constexpr ControlHelp kControls[] = {
    {"A", "Sync this link (retry)"},
    {"B", "Back to the links"},
    {"UP/DOWN", "Scroll"},
    {nullptr, nullptr},
};
constexpr PageHelp kHelp = {"Link detail", kControls};

const char* statusLabel(LinkStatus status) {
    switch (status) {
        case LINK_STATUS_NEVER: return "never";
        case LINK_STATUS_OK: return "succeeded";
        case LINK_STATUS_PARTIAL: return "partial";
        case LINK_STATUS_ERROR: return "failed";
        case LINK_STATUS_CANCELLED: return "cancelled";
    }
    return "";
}

std::string format(const char* pattern, ...) __attribute__((format(printf, 1, 2)));

std::string format(const char* pattern, ...) {
    char buffer[640];
    va_list args;
    va_start(args, pattern);
    vsnprintf(buffer, sizeof(buffer), pattern, args);
    va_end(args);
    return buffer;
}

/** One line of the detail: a label (or none, under the value above) and its value. */
struct DetailLine {
    std::string label;
    std::string text;
    ThemeRole role = THEME_ROLE_PRIMARY;
    bool gap       = false;  ///< a blank separator before the next section
};

/** The lines of a link, in the order of the old screen: the check, the last sync, the config. */
std::vector<DetailLine> buildLines(int index) {
    std::vector<DetailLine> lines;
    const Link* link = sync_config_link_get(index);
    auto add = [&lines](std::string label, std::string text, ThemeRole role = THEME_ROLE_PRIMARY) {
        lines.push_back(DetailLine{std::move(label), std::move(text), role, false});
    };
    auto gap = [&lines] { lines.push_back(DetailLine{"", "", THEME_ROLE_PRIMARY, true}); };

    // What you open this screen for comes first; the configuration is reference material
    if (link->config_error[0]) {
        add("Check", link->config_error, THEME_ROLE_STATUS_ERROR);
    } else {
        const LinkPhase phase  = sync_queue_phase(index);
        const LinkCheck* check = sync_queue_check(index);
        if (phase != LINK_PHASE_CHECKED) {
            // After a sync the last check is stale, so it isn't shown as current
            add("Check", phase == LINK_PHASE_SYNCED || phase == LINK_PHASE_SYNC_CANCELLED
                             ? "stale, check every link again from the options"
                             : "not checked",
                THEME_ROLE_SECONDARY);
        } else if (!check->ok) {
            add("Check", format("Error: %s", check->message), THEME_ROLE_STATUS_ERROR);
        } else if (check->to_copy_count == 0 && check->to_delete_count == 0) {
            add("Check", "Up to date", THEME_ROLE_STATUS_SUCCESS);
        } else {
            // One figure per line: what arrives, then what goes away, then the net effect on the
            // card, negative when mirror mode frees more than the copies bring in
            add("Check", format("%d new (%s)", check->to_copy_count, formatBytes(check->to_copy_bytes).c_str()));
            if (link->mode == LINK_MODE_MIRROR)
                add("", format("%d to delete (%s)", check->to_delete_count, formatBytes(check->to_delete_bytes).c_str()));
            const long long delta = check->delta_bytes;
            add("", format("%s%s on the SD card", delta < 0 ? "-" : "+", formatBytes(delta < 0 ? -delta : delta).c_str()));
        }
    }
    gap();

    const LinkState* last = sync_queue_last(index);
    if (last->status == LINK_STATUS_NEVER) {
        add("Last sync", "never", THEME_ROLE_SECONDARY);
    } else {
        const time_t t = last->time;
        char when[32];
        strftime(when, sizeof(when), "%d/%m/%Y at %H:%M", localtime(&t));
        add("Last sync", when);
        add("", statusLabel(last->status), link_state_failed(last) ? THEME_ROLE_STATUS_ERROR : THEME_ROLE_PRIMARY);
        add("", format("%d copied (%s)", last->files_copied, formatBytes(last->bytes_copied).c_str()));
        add("", format("%d deleted", last->files_deleted));
        if (last->error_total > 0) {
            if (last->error_total > last->error_count)
                add("Errors", format("%d (first %d):", last->error_total, last->error_count), THEME_ROLE_STATUS_ERROR);
            else
                add("Errors", format("%d:", last->error_total), THEME_ROLE_STATUS_ERROR);
            for (int i = 0; i < last->error_count; i++) {
                const LinkError& e = last->errors[i];
                add("", e.path[0] ? format("%s — %s", e.path, e.reason) : std::string(e.reason),
                    THEME_ROLE_STATUS_ERROR);
            }
        }
    }
    gap();

    if (link->server) add("Server", format("%s (%s)", link->server_name, link->server->host));
    else add("Server", link->server_name[0] ? link->server_name : "—");
    add("Remote", format("%s%s%s", link->share, link->remote[0] ? "/" : "", link->remote));
    add("Local", link->local[0] ? link->local : "—");
    add("Mode", link->mode == LINK_MODE_MIRROR ? "Mirror" : "Add");
    return lines;
}

/**
 * The body of the detail (§10): the chips of the mode and of the state, with the position of
 * the link, then a label column and the values. A long value, such as a path or an error, wraps
 * over several lines rather than being cut off.
 */
class DetailContentView final : public UiLayout {
public:
    DetailContentView() : position(Fonts_getSmall(), true) {}

    void setLink(int index) {
        const Link* link            = sync_config_link_get(index);
        const LinkPresentation view = describeLink(index);
        showMode                    = link->config_error[0] == '\0';
        modeChip.setText(link->mode == LINK_MODE_MIRROR ? "MIRROR" : "ADD");
        modeChip.setOutline();
        stateChip.setText(view.chip);
        switch (view.look) {
            case ChipLook::Error: stateChip.setOutline(Theme_getColor(THEME_ROLE_STATUS_ERROR, false)); break;
            case ChipLook::Success: stateChip.setOutline(Theme_getColor(THEME_ROLE_STATUS_SUCCESS, false)); break;
            case ChipLook::Pill: stateChip.setPill(); break;
        }
        position.setText(format("%d / %d", index + 1, sync_config_link_count()));
        position.setColor(Theme_getColor(THEME_ROLE_SECONDARY, false));

        rows.clear();
        for (const DetailLine& line : buildLines(index)) {
            Row row;
            row.gap = line.gap;
            if (!line.gap) {
                row.label = std::make_unique<TextView>(Fonts_getSmall(), true);
                row.label->setText(line.label);
                row.label->setColor(Theme_getColor(THEME_ROLE_SECONDARY, false));
                row.value = std::make_unique<MultilineTextView>(Fonts_getSmall());
                row.value->setText(SpannedText().add(line.text, line.role));
            }
            rows.push_back(std::move(row));
        }
    }

    void layout(UiLayoutContext& context) override {
        const int width      = context.getMaxSize().w;
        const int chipHeight = SCALE1(PILL_SIZE) / 2;
        UiLayoutContext measuring = context.createMeasuringContext();

        int x = 0;
        if (showMode) x += context.layoutChild(modeChip, SDL_Rect{x, 0, width, chipHeight}).getSize().w + SCALE1(4);
        context.layoutChild(stateChip, SDL_Rect{x, 0, std::max(0, width - x), chipHeight});
        const UiSize positionSize = measuring.layoutChild(position, SDL_Rect{0, 0, width, chipHeight}).getSize();
        context.layoutChild(position,
                            SDL_Rect{width - positionSize.w, (chipHeight - positionSize.h) / 2, positionSize.w, positionSize.h});

        // The values line up in a column after the labels
        const int labelWidth = SCALE1(100);
        const int valueWidth = std::max(0, width - labelWidth);
        int y                = chipHeight + SCALE1(10);
        for (Row& row : rows) {
            if (row.gap) {
                y += SCALE1(8);
                continue;
            }
            const int labelHeight = context.layoutChild(*row.label, SDL_Rect{0, y, labelWidth, SCALE1(40)}).getSize().h;
            const int valueHeight =
                context.layoutChild(*row.value, SDL_Rect{labelWidth, y, valueWidth, 1 << 20}).getSize().h;
            y += std::max(labelHeight, valueHeight);
        }
        context.setSize(UiSize{width, y});
    }

private:
    struct Row {
        std::unique_ptr<TextView> label;
        std::unique_ptr<MultilineTextView> value;
        bool gap = false;
    };

    ChipView modeChip;
    ChipView stateChip;
    TextView position;
    std::vector<Row> rows;
    bool showMode = true;
};

class LinkDetailPageImpl final : public UiPageImpl<LinkDetailPage> {
public:
    explicit LinkDetailPageImpl(int index) : UiPageImpl(PageKind::FullScreen), index(index) {
        scrollView.setContent(&content);
        screenView.setScrollingContent(&scrollView, ContentMargins::Sides);
    }

    compat::span<const ButtonRequest> getButtonRequests() const override { return ScrollView::getButtonRequests(); }
    const PageHelp* getHelp() const override { return &kHelp; }
    ThemeSource getSource() const override { return THEME_SOURCE_SAMBA; }

    void onEnter() override {
        // A check in progress waits while the detail is open, as it always did: the text is
        // built once, here
        QueueTicker::setPaused(true);
        screenView.getTitleView().setText(sync_config_link_get(index)->name);
        content.setLink(index);
        scrollView.setLineHeight(Fonts_getMetric(Fonts_getSmall(), FONT_METRIC_LINE_HEIGHT));
        if (sync_queue_can_sync_one(index)) {
            // Any sync can be rerun, but after a failure that is what A is for
            screenView.getButtonHintsView().setHints(
                kControlsHint, link_state_failed(sync_queue_last(index)) ? kRetryBack : kSyncBack);
        } else {
            screenView.getButtonHintsView().setHints(kControlsHint, kBack);
        }
    }

    void onExit() override { QueueTicker::setPaused(false); }

    bool onButtonEvent(const ButtonEvent& event) override {
        if (scrollView.handleButton(event)) return true;
        const auto* press = std::get_if<event::ShortPress>(&event.kind);
        if (!press) return false;
        if (press->button == Button::B) {
            finish(false);
            return true;
        }
        if (press->button == Button::A && sync_queue_can_sync_one(index)) {
            // A sync that deletes local files asks first (§8); one that deletes nothing goes
            const PendingDeletes deletes = describePendingDeletes(index);
            if (deletes.files == 0) {
                finish(true);
            } else {
                getNavigator().openForResult(ConfirmDialogPage("Delete local files?", deletes.message, THEME_SOURCE_SAMBA,
                                                       "DELETE & SYNC", "CANCEL"),
                                             [this](const bool& confirmed) {
                                                 if (confirmed) finish(true);
                                             });
            }
            return true;
        }
        return false;
    }

    void layout(UiLayoutContext& context) override { context.layoutChild(screenView, context.getMaxRect()); }

private:
    int index;
    ScreenView screenView{Fonts_getLarge()};
    ScrollView scrollView;
    DetailContentView content;
};

}  // namespace

std::unique_ptr<UiPageImplBase> LinkDetailPage::createPageImpl() const {
    return std::make_unique<LinkDetailPageImpl>(linkIndex);
}
