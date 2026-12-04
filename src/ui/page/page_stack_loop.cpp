// The frame loop of the page stack on NextUI. Rewritten for Samba Sync from the loop of
// nextui-music-player, which also drives its player, its toasts, its legacy modules and a change
// of output (HDMI): this pak has none of them, thus each frame is input, tick, layout, compose and
// present.

#include <functional>
#include <optional>

#include "input/input_driver.hpp"
#include "input/input_state.hpp"
#include "ui/controls_help_page.hpp"
#include "ui/page/page_stack.hpp"
#include "ui/view/ui_compositor.hpp"
#include "ui_shots.h"
#include "ui_theme.h"

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

using namespace input;

namespace {

/** How much of the page under a dialog shows through the dim, of 255. */
constexpr uint8_t kDimAlpha = 160;

SDL_Color getDimColor() {
    SDL_Color color = Theme_getColor(THEME_ROLE_PAGE_BACKGROUND, false);
    color.a         = kDimAlpha;
    return color;
}

/** Saves the composed frame when the screenshot driver asks for it (desktop builds only). */
void captureShot(UiCompositor& compositor) {
    if (!Shots_pending()) return;
    SDL_Surface* frame = compositor.drawSnapshot();
    Shots_save(frame);
    if (frame) SDL_FreeSurface(frame);
}

void runFrameLoop(PageStack& stack, SDL_Surface* screen, UiCompositor& compositor, volatile const bool* stop,
                  const std::function<void()>& everyFrame) {
    InputDriver driver;
    InputState& state = InputState::getInstance();

    while (true) {
        GFX_startFrame();
        int shotsQuit = 0;
        Shots_tick(&shotsQuit);
        if ((stop && *stop) || shotsQuit) {
            stack.closeAll();
            compositor.clearUsedLayers();
            return;
        }

        // Each part of the frame, the input too, uses this one time
        const uint32_t now = SDL_GetTicks();
        stack.startFrame(now);

        stack.beginPoll();
        PAD_poll();
        driver.poll(stack.getRawInput(), now);
        stack.tickInput();

        // A sleep runs inside the tick of the handler
        CommonButtonHandler& handler = stack.getCommonButtonHandler();
        if (handler.onTick(now)) state.setStatusChanged();
        // The sleep leaves the screen empty, and the active time does not count it
        if (handler.hasWoken()) {
            stack.onWakeFromSleep();
            state.setStatusChanged();
            compositor.invalidateAll();
        }
        if (everyFrame) everyFrame();
        stack.tickPages();

        stack.layout(compositor);
        compositor.drawFrame();
        captureShot(compositor);

        if (compositor.hasSurfaceChanged()) GFX_flip(screen);
        else if (compositor.hasLayersChanged()) PLAT_GPU_Flip();
        else GFX_sync();

        stack.endFrame();
        if (stack.takeQuitRequest() || stack.isDone()) {
            // The next screen does not know what the stack left on the layers
            compositor.clearUsedLayers();
            return;
        }
    }
}

}  // namespace

void PageStack::run(const UiPage& page, SDL_Surface* screen, volatile const bool* stop,
                    std::function<void()> everyFrame) {
    if (stop && *stop) return;
    // The compositor outlives the stack, because each context of the stack reads it
    UiCompositor compositor;
    PageStack stack;
    stack.setDimColor(getDimColor());
    stack.setBackgroundPalette([](ThemeSource source) -> std::optional<SourcePalette> {
        // The views read the accent of the pills at their layout, which comes after this call
        Theme_setSource(source);
        return SourcePalette{Theme_getAccent(source), Theme_getDeep(source)};
    });
    stack.setHelpOpener([&stack](const PageHelp& help, ThemeSource source) {
        stack.open(ControlsHelpPage(help, source));
    });
    compositor.setScreen(screen);
    stack.start(page.createPageImpl(), compositor);
    runFrameLoop(stack, screen, compositor, stop, everyFrame);
}
