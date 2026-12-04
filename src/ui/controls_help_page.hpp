#ifndef __UI_CONTROLS_HELP_PAGE_HPP__
#define __UI_CONTROLS_HELP_PAGE_HPP__

#include <memory>
#include <variant>

#include "ui/help.hpp"
#include "ui/page/ui_page.hpp"
#include "ui_theme.h"

/** The dialog that lists the controls of a screen. */
class ControlsHelpPage final : public UiPage {
public:
    using Result = std::monostate;
    /** Shows `help`, which stays alive (each page keeps its help in a static table). */
    ControlsHelpPage(const PageHelp& help, ThemeSource source) : help(help), source(source) {}
    std::unique_ptr<UiPageImplBase> createPageImpl() const override;

    const PageHelp& help;
    ThemeSource source;
};

#endif
