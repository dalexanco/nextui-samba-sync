#include <stdio.h>
#include <string.h>

#include "defines.h"
#include "api.h"
#include "utf8.h"
#include "ui_utils.h"

int UI_truncateText(TTF_Font *font, const char *in_name, char *out_name, int max_width, int padding)
{
	size_t length = strlen(in_name);
	memcpy(out_name, in_name, length + 1);

	int width = 0;
	TTF_SizeUTF8(font, out_name, &width, NULL);
	width += padding;

	size_t kept = length;
	while (width > max_width && kept > 0) {
		// Cut whole characters until "..." fits in the place of the cut text
		do {
			out_name[kept] = '\0';
			kept -= UTF8_lastCharBytes(out_name);
		} while (kept > 0 && kept + 3 > length);

		if (kept + 3 <= length) memcpy(out_name + kept, "...", 4);
		else out_name[0] = '\0';

		TTF_SizeUTF8(font, out_name, &width, NULL);
		width += padding;
	}
	return width;
}

void UI_formatBytes(long long bytes, char *out, size_t out_size)
{
	if (bytes >= 1024LL * 1024 * 1024) snprintf(out, out_size, "%.1f GB", bytes / (1024.0 * 1024 * 1024));
	else if (bytes >= 1024LL * 1024) snprintf(out, out_size, "%.1f MB", bytes / (1024.0 * 1024));
	else if (bytes >= 1024) snprintf(out, out_size, "%.1f KB", bytes / 1024.0);
	else snprintf(out, out_size, "%lld B", bytes);
}

int blit_button_group(const char *const *hints, int primary, SDL_Surface *dst, int align_right)
{
	return GFX_blitButtonGroup((char **)hints, primary, dst, align_right);
}
