// See ui_shots.h. Desktop builds only.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL_image.h>

#include "defines.h"
#include "api.h"
#include "sync_queue.h"
#include "ui_shots.h"

static char script[4096];
static char *cursor = NULL;
static int started = 0;
static uint32_t wait_until = 0;
static SDL_Scancode held = SDL_SCANCODE_UNKNOWN;
static SDL_Scancode release_next = SDL_SCANCODE_UNKNOWN;
static char shot_path[512];
static int shot_pending = 0;
static int waiting_idle = 0;

static void pushKey(SDL_Scancode code, int down)
{
	SDL_Event event;
	memset(&event, 0, sizeof(event));
	event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	event.key.keysym.scancode = code;
	SDL_PushEvent(&event);
}

static SDL_Scancode keyCode(const char *name)
{
	if (!strcmp(name, "A")) return CODE_A;
	if (!strcmp(name, "B")) return CODE_B;
	if (!strcmp(name, "X")) return CODE_X;
	if (!strcmp(name, "Y")) return CODE_Y;
	if (!strcmp(name, "UP")) return CODE_UP;
	if (!strcmp(name, "DOWN")) return CODE_DOWN;
	if (!strcmp(name, "LEFT")) return CODE_LEFT;
	if (!strcmp(name, "RIGHT")) return CODE_RIGHT;
	if (!strcmp(name, "START")) return CODE_START;
	fprintf(stderr, "shots: unknown key %s\n", name);
	return SDL_SCANCODE_UNKNOWN;
}

static char *nextStep(void)
{
	if (!cursor || !*cursor) return NULL;
	char *step = cursor;
	char *end = strchr(cursor, ';');
	if (end) {
		*end = '\0';
		cursor = end + 1;
	}
	else {
		cursor += strlen(cursor);
	}
	return step;
}

void Shots_tick(int *quit)
{
	if (!started) {
		started = 1;
		const char *env = getenv("SAMBASYNC_SHOTS");
		if (!env) return;
		snprintf(script, sizeof(script), "%s", env);
		cursor = script;
	}
	if (!cursor) return;

	if (release_next != SDL_SCANCODE_UNKNOWN) {
		pushKey(release_next, 0);
		release_next = SDL_SCANCODE_UNKNOWN;
		return;
	}
	if (shot_pending) return; // waits for Shots_capture()
	if (SDL_GetTicks() < wait_until) return;
	if (waiting_idle) {
		// Give the queue a frame to leave IDLE, then wait for it to return.
		if (sync_queue_mode() != QUEUE_IDLE) return;
		waiting_idle = 0;
	}

	char *step = nextStep();
	if (!step) {
		cursor = NULL;
		return;
	}
	if (!strncmp(step, "wait:", 5)) {
		wait_until = SDL_GetTicks() + (uint32_t)atoi(step + 5);
	}
	else if (!strcmp(step, "idle")) {
		waiting_idle = 1;
		wait_until = SDL_GetTicks() + 200;
	}
	else if (!strncmp(step, "key:", 4)) {
		SDL_Scancode code = keyCode(step + 4);
		pushKey(code, 1);
		release_next = code;
	}
	else if (!strncmp(step, "hold:", 5)) {
		held = keyCode(step + 5);
		pushKey(held, 1);
	}
	else if (!strcmp(step, "release")) {
		if (held != SDL_SCANCODE_UNKNOWN) pushKey(held, 0);
		held = SDL_SCANCODE_UNKNOWN;
	}
	else if (!strncmp(step, "shot:", 5)) {
		snprintf(shot_path, sizeof(shot_path), "%s", step + 5);
		shot_pending = 1;
	}
	else if (!strcmp(step, "quit")) {
		*quit = 1;
	}
}

int Shots_pending(void)
{
	return shot_pending;
}

void Shots_save(SDL_Surface *frame)
{
	shot_pending = 0;
	if (!frame) {
		fprintf(stderr, "shots: no frame for %s\n", shot_path);
		return;
	}
	// The composed frame is premultiplied ARGB; the page background makes it
	// opaque, so it saves as is.
	if (IMG_SavePNG(frame, shot_path) != 0) fprintf(stderr, "shots: cannot save %s: %s\n", shot_path, IMG_GetError());
	else fprintf(stderr, "shots: saved %s\n", shot_path);
}

int Shots_networkDown(void)
{
	const char *env = getenv("SAMBASYNC_SHOTS_NO_NETWORK");
	return env && env[0] == '1';
}
