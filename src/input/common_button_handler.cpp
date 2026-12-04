#include "common_button_handler.hpp"

#include <utility>

namespace input {

namespace {

const ButtonRequest kRequests[] = {
    // The platform changes the volume. The combo ends the press of START, in each order.
    request::Combo{Button::Start, Button::Plus},
    request::Combo{Button::Start, Button::Minus},
    request::Combo{Button::Plus, Button::Start},
    request::Combo{Button::Minus, Button::Start},
};

}  // namespace

void CommonButtonHandler::setHelpRequestedCallback(std::function<void()> callback) {
    onHelpRequested = std::move(callback);
}

compat::span<const ButtonRequest> CommonButtonHandler::getButtonRequests() {
    return kRequests;
}

bool CommonButtonHandler::onRawEvent(const RawEvent& event) {
    // An earphone button has no use in this pak
    if (std::get_if<event::Media>(&event.kind)) return true;
    if (const auto* typedEvent = std::get_if<event::ButtonPressed>(&event.kind)) {
        return typedEvent->button == Button::Start && !InputState::getInstance().isKeyLocked();
    }
    return false;
}

static bool isStartCombo(const event::Combo& combo) {
    return combo.first == Button::Start || combo.second == Button::Start;
}

bool CommonButtonHandler::onButtonEvent(const ButtonEvent& event) {
    if (InputState::getInstance().isKeyLocked()) return false;

    if (const auto* typedEvent = std::get_if<event::ShortPress>(&event.kind)) {
        if (typedEvent->button != Button::Start) return false;
        if (onHelpRequested) onHelpRequested();
        return true;
    }
    if (const auto* typedEvent = std::get_if<event::Combo>(&event.kind)) {
        return isStartCombo(*typedEvent);
    }
    return false;
}

}  // namespace input
