#include "ui/confirm_dialog_page.hpp"

#include "ui/view/dialog_view.hpp"
#include "ui/view/button_hints_view.hpp"
#include "ui/view/multiline_text_view.hpp"
#include "ui/view/screen_view.hpp"
#include "ui_fonts.h"
#include "ui_theme.h"

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

using namespace input;

namespace {

class ConfirmDialogPageImpl final : public UiPageImpl<ConfirmDialogPage> {
public:
    ConfirmDialogPageImpl(const std::string& title, const std::string& message, ThemeSource source,
                          const std::string& yesVerb, const std::string& noVerb)
        : UiPageImpl(PageKind::Dialog),
          source(source),
          yesVerb(yesVerb),
          noVerb(noVerb),
          dialog(SCALE1(280), DialogView::Alignment::Left, Fonts_getMedium(), Fonts_getSmall()),
          messageView(Fonts_getSmall()) {
        dialog.setTitle(title);
        if (!message.empty()) {
            // The message can name several links: it wraps rather than ends in "..."
            messageView.setText(SpannedText().add(message, THEME_ROLE_PRIMARY));
            messageView.setMaxLines(4);
            dialog.setContent(&messageView);
        }
        // The keys are in the hint bar (§4), not in the dialog
        hints[0] = "A";
        hints[1] = this->yesVerb.c_str();
        hints[2] = "B";
        hints[3] = this->noVerb.c_str();
        hints[4] = nullptr;
        hintsView.setHints(nullptr, hints);
    }

    ThemeSource getSource() const override { return source; }

    void layout(UiLayoutContext& context) override {
        // The edge takes the accent of the page that asks
        dialog.setEdgeColor(Theme_getAccent(source));
        context.layoutChild(dialog, context.getMaxRect());
        // Over the dim, the bar of the dialog replaces the dimmed hints of the page behind. A dialog
        // gets no background layout from the stack, thus it sets the accent of its pills itself.
        Theme_setSource(source);
        layoutScreenBottom(context, hintsView);
    }

    bool onRawEvent(const RawEvent& event) override {
        // A media key goes on to the earphone buttons of the global handler
        return isButtonEvent(event);
    }

    bool onButtonEvent(const ButtonEvent& event) override {
        if (event.isSingleButton(Button::A)) finish(true);
        if (event.isSingleButton(Button::B)) close();
        return true;
    }

private:
    ThemeSource source;
    std::string yesVerb;
    std::string noVerb;
    const char* hints[5] = {};
    ButtonHintsView hintsView;
    DialogView dialog;
    MultilineTextView messageView;
};

}  // namespace

std::unique_ptr<UiPageImplBase> ConfirmDialogPage::createPageImpl() const {
    return std::make_unique<ConfirmDialogPageImpl>(title, message, source, yesVerb, noVerb);
}
