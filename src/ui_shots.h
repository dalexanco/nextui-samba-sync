#ifndef UI_SHOTS_H
#define UI_SHOTS_H

#include <SDL2/SDL.h>

// Desktop-only screenshot driver, used to capture docs/redesign/ and the
// README screenshots. Built only into the desktop binary (UI_SHOTS, see the
// Makefile) and inert unless SAMBASYNC_SHOTS is set. The variable holds a
// script of steps separated by ';':
//
//   wait:MS      do nothing for MS milliseconds
//   idle         wait until no check or sync is running
//   key:NAME     press then release a button: A B X Y UP DOWN LEFT RIGHT START
//   hold:NAME    press a button and keep it down (until the next key/release)
//   release      release a held button
//   shot:PATH    save the next rendered frame as a PNG
//   quit         leave the pak
//
// SAMBASYNC_SHOTS_NO_NETWORK=1 makes Shots_networkDown() report no network,
// so the "No network" state can be captured on a host that has one.

#ifdef __cplusplus
extern "C" {
#endif

#ifdef UI_SHOTS
// Call once per frame before the pad is polled. Sets *quit when the script
// reaches quit.
void Shots_tick(int *quit);
// True when the next composed frame must be saved.
int Shots_pending(void);
// Saves `frame` (the whole screen, composed) as the pending shot.
void Shots_save(SDL_Surface *frame);
int Shots_networkDown(void);
#else
static inline void Shots_tick(int *quit) { (void)quit; }
static inline int Shots_pending(void) { return 0; }
static inline void Shots_save(SDL_Surface *frame) { (void)frame; }
static inline int Shots_networkDown(void) { return 0; }
#endif

#ifdef __cplusplus
}
#endif

#endif
