#ifndef __SCREENS_LINK_DETAIL_PAGE_HPP__
#define __SCREENS_LINK_DETAIL_PAGE_HPP__

#include <memory>

#include "ui/page/ui_page.hpp"

/**
 * Screen 2 (SPEC.md): the detail of one link -- its latest check, its persisted last sync with
 * the list of errors, and its configuration. Its only action is syncing this link alone, which is
 * how a failed sync is retried: the page then closes with true, and the sync runs on screen 1.
 */
class LinkDetailPage final : public UiPage {
public:
    /** True: sync this link alone. */
    using Result = bool;

    explicit LinkDetailPage(int linkIndex) : linkIndex(linkIndex) {}

    std::unique_ptr<UiPageImplBase> createPageImpl() const override;

private:
    int linkIndex;
};

#endif
