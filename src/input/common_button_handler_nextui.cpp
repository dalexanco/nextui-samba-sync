#include "common_button_handler.hpp"

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

namespace input {

namespace {

// Set by the power management of NextUI when the device wakes up
bool wokeFromSleep = false;

void onAfterSleep() { wokeFromSleep = true; }

}  // namespace

bool CommonButtonHandler::onTick(uint32_t) {
    InputState& state = InputState::getInstance();
    int dirty         = 0;
    int showSetting   = static_cast<int>(state.getHardwareBar());
    wokeFromSleep     = false;
    PWR_update(&dirty, &showSetting, nullptr, onAfterSleep);
    woke = wokeFromSleep;
    state.setHardwareBar(static_cast<HardwareBar>(showSetting));
    return dirty != 0;
}

}  // namespace input
