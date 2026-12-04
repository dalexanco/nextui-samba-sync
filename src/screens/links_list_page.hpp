#ifndef __SCREENS_LINKS_LIST_PAGE_HPP__
#define __SCREENS_LINKS_LIST_PAGE_HPP__

#include <memory>
#include <variant>

#include "ui/page/ui_page.hpp"

/**
 * Screen 1 (SPEC.md): the list of links with their check or sync state, and the detail panel of
 * the focused link. A syncs every link, Y opens the options (the link's detail, check again), B
 * quits or cancels a sync. The bottom page of the pak: closing it quits.
 */
class LinksListPage final : public UiPage {
public:
    using Result = std::monostate;

    std::unique_ptr<UiPageImplBase> createPageImpl() const override;
};

#endif
