#ifndef __INPUT_COMMON_BUTTON_HANDLER_HPP__
#define __INPUT_COMMON_BUTTON_HANDLER_HPP__

#include <cstdint>
#include <functional>
#include "span_compat.hpp"

#include "input_listeners.hpp"
#include "input_state.hpp"

namespace input {

// The input that is the same on each page: power management and START. It consumes the pressed
// event of START, and START with a volume button, which asks for no dialog. (The music player also
// gives the buttons of USB earphones to its player, and opens a Quit dialog on a long START; this
// pak has neither.)
class CommonButtonHandler : public InputListener {
public:

    // Sets the function that a short press of START calls. The host shows the controls help of the
    // page on the top.
    void setHelpRequestedCallback(std::function<void()> callback);

    // Returns the requests of the global buttons. The detector gets them before the requests of
    // the page.
    static compat::span<const ButtonRequest> getButtonRequests();

    bool onRawEvent(const RawEvent& event) override;
    bool onButtonEvent(const ButtonEvent& event) override;

    // Runs power management for the frame, and writes the hardware bar to InputState.
    // Returns: true when the screen must draw again
    bool onTick(uint32_t now);

    // Returns true when the device woke from sleep in the last onTick(). The sleep cleared the
    // screen.
    bool hasWoken() const { return woke; }

private:
    std::function<void()> onHelpRequested;
    bool woke = false;
};

}  // namespace input

#endif
