#ifndef __SCREENS_LINK_VIEW_HPP__
#define __SCREENS_LINK_VIEW_HPP__

#include <cstdint>
#include <string>

#include "ui_theme.h"

extern "C" {
#include "link_state.h"
}

/*
 * How a link reads on screen, shared by the list (its row and detail panel) and the detail page,
 * per the phases described in SPEC.md screen 1. Reads the queue; changes nothing.
 */

/** The look of a state: the chip, and the role of its text. */
enum class ChipLook : uint8_t { Pill, Error, Success };

struct LinkPresentation {
    /** The right value of the row: short, a word or a percentage */
    std::string word;
    /** The state chip, upper case */
    std::string chip;
    /** The role of the word and of the chip */
    ThemeRole role = THEME_ROLE_SECONDARY;
    ChipLook look  = ChipLook::Pill;
    /** The line under the chips: what the state means, an error in the error role */
    std::string detail;
    ThemeRole detailRole = THEME_ROLE_SECONDARY;
    /** The progress bar, from 0 to 100 */
    int percent = 0;
    /** The row of the panel: "3 / 4 files" or the last sync at the left, a size or % at the right */
    std::string left;
    std::string right;
};

/** Describes the link at `index` as the queue holds it now. */
LinkPresentation describeLink(int index);

/** "Last sync 18/09 at 18:42" (" · failed"), or "Never synced". */
std::string describeLastSync(const LinkState& last);

/**
 * What a sync would delete, from the last check: the files that mirror mode removes locally.
 * `index` is one link, or -1 for every link that "sync everything" runs.
 */
struct PendingDeletes {
    int files = 0;
    /** The confirmation of §8: empty when nothing would be deleted */
    std::string message;
};
PendingDeletes describePendingDeletes(int index);

/** Formats a byte count: "340.0 MB". */
std::string formatBytes(long long bytes);

/**
 * Ticks sync_queue.c once per frame, from the frame loop, whichever page is on top: a sync goes
 * on under the help dialog or the options panel. The detail page pauses it, as screen 2 always
 * did: a check in progress waits while the detail is open (a sync can't be running then).
 */
class QueueTicker {
public:
    /** Advances the queue, unless paused. Call once per frame. */
    static void tick();

    /** Pauses or resumes the ticks. */
    static void setPaused(bool paused);

    /**
     * Returns a number that changes each time the screens should show the queue again. While a
     * sync runs, at most 4 times a second: what goes into drawing does not go into the transfer.
     */
    static uint32_t getGeneration();

    /** Counts a change that the screens should show, such as a reload. */
    static void bump();
};

#endif
