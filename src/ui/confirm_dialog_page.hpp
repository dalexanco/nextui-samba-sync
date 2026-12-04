#ifndef __UI_CONFIRM_DIALOG_PAGE_HPP__
#define __UI_CONFIRM_DIALOG_PAGE_HPP__

#include <memory>
#include <string>

#include "ui/page/ui_page.hpp"
#include "ui_theme.h"

/**
 * A dialog that asks the user a yes or no question, with an optional message under the question.
 */
class ConfirmDialogPage final : public UiPage {
public:
    /** true: the user said yes */
    using Result = bool;

    /**
     * Pass an empty `message` for a dialog with the question only. The edge of the dialog and the
     * pills of its hint bar take the accent of `source`, the source of the page that asks (§8).
     * The hint bar shows `A <yesVerb>` and `B <noVerb>` (§4: short, upper case), in place of the
     * hints of the page behind, such as "DELETE & SYNC" and "CANCEL".
     */
    explicit ConfirmDialogPage(std::string title, std::string message = {}, ThemeSource source = THEME_SOURCE_NEUTRAL,
                               std::string yesVerb = "YES", std::string noVerb = "NO")
        : title(std::move(title)),
          message(std::move(message)),
          source(source),
          yesVerb(std::move(yesVerb)),
          noVerb(std::move(noVerb)) {}

    std::unique_ptr<UiPageImplBase> createPageImpl() const override;

private:
    std::string title;
    std::string message;
    ThemeSource source;
    std::string yesVerb;
    std::string noVerb;
};

#endif
