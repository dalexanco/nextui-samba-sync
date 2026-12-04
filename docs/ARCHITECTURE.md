# Technical architecture

This document details the pak's technical implementation. For the functional
description (screens, flows), see [SPEC.md](../SPEC.md). For a quick overview,
see [CLAUDE.md](../CLAUDE.md).

## Source tree

```
nextui-samba-sync/
  pak.json
  launch.sh
  build-desktop.sh / build-tg5040.sh / build-tg5050.sh / run-docker.sh
  .nextui-workspace          (symlink)
  src/
    Makefile
    main.cpp                 (start-up, then PageStack::run)
    screens/                 (C++ pages)
      links_list_page.*      (screen 1, with the detail panel and the options)
      link_detail_page.*     (screen 2)
      link_view.*            (how a link's state reads; the queue ticker)
    ui/                      (UI framework from nextui-music-player, C++17)
      view/                  (views: text, list rows, screen frame, panels,
                              chips, dialogs, compositor, ...)
      page/                  (page stack, frame loop, list controller)
      choice_options_page.*  (the Y options panel)
      controls_help_page.*   (the START help)
      confirm_dialog_page.*  (the confirmation before a sync that deletes)
    input/                   (pad events, button detector, START handler)
    ui_theme*.c, ui_fonts.c, ui_layers.c, utf8.c   (C, from the same source)
    ui_utils.c/.h            (truncation, byte formatting, framework constants)
    ui_shots.c/.h            (desktop-only screenshot driver)
    span_compat.hpp          (std::span stand-in for C++17)
    sync_config.c/.h         (reads Samba Sync.toml)
    link_state.c/.h          (persisted last sync)
    sync_queue.c/.h          (check / sync queue)
    sync_engine.c/.h         (one link's check and sync)
    smb_client.c/.h          (libsmb2 wrapper)
    local_fs.c/.h            (listing and creation on the SD side)
    browse.c/.h              (BrowseFileEntry + path helpers)
    vendor/tomlc17/          (vendored TOML parser, see VENDORED.md)
  lib/
    libsmb2/                 (git submodule)
    build-libsmb2.sh
```

The config module is named `sync_config` rather than `config`: `-I.` puts
`src/` ahead of `all/common/`, so a local `config.h` would shadow NextUI's own,
which `api.c` includes.

## Data model and persistence

### Configuration (read-only as far as the pak is concerned)

`SDCARD_PATH "/Samba Sync.toml"`, read by `sync_config_load()`. Three tables:
`[settings]`, `[servers."<name>"]`, `[links."<name>"]` — keys and values
detailed in [SPEC.md](../SPEC.md).

In memory: two fixed arrays (`MAX_SERVERS`, `MAX_LINKS`), no dynamic
allocation. An invalid link is **kept**, with its `config_error` filled in
(message shown as-is), so screen 1 can show it as failed instead of letting it
vanish silently. A missing file or malformed TOML yields zero links and a
`ConfigStatus` that screen 1 turns into an empty state.

Display and execution order is the order of the tables in the file: that is
what tomlc17's `toml_datum_t.u.tab.key[]` gives back, not a guarantee of the
TOML standard (see `src/vendor/tomlc17/VENDORED.md`).

### Persistent state

`$SHARED_USERDATA_PATH/samba-sync/state/<slug>.txt`, one `key=value` file per
link, written by `link_state.c`:

```
name=Roms GBA
status=partial
time=1758318000
copied=84
bytes=1288490188
deleted=5
errors=2
error=Not enough space	Pokemon Ruby (USA).gba
error=Write refused	Zelda Minish Cap (EU).gba
```

The `name` is read back to ignore a file belonging to another link whose name
slugifies the same way. `error=` lines carry the reason then the path,
separated by a tab (reasons never contain one, paths may contain anything
else); at most 50 are kept, `errors=` gives the real total.

## UI: pages on the music player's framework

The business logic is C and does not know about the UI. The UI is C++17, on
the view and page framework of nextui-music-player, copied into `src/ui/`,
`src/input/` and the `ui_*` C files, then trimmed (see "UI framework" below).

- `main.cpp` initialises NextUI, the theme and the fonts, starts the first
  check, then hands over to `PageStack::run(LinksListPage, …)` until the pak
  quits.
- A **page** (`UiPageImpl`) lays out views and handles button events; the
  stack keeps the open pages: `LinksListPage` at the bottom,
  `LinkDetailPage` (opened for a result: `true` = sync this link alone),
  `ChoiceOptionsPage` for Y, `ControlsHelpPage` for START and
  `ConfirmDialogPage` before a sync that would delete local files (dialogs
  over a dimmed snapshot of the page under it). The count comes from the last
  check (`describePendingDeletes()` in `screens/link_view.cpp`); the dialog
  only gates the start of the sync, which still checks again and deletes
  only once every copy succeeded.
- The **frame loop** (`ui/page/page_stack_loop.cpp`): pad, input events,
  power management, the per-frame hook, the top page's tick, layout,
  composition, present. The compositor redraws only the views that changed:
  most frames present nothing.
- The **sync queue** ticks in the per-frame hook (`QueueTicker::tick`),
  whichever page is on top, so a sync goes on under the help or the options.
  The detail page pauses it while open, as screen 2 always did. Screens
  re-read the queue when `QueueTicker::getGeneration()` changes, at most 4
  times a second during a sync: whatever goes into rendering does not go into
  the transfer.

## Key modules

### `sync_engine.c/.h`

`sync_engine_check(link)` is **blocking**: connection, recursive remote
listing, recursive local listing, then diff. Both lists are sorted (`qsort` on
`rel_path`) and merged in one pass — v1 compared every remote file to every
local one, up to 16 million `strcmp` at 4096 files per side.

`sync_engine_start(link)` redoes the check (Mirror deletions must rest on an
up-to-date state), then `sync_engine_tick()` advances in slices:

```
COPYING -> [DELETING] -> DONE
        \-> CANCELLED
```

Each tick works for `TICK_BUDGET_MS` (100 ms) rather than for a single chunk:
at 60 fps, one chunk per tick capped the throughput. The chunk itself is
`COPY_CHUNK_SIZE` (1 MB) — libsmb2's synchronous API keeps a single request in
flight, so the chunk size *is* the throughput ceiling (bytes per RTT); libsmb2
trims the request down to the negotiated `max_read_size`. During a sync,
`sync_queue.c` switches the CPU to `CPU_SPEED_PERFORMANCE`, disables NextUI's
autosleep (`PWR_disableAutosleep()`: with no button pressed, the screen timeout
would suspend the device mid-transfer and kill the SMB session), and the screen
is redrawn at only 4 Hz: whatever goes into rendering does not go into the
transfer.

Error rules:
- a **per-file** error (open, write, disk space, delete) is recorded and the
  link carries on → `partial` status;
- a **link-wide** error (connection lost, server unreachable) stops the link →
  `error` status;
- each file is written to a hidden `.part` (dot-prefixed, so ignored by
  `hide()` and by NextUI), renamed only once complete and removed on failure or
  cancellation: never a truncated file on the SD card;
- in Mirror mode, deletions only happen if **no** copy failed; folders left
  empty are removed afterwards, never stepping outside the link's local folder;
- a local path that would not fit in `MAX_PATH` is a file error, not a
  truncated path pointing at some other file.

### `sync_queue.c/.h`

Sits above `sync_engine`, walks the valid links in sequence, in check or sync
mode — every valid link (`sync_queue_sync_all`), or a single one
(`sync_queue_sync_one`, the retry from screen 2). A failure never stops the
queue. Every run starts by polling `smb_network_ready()` (a default route in
`/proc/net/route`) for up to `NETWORK_WAIT_MS`: launched right after boot or
wake, the pak used to beat DHCP and fail every link with `ENETUNREACH`. Moving a link to `CHECKING`/`SYNCING`
takes a tick of its own, so the screen shows "Checking…" **before** the
blocking call. Keeps, per link, the display phase, the latest `LinkCheck` and
the latest `LinkState`.

### `smb_client.c/.h`

Thin wrapper around libsmb2: `smb_connect` (the share comes from the link),
`smb_list_files_recursive`, `smb_open_read`/`smb_read_chunk`/`smb_close_read`.
Errors are typed from `smb2_get_nterror()` (`LOGON_FAILURE` → auth,
`BAD_NETWORK_NAME` → share, `OBJECT_*_NOT_FOUND` → folder, no NT status at all,
`IO_TIMEOUT` — which libsmb2 synthesizes when `smb2_set_timeout()` expires — or a
dropped connection/session → server unreachable, so a dead connection ends the
link instead of costing one timeout per remaining file) and `smb_error_label()` gives the label shown.

Both listings filter through `browse_hide()`: NextUI's `hide()` rule, the same
on both sides (without it a remote `.DS_Store` would show up as "new" forever),
except that a **folder** named `.media` is let through — it holds NextUI box
art. Dot-files inside it (macOS `._*`, our `.part`) stay hidden. Every libsmb2
failure also logs its own message and NT status to stderr, i.e. `sambasync.txt`. Going past
`BROWSE_MAX_FILES` is an explicit error: a truncated listing would, in Mirror
mode, delete files that do exist remotely.

### UI framework (`ui/`, `input/`)

Copied from nextui-music-player (pinned in the commit that copies it), then
adapted in its own commit:

- **C++17**: the device toolchain is gcc 8.3; the music player builds C++23
  with zig. `std::span` became `compat::span` (`span_compat.hpp`), the
  `requires` clause a `static_assert`, defaulted `operator==` hand-written,
  `contains`/`erase_if` their C++17 forms.
- **Sources**: the pak has one accent/deep pair of its own, teal `#1f7a8c` /
  `#0a2a30`, and Neutral (`#5b5b66` / `#1c1c22`) for empty and error pages.
  The art tile gets a pictogram of its own (a folder with an arrow).
- **Left out**: the player, the radio, podcasts and audiobooks, the legacy
  modules, toasts, the quit dialog, USB earphone keys, the art cache and the
  art fade (a link has no image), the icon PNGs (the empty state draws the
  gear pictogram instead), HDMI output switching.
- **Help**: each page returns its own `PageHelp` (`ui/help.hpp`) instead of a
  help id in the music player's table.

Colours are **roles** (`ui_theme.h`), resolved from the NextUI theme; a page
gives its source, and the stack sets the accent of the status and hint pills
and the two-halo background (`source_gradient.cpp`, rendered once per source
and cached).

Font constraint: `font2.ttf` contains neither `✔` nor `✘`, and neither shipped
font has `⟳`, `🗑` or `⚠`. States are spelled out in words; the failure
marker is a drawn dot.

## SMB client: why libsmb2

[libsmb2](https://github.com/sahlberg/libsmb2) (sahlberg/libsmb2):
- LGPLv2.1
- ~50KB compiled
- No dependency outside libc (Kerberos explicitly disabled, see below)
- Used in production by RetroArch and Kodi

Rejected alternative: `mount.cifs` / the kernel CIFS module — CIFS support in
the TrimUI's Buildroot kernel is unverified, too risky as a foundation.

Vendored as a pinned git submodule in `lib/libsmb2/`.

## TOML parser: tomlc17

Copied as-is into `src/vendor/tomlc17/` (MIT, one `.c` + one `.h`, no separate
build step), see `VENDORED.md` for the pinned commit. Chosen over tomlc99,
whose README declares the library obsolete.

It uses `static_assert` (C11): the Makefile applies `-std=gnu11` to it through
a dedicated rule, the rest of the C staying on `-std=gnu99`. The C++ files
build with `-std=c++17 -fno-exceptions -fno-rtti`, and the binary links with
g++; on the device, libstdc++ and libgcc are linked statically
(`-static-libstdc++ -static-libgcc`), so the pak does not depend on the
firmware's C++ runtime.

## Build & cross-compilation

- `build-desktop.sh` / `build-tg5040.sh` / `build-tg5050.sh` / `run-docker.sh`
- `.nextui-workspace` symlink
- `ghcr.io/loveretro/${PLATFORM}-toolchain` Docker toolchain
- `CROSS_COMPILE=aarch64-nextui-linux-gnu-`

`lib/build-libsmb2.sh` builds libsmb2 statically per platform with
`-DENABLE_LIBKRB5=OFF -DENABLE_GSSAPI=OFF`: left to auto-detection, Kerberos
stays off in the device toolchains (no krb5 in their sysroot) but turns on in a
native macOS build, which then fails to link against the system GSS.

## Test strategy

- `build-desktop.sh` as the main iteration tool. The desktop binary carries a
  screenshot driver (`SAMBASYNC_SHOTS`, see `src/ui_shots.h`);
  `docs/redesign/capture.sh` replays the screens against a test share and
  saves them in `docs/redesign/`.
- A throwaway Samba Docker container to test real SMB, e.g.:
  `docker run -d -p 1445:445 -v $(pwd)/share:/share dperson/samba -u "tester;secret" -s "Roms;/share;yes;no;no;tester" -p`
- Host tests of the UI framework's pure maths (`test/`, from
  nextui-music-player: side and detail panel layout, options panel layout,
  rounded rectangles, the source gradient): `make -C test`. They need the
  SDL headers, not the library.
- No tests of the sync modules in the repo (as in gift-code). The sync modules have no
  SDL dependency, though, so they can be driven from a small command-line
  harness (stubs for `defines.h`/`api.h`/`utils.h`), which covers checking,
  syncing, errors, Mirror and cancellation without any UI.
- Manual validation on device through `build-tg5040.sh`/`build-tg5050.sh` + ADB
  before each release.

## Technical risks / things to confirm

- **Blocking check**: `sync_engine_check()` is synchronous. The UI redraws
  between links but freezes during each one, and B only interrupts between two
  links. To reconsider on a large share; a dedicated thread would be the fix.
- **"Already there" detection by name + size**: a remote file modified without
  a size change is not copied again.
- **File name case**: exFAT/FAT32 is case-insensitive, the comparison done here
  is not — a remote rename limited to case can produce an inconsistent diff.
- **Exact environment variable names** (`$SHARED_USERDATA_PATH`,
  `$SDCARD_PATH`) assumed stable (used as-is by gift-code) but not yet
  confirmed against a real NextUI environment.

## Validation: cross-compiling libsmb2 (2026-09-15)

Tested independently of the app, by pointing `cmake` straight at the
`ghcr.io/loveretro/tg5040-toolchain` container's compiler:

- Toolchain confirmed in the image: `aarch64-nextui-linux-gnu-gcc`
  (crosstool-NG 1.25.0, gcc 8.3.0), `cmake` 3.28.3, `make`, `git`.
- CMake configure with a minimal toolchain file, `-DBUILD_SHARED_LIBS=OFF
  -DENABLE_EXAMPLES=OFF -DENABLE_LIBDCERPC=OFF`: succeeded with no
  intervention.
- `make`: produces `libsmb2.a` (~630KB, `aarch64` ELF).
- Link test with `smb2_init_context()`/`smb2_destroy_context()`: succeeded.

The full pak (libsmb2 + tomlc17 + sources) cross-compiles from there, verified
on `tg5040`.
