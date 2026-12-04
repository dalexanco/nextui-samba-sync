#ifndef UI_UTILS_H
#define UI_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

// Text helpers that the views and screens share, and the constants of the
// UI framework that nextui-music-player keeps in its ui_utils.h.

// The speed of a scrolling text, in scale-1 units per second.
#define SCROLLING_SPEED_SP 40
// The gap between the end of a scrolling text and its next start, scale-1.
#define SCROLL_GAP_SP 30
// The wait before a text that does not fit starts to scroll, in ms.
#define SCROLL_START_DELAY 1000

// GFX_blitButtonGroup() with const hints: NextUI reads them and does not
// change them.
int blit_button_group(const char *const *hints, int primary, SDL_Surface *dst, int align_right);

// Copies in_name into out_name, cut on whole UTF-8 characters and ended in
// "..." so that its width plus `padding` is at most max_width. out_name holds
// at least the size of in_name. Returns the width with the padding. From
// nextui-music-player's ui_utils.c: NextUI's GFX_truncateText() can cut an
// accented letter in half.
int UI_truncateText(TTF_Font *font, const char *in_name, char *out_name, int max_width, int padding);

// Formats a byte count as a human-readable string ("340.0 MB", "12.0 KB", "3 B").
void UI_formatBytes(long long bytes, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif
