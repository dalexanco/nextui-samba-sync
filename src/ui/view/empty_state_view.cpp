#include "ui/view/empty_state_view.hpp"

#include "ui/view/art_glyph.hpp"
#include "ui_fonts.h"
#include "ui_theme.h"

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include "defines.h"
#include "api.h"
}

void EmptyStateView::IconView::draw(UiDrawContext& context) {
    dirty                = false;
    SDL_Surface* surface = context.getSurface();
    if (!surface) return;
    // The music player shows a bitmap icon. The pak ships no icons: it draws the pictogram of
    // the art tiles, which spans 40 % of its box, in a box 2.5 times the size of the view, and
    // keeps the middle. The pixels are premultiplied, thus they copy with no blend.
    const int box     = surface->w * 5 / 2;
    SDL_Surface* glyph = SDL_CreateRGBSurfaceWithFormat(0, box, box, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!glyph) return;
    SDL_FillRect(glyph, nullptr, 0);
    renderArtGlyph(static_cast<uint32_t*>(glyph->pixels), box, box, glyph->pitch / 4, this->glyph, 230);
    SDL_SetSurfaceBlendMode(glyph, SDL_BLENDMODE_NONE);
    SDL_Rect middle = {(box - surface->w) / 2, (box - surface->h) / 2, surface->w, surface->h};
    SDL_BlitSurface(glyph, &middle, surface, nullptr);
    SDL_FreeSurface(glyph);
}

EmptyStateView::EmptyStateView() : message(Fonts_getMedium(), true), line(Fonts_getSmall(), true) {}

void EmptyStateView::setError(bool newError) {
    error = newError;
    message.setColor(Theme_getColor(error ? THEME_ROLE_STATUS_ERROR : THEME_ROLE_PRIMARY, false));
}

void EmptyStateView::setIcon(ArtGlyph glyph) {
    if (showIcon && icon.glyph == glyph) return;
    showIcon   = true;
    icon.glyph = glyph;
    icon.invalidate();
}

void EmptyStateView::onAttach(UiContext&) {
    message.setColor(Theme_getColor(error ? THEME_ROLE_STATUS_ERROR : THEME_ROLE_PRIMARY, false));
    line.setColor(Theme_getColor(THEME_ROLE_SECONDARY, false));
    icon.invalidate();
}

void EmptyStateView::layout(UiLayoutContext& context) {
    const UiSize space        = context.getMaxSize();
    const int iconSize        = SCALE1(48);
    const bool hasIcon        = showIcon;
    UiLayoutContext measuring = context.createMeasuringContext();
    const UiSize messageSize  = measuring.layoutChild(message, SDL_Rect{0, 0, space.w, space.h}).getSize();
    const UiSize lineSize     = measuring.layoutChild(line, SDL_Rect{0, 0, space.w, space.h}).getSize();

    // The icon moves the texts down by half of its height
    const int messageY = space.h / 2 - SCALE1(25) + (hasIcon ? iconSize / 2 : 0);
    icon.setVisible(hasIcon);
    if (hasIcon) {
        context.layoutChild(icon, SDL_Rect{(space.w - iconSize) / 2, messageY - SCALE1(54), iconSize, iconSize});
    }
    // The same width as the measure, thus a text with an ellipsis does not render again
    context.layoutChild(message, SDL_Rect{(space.w - messageSize.w) / 2, messageY, space.w, messageSize.h});
    context.layoutChild(line, SDL_Rect{(space.w - lineSize.w) / 2, messageY + SCALE1(20), space.w, lineSize.h});
    context.setSize(space);
}
