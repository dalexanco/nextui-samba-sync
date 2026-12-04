#include "screens/links_list_page.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "screens/link_detail_page.hpp"
#include "screens/link_view.hpp"
#include "ui/choice_options_page.hpp"
#include "ui/confirm_dialog_page.hpp"
#include "ui/page/list_screen_controller.hpp"
#include "ui/view/art_tile_view.hpp"
#include "ui/view/chip_view.hpp"
#include "ui/view/detail_panel_layout.hpp"
#include "ui/view/empty_state_view.hpp"
#include "ui/view/info_block_view.hpp"
#include "ui/view/list_row_view.hpp"
#include "ui/view/list_screen_view.hpp"
#include "ui/view/rounded_rect.hpp"
#include "ui_fonts.h"
#include "ui_shots.h"
#include "ui_theme.h"

extern "C" {
#include "smb_client.h"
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

// --- the keys and their help -------------------------------------------------------------------

// The hint bar (§4): the call to action and the negative one at the right, one extra at the left
constexpr const char* kOptionsHint[] = {"Y", "OPTIONS", nullptr};
constexpr const char* kControlsHint[] = {"START", "CONTROLS", nullptr};
constexpr const char* kReloadHint[]  = {"X", "RELOAD", nullptr};
constexpr const char* kSyncQuit[]    = {"A", "SYNC", "B", "QUIT", nullptr};
constexpr const char* kRetryQuit[]   = {"A", "RETRY", "B", "QUIT", nullptr};
constexpr const char* kQuit[]        = {"B", "QUIT", nullptr};
constexpr const char* kCancel[]      = {"B", "CANCEL", nullptr};

constexpr ControlHelp kListControls[] = {
    {"A", "Sync every link"},
    {"B", "Quit, or cancel a sync"},
    {"Y", "Options"},
    {"X", "Check every link again"},
    {"UP/DOWN", "Choose a link"},
    {nullptr, nullptr},
};
constexpr ControlHelp kEmptyControls[] = {
    {"X", "Read the file again"},
    {"B", "Quit"},
    {nullptr, nullptr},
};
constexpr ControlHelp kOfflineControls[] = {
    {"A", "Check every link again"},
    {"Y", "Options"},
    {"B", "Quit"},
    {nullptr, nullptr},
};
constexpr PageHelp kListHelp    = {"Samba Sync", kListControls};
constexpr PageHelp kEmptyHelp   = {"Samba Sync", kEmptyControls};
constexpr PageHelp kOfflineHelp = {"Samba Sync", kOfflineControls};

SDL_Color roleColor(ThemeRole role, bool selected) {
    // The selected pill has no room for a second level of text
    if (role == THEME_ROLE_SECONDARY && selected) return Theme_getColor(THEME_ROLE_PRIMARY, true);
    return Theme_getColor(role, selected);
}

// --- the failure mark ----------------------------------------------------------------------------

/**
 * A dot in the error role before the name of a link whose last sync failed. The fonts have no
 * warning sign, hence a drawn dot. Straight alpha, as IconView blits it.
 */
SDL_Surface* makeDot(bool selected) {
    const int box  = SCALE1(24);
    const int side = SCALE1(10);
    SDL_Surface* dot = SDL_CreateRGBSurfaceWithFormat(0, box, box, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!dot) return nullptr;
    SDL_FillRect(dot, nullptr, 0);
    const SDL_Color color = Theme_getColor(THEME_ROLE_STATUS_ERROR, selected);
    SDL_Surface* circle   = SDL_CreateRGBSurfaceWithFormat(0, side, side, 32, SDL_PIXELFORMAT_ARGB8888);
    if (circle) {
        renderRoundedRect(static_cast<uint32_t*>(circle->pixels), side, side, circle->pitch / 4,
                          RoundedRectStyle{color, SDL_Color{0, 0, 0, 0}, 0, side / 2});
        // Back to straight alpha: the color is the same on each pixel
        auto* pixels = static_cast<uint32_t*>(circle->pixels);
        for (int i = 0; i < side * side; i++) {
            const uint32_t alpha = pixels[i] >> 24;
            pixels[i]            = (alpha << 24) | (uint32_t(color.r) << 16) | (uint32_t(color.g) << 8) | color.b;
        }
        SDL_SetSurfaceBlendMode(circle, SDL_BLENDMODE_NONE);
        SDL_Rect at = {(box - side) / 2, (box - side) / 2, side, side};
        SDL_BlitSurface(circle, nullptr, dot, &at);
        SDL_FreeSurface(circle);
    }
    return dot;
}

SDL_Surface* getDot(bool selected) {
    static SDL_Surface* dots[2] = {makeDot(false), makeDot(true)};
    return dots[selected ? 1 : 0];
}

// --- a row ---------------------------------------------------------------------------------------

/** A row: the link's name, its state at the right (§5), and the failure mark. */
class LinkRowView final : public ListRowView {
public:
    LinkRowView() : ListRowView(Fonts_getLarge()), state(std::make_shared<TextView>(Fonts_getMedium(), true)) {
        setRightView(state);
    }

    void setLink(const std::string& name, const LinkPresentation& view, bool failed) {
        setText(name);
        state->setText(view.word);
        role = view.role;
        state->setColor(roleColor(role, isSelected()));
        setIcon(failed ? getDot(false) : nullptr, failed ? getDot(true) : nullptr);
    }

    void setSelected(bool selected) override {
        ListRowView::setSelected(selected);
        // The right value is in the role of its state, which a plain right text would lose
        state->setColor(roleColor(role, selected));
    }

private:
    std::shared_ptr<TextView> state;
    ThemeRole role = THEME_ROLE_SECONDARY;
};

class LinksAdapter final : public ListAdapter {
public:
    int getCount() const override { return hidden ? 0 : static_cast<int>(rows.size()); }
    long getItemId(int index) const override { return index; }
    std::shared_ptr<ListItemView> getView(int index) override { return rows[static_cast<size_t>(index)]; }

    /** Makes one row per link of the configuration. */
    void rebuild() {
        rows.clear();
        for (int i = 0; i < sync_config_link_count(); i++) rows.push_back(std::make_shared<LinkRowView>());
    }

    void refresh() {
        for (int i = 0; i < static_cast<int>(rows.size()); i++) {
            rows[static_cast<size_t>(i)]->setLink(sync_config_link_get(i)->name, describeLink(i),
                                                  link_state_failed(sync_queue_last(i)));
        }
    }

    /** The no-network state shows in place of the list (§9), thus the list has no item. */
    bool hidden = false;

private:
    std::vector<std::shared_ptr<LinkRowView>> rows;
};

// --- the detail panel ----------------------------------------------------------------------------

/**
 * The detail panel of the focused link (§6): the art tile, then the chips (mode and state), and
 * the info block: the state line, the progress bar, and the last sync or the file count at the
 * left of the size or percentage.
 */
class LinkPanelView final : public UiLayout {
public:
    void setLink(int index) {
        const Link* link            = sync_config_link_get(index);
        const LinkPresentation view = describeLink(index);
        const bool invalid          = link->config_error[0] != '\0';
        // An invalid link has nothing of the pak: it is Neutral, with the gear
        art.setFallback(invalid ? THEME_SOURCE_NEUTRAL : THEME_SOURCE_SAMBA);
        showMode = !invalid;
        modeChip.setText(link->mode == LINK_MODE_MIRROR ? "MIRROR" : "ADD");
        modeChip.setOutline();
        stateChip.setText(view.chip);
        switch (view.look) {
            case ChipLook::Error: stateChip.setOutline(Theme_getColor(THEME_ROLE_STATUS_ERROR, false)); break;
            case ChipLook::Success: stateChip.setOutline(Theme_getColor(THEME_ROLE_STATUS_SUCCESS, false)); break;
            case ChipLook::Pill: stateChip.setPill(); break;
        }
        info.setLine(view.detail);
        info.setLineColor(Theme_getColor(view.detailRole, false));
        info.setProgress(view.percent);
        info.setPosition(view.left);
        info.setTimes(view.right);
    }

    void layout(UiLayoutContext& context) override {
        const UiSize space        = context.getMaxSize();
        const int gap             = SCALE1(5);
        const int chipHeight      = SCALE1(PILL_SIZE) / 2;
        UiLayoutContext measuring = context.createMeasuringContext();
        const int infoHeight = measuring.layoutChild(info, SDL_Rect{0, 0, space.w, space.h}).getSize().h;
        // The chips sit over the info block, thus they count in its height
        const DetailPanelRects rects =
            layoutDetailPanel(space.w, space.h, chipHeight + gap + infoHeight, SCALE1(PADDING));
        context.layoutChild(art, rects.art);

        int x = 0;
        if (showMode) x += context.layoutChild(modeChip, SDL_Rect{x, rects.info.y, space.w, chipHeight}).getSize().w + SCALE1(4);
        context.layoutChild(stateChip, SDL_Rect{x, rects.info.y, std::max(0, space.w - x), chipHeight});
        context.layoutChild(info, SDL_Rect{0, rects.info.y + chipHeight + gap, space.w, infoHeight});
    }

private:
    ArtTileView art;
    ChipView modeChip;
    ChipView stateChip;
    InfoBlockView info;
    bool showMode = true;
};

// --- the page ------------------------------------------------------------------------------------

class LinksListPageImpl final : public UiPageImpl<LinksListPage>, public ListScreenListener {
public:
    LinksListPageImpl() : UiPageImpl(PageKind::FullScreen), controller(screenView, getScheduler(), *this) {
        screenView.setAdapter(adapter);
        screenView.setEmptyState(&emptyState);
        emptyState.setIcon(ArtGlyph::Neutral);
    }

    compat::span<const ButtonRequest> getButtonRequests() const override {
        return ListScreenController::getButtonRequests();
    }

    const PageHelp* getHelp() const override {
        if (sync_config_link_count() == 0) return &kEmptyHelp;
        return offline ? &kOfflineHelp : &kListHelp;
    }

    // Empty and error pages are Neutral (§1.2); the list is the pak's own
    ThemeSource getSource() const override {
        return sync_config_link_count() == 0 || offline ? THEME_SOURCE_NEUTRAL : THEME_SOURCE_SAMBA;
    }

    void onEnter() override {
        rebuild();
        controller.start();
    }

    void resume() override { refresh(); }

    void onTick() override {
        if (QueueTicker::getGeneration() != shownGeneration) refresh();
    }

    void onSelectionChanged(int) override { refreshPanel(); }

    bool onButtonEvent(const ButtonEvent& event) override {
        if (controller.onButtonEvent(event)) return true;
        const auto* press = std::get_if<event::ShortPress>(&event.kind);
        if (!press) return false;
        const QueueMode mode = sync_queue_mode();
        switch (press->button) {
            case Button::B:
                if (mode == QUEUE_SYNCING) sync_queue_cancel();
                else getNavigator().exit();  // an interrupted check needs no cleanup
                break;
            case Button::A:
                if (mode != QUEUE_IDLE) break;
                if (offline) checkAgain();  // A RETRY
                else if (sync_queue_can_sync()) syncAll();
                break;
            case Button::X:
                // The options panel holds this action now (and X RELOAD on an empty list); the
                // key itself keeps working
                if (mode == QUEUE_IDLE) checkAgain();
                break;
            case Button::Y:
                if (mode != QUEUE_SYNCING && sync_config_link_count() > 0) openOptions();
                break;
            default: return false;
        }
        QueueTicker::bump();
        return true;
    }

    void layout(UiLayoutContext& context) override { context.layoutChild(screenView, context.getMaxRect()); }

private:
    /** Re-reads the configuration's links: after a reload, the rows are new. */
    void rebuild() {
        adapter.rebuild();
        controller.notifyDataChanged();
        if (controller.getSelectedIndex() < 0 && sync_config_link_count() > 0) controller.setSelectedIndex(0);
        refresh();
    }

    void checkAgain() {
        // Also picks up edits made to Samba Sync.toml while the pak runs
        sync_queue_reload();
        sync_queue_check_all();
        rebuild();
    }

    /** Syncs every link, after a confirmation when mirror mode would delete local files (§8). */
    void syncAll() {
        const PendingDeletes deletes = describePendingDeletes(-1);
        if (deletes.files == 0) {
            sync_queue_sync_all();
            return;
        }
        getNavigator().openForResult(ConfirmDialogPage("Delete local files?", deletes.message, THEME_SOURCE_SAMBA,
                                                       "DELETE & SYNC", "CANCEL"),
                                     [](const bool& confirmed) {
                                         // The queue cannot have started meanwhile: the dialog held the input
                                         if (confirmed && sync_queue_can_sync()) sync_queue_sync_all();
                                         QueueTicker::bump();
                                     });
    }

    void openOptions() {
        const int index = focusedIndex();
        if (index < 0) return;
        std::vector<ChoiceAction> actions;
        actions.push_back({"Link details", [this, index] { openDetail(index); }});
        if (sync_queue_mode() == QUEUE_IDLE) {
            actions.push_back({"Check every link again", [this] {
                                   checkAgain();
                                   QueueTicker::bump();
                               }});
        }
        char meta[32];
        snprintf(meta, sizeof(meta), "LINK %d OF %d", index + 1, sync_config_link_count());
        openActionOptions(getNavigator(), THEME_SOURCE_SAMBA, "LINK", meta, sync_config_link_get(index)->name,
                          std::move(actions));
    }

    void openDetail(int index) {
        getNavigator().openForResult(LinkDetailPage(index), [this, index](const bool& sync) {
            // SPEC.md: a sync runs on the main screen, like a full sync with a single link
            if (sync && sync_queue_can_sync_one(index)) sync_queue_sync_one(index);
            QueueTicker::bump();
        });
    }

    /** The link the panel shows: the one being synced while a sync runs, else the cursor's. */
    int focusedIndex() const {
        if (sync_queue_mode() == QUEUE_SYNCING) {
            for (int i = 0; i < sync_config_link_count(); i++)
                if (sync_queue_phase(i) == LINK_PHASE_SYNCING) return i;
        }
        return controller.getSelectedIndex();
    }

    /**
     * "No network" (§9): idle, and every valid link failed its check while the device has no
     * route. Checks whose server is merely down keep the list.
     */
    static bool isOffline() {
        if (sync_queue_mode() != QUEUE_IDLE) return false;
        int valid = 0;
        for (int i = 0; i < sync_config_link_count(); i++) {
            if (sync_config_link_get(i)->config_error[0]) continue;
            valid++;
            if (sync_queue_phase(i) != LINK_PHASE_CHECKED || sync_queue_check(i)->ok) return false;
        }
        return valid > 0 && (Shots_networkDown() || !smb_network_ready());
    }

    void refresh() {
        shownGeneration      = QueueTicker::getGeneration();
        const QueueMode mode = sync_queue_mode();
        const int count      = sync_config_link_count();
        offline              = count > 0 && isOffline();

        std::string title = "Samba Sync";
        if (sync_queue_waiting_network()) title = "Waiting for network…";
        else if (mode == QUEUE_SYNCING)
            title = "Syncing " + std::to_string(sync_queue_sync_position()) + "/" + std::to_string(sync_queue_sync_total());
        else if (sync_queue_sync_finished()) title = "Sync finished";
        screenView.getTitleView().setText(title);

        adapter.hidden = offline;
        adapter.refresh();
        // The rows stay: only their texts changed
        controller.notifyDataChanged();
        refreshEmptyState();
        refreshPanel();

        ButtonHintsView& hints = screenView.getButtonHintsView();
        if (count == 0) hints.setHints(kReloadHint, kQuit);
        else if (offline) hints.setHints(kOptionsHint, kRetryQuit);
        else if (mode == QUEUE_SYNCING) hints.setHints(kControlsHint, kCancel);
        else if (sync_queue_can_sync() && mode == QUEUE_IDLE) hints.setHints(kOptionsHint, kSyncQuit);
        else hints.setHints(kOptionsHint, kQuit);
    }

    void refreshEmptyState() {
        if (offline) {
            emptyState.setMessage("No network");
            emptyState.setLine("Connect to Wi-Fi, then retry");
            emptyState.setError(false);
            return;
        }
        switch (sync_config_status()) {
            case CONFIG_MISSING:
                emptyState.setMessage("No configuration");
                emptyState.setLine("Create “" CONFIG_FILE_NAME "” at the root of the SD card");
                emptyState.setError(false);
                break;
            case CONFIG_PARSE_ERROR:
                emptyState.setMessage("Configuration unreadable");
                emptyState.setLine(sync_config_error_message());
                emptyState.setError(true);
                break;
            case CONFIG_OK:
                emptyState.setMessage("No links");
                emptyState.setLine("Add a [links.\"…\"] table to “" CONFIG_FILE_NAME "”");
                emptyState.setError(false);
                break;
        }
    }

    void refreshPanel() {
        const int index = focusedIndex();
        // No panel on an empty list (§6)
        if (index < 0 || adapter.getCount() == 0) {
            screenView.setSidePanel(nullptr);
            return;
        }
        panel.setLink(index);
        screenView.setSidePanel(&panel);
    }

    ListScreenView screenView{Fonts_getLarge()};
    ListScreenController controller;
    LinksAdapter adapter;
    EmptyStateView emptyState;
    LinkPanelView panel;
    uint32_t shownGeneration = 0;
    bool offline             = false;
};

}  // namespace

std::unique_ptr<UiPageImplBase> LinksListPage::createPageImpl() const {
    return std::make_unique<LinksListPageImpl>();
}
