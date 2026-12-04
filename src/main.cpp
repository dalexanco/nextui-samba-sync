// Samba Sync.pak -- pull-sync folders from Samba/SMB shares onto the SD
// card. Everything to sync ("links") is declared offline in
// SDCARD_PATH "/Samba Sync.toml"; the UI only checks, triggers and reports.
// See ../SPEC.md for the UX and ../docs/ARCHITECTURE.md for the design.
//
// The business logic is C (sync_*.c, smb_client.c, ...); the UI is C++, on
// the page and view framework of nextui-music-player (ui/, input/).

#include <csignal>
#include <cstdlib>

#include "screens/link_view.hpp"
#include "screens/links_list_page.hpp"
#include "ui/page/page_stack.hpp"
#include "ui_fonts.h"
#include "ui_theme.h"

extern "C" {
#include "sync_queue.h"
}

// The NextUI headers declare C functions and have no guard of their own
extern "C" {
#include <msettings.h>
#include "defines.h"
#include "api.h"
}

static volatile bool quit = false;

static void sigHandler(int sig)
{
	if (sig == SIGINT || sig == SIGTERM) quit = true;
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	InitSettings();
	PWR_setCPUSpeed(CPU_SPEED_AUTO);

	SDL_Surface *screen = GFX_init(MODE_MAIN);
	PAD_init();
	PWR_init();
	// The roles resolve from the NextUI theme, which GFX_init() loaded
	Theme_init(screen);
	Fonts_load();

	signal(SIGINT, sigHandler);
	signal(SIGTERM, sigHandler);

	// SPEC.md: checking starts as soon as the pak opens.
	sync_queue_reload();
	sync_queue_check_all();

	PageStack::run(LinksListPage{}, screen, &quit, QueueTicker::tick);

	// Quitting mid-sync (SIGTERM) must not leave a .part file behind.
	if (sync_queue_mode() != QUEUE_IDLE) sync_queue_cancel();

	Fonts_unload();
	QuitSettings();
	PWR_quit();
	PAD_quit();
	GFX_quit();

	return EXIT_SUCCESS;
}
