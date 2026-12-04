# Samba Sync for NextUI

A **NextUI** pak (Tool type) that pulls folders from a **Samba/SMB** share on
your local network and copies them onto the console's SD card.

Typical use case: you keep your ROMs, BIOS files or saves on a NAS, and you
want to update the console with a single button press, without taking the SD
card out.

> **Status: in development (v0.2).** What to sync is declared in one
> configuration file on the SD card; the console UI only checks, triggers and
> reports. Runs on a real device (TrimUI Brick) against a real share, but is
> not yet widely tested — see [Current limitations](#current-limitations).
>
> The console UI, this README and the spec are in English.

---

## Screenshots

Captured from the desktop build (1024×768, the Brick's resolution) against a
test SMB share. Every screen, before and after the redesign, is in
[docs/redesign/](docs/redesign/).

![The list of links, each with its status](docs/screenshots/main-screen.png) ![A link syncing, showing its progress in percent](docs/screenshots/sync-running.png) ![A link's detail screen with its last sync](docs/screenshots/link-detail-screen.png)

Left to right: **the links after a sync**, each with its status and, on the
right, the detail panel of the selected link — **a sync running**, the panel
following the link being synced — **one link's detail**, its check, its last
sync and, if any, the files that failed.

## Contents

- [How it works](#how-it-works)
- [Supported devices](#supported-devices)
- [Installation](#installation)
- [Configuration](#configuration)
- [Usage](#usage)
- [Sync modes](#sync-modes)
- [Where data is stored](#where-data-is-stored)
- [Current limitations](#current-limitations)
- [Building](#building)
- [Technical documentation](#technical-documentation)
- [Credits and licenses](#credits-and-licenses)

## How it works

- **Pull only**: the console downloads from the server. The remote share is
  **never modified**.
- **Links** (*liaisons*): a link maps a folder on a share to a folder on the SD
  card (e.g. `Roms/GBA` on the NAS → `Roms/Game Boy Advance (GBA)` on the SD).
  You can declare as many as you like.
- **No typing on the console**: everything — servers, folders, mode — lives in
  a single `Samba Sync.toml` file that you edit on a computer.
- **Checked on open**: when the pak starts, each link is checked in turn and
  reports how many files are new, how many would be deleted, or what went
  wrong.
- **Fast re-runs**: a file already present locally with the same size is
  skipped; only new or changed files are copied.
- **Box art included**: hidden files (`.DS_Store`, `._*`…) are ignored, but
  `.media` folders — where NextUI looks for box art — are synced.

## Supported devices

| NextUI platform | Devices          |
|-----------------|------------------|
| `tg5040`        | TrimUI Brick     |
| `tg5050`        | TrimUI Smart Pro |

The console must be connected to Wi-Fi, on the same network as the Samba
server.

## Installation

1. Get the `Samba.Sync.pak.zip` archive (or build the pak, see below).
2. Extract it onto the SD card under `Tools/<platform>/`, for example:

   ```
   Tools/tg5040/Samba Sync.pak/
     launch.sh
     pak.json
     bin/tg5040/sambasync.elf
   ```

3. Create `Samba Sync.toml` at the root of the SD card (next section).
4. Launch **Samba Sync** from the NextUI Tools menu.

## Configuration

Everything is declared in **one file at the root of the SD card**, named
`Samba Sync.toml`, edited with the card mounted on a computer (or over SSH).
It is [TOML](https://toml.io/en/): keys are `key = value`, strings need
quotes, and `#` starts a comment.

```toml
[settings]
timeout = 10

[servers."Living Room NAS"]
host = "192.168.1.10"
port = 445
username = "tester"
password = "secret"

[links."Roms GBA"]
server = "Living Room NAS"
share = "Roms"
remote = "GBA"
local = "Roms/Game Boy Advance (GBA)"
mode = "mirror"

[links."Bios"]
server = "Living Room NAS"
share = "Roms"
remote = "System/Bios"
local = "Bios"
```

### `[servers."<name>"]`

One table per server. The name in quotes is how links refer to it, and what
the console displays.

| Key        | Required | Description                              |
|------------|:--------:|------------------------------------------|
| `host`     | yes      | Server IP address or hostname            |
| `port`     | no       | SMB port (default: `445`)                |
| `username` | no       | Username; empty or absent = guest access |
| `password` | no       | Password                                 |
| `domain`   | no       | Windows domain, if your network uses one |

### `[links."<name>"]`

One table per link. The name in quotes is shown on the console and is also how
its history is stored, so renaming a link loses its last-sync record.

| Key      | Required | Description                                                     |
|----------|:--------:|-----------------------------------------------------------------|
| `server` | yes      | Name of a `[servers."…"]` table                                  |
| `share`  | yes      | SMB share name                                                   |
| `remote` | no       | Folder inside the share; empty or absent = the share root        |
| `local`  | yes      | Destination folder, relative to the SD card root; created if missing |
| `mode`   | no       | `"add"` (default) or `"mirror"` — see [Sync modes](#sync-modes)  |

### `[settings]`

| Key       | Default | Description                                      |
|-----------|:-------:|--------------------------------------------------|
| `timeout` | `10`    | Seconds before giving up on an unresponsive server |

### If something is wrong in the file

- A **syntax error** means no link can be read: the console shows the error
  with its line number.
- A **bad link** (missing `share`, unknown `server`, invalid `mode`, a `local`
  path escaping the SD card…) is listed on the console with the reason, and the
  other links keep working.
- Two links (or two servers) with the **same name** is a TOML error, and makes
  the whole file unreadable.
- Unknown keys and tables are ignored.

Links are displayed and synced **in the order they appear in the file**. That
order comes from the TOML parser rather than the TOML standard, so a tool that
reformats or sorts the file may change it.

> ⚠️ **Security**: the password is stored **in plain text** on the SD card,
> like any other text file. Avoid putting sensitive credentials there; prefer
> a dedicated read-only account on your NAS.

Supported protocols: SMB2/SMB3, NTLM or guest authentication (no Kerberos).

## Usage

The pak has two screens.

### Main screen — the list of links

Checking starts as soon as the pak opens, one link after another. Opened
right after boot or after waking the device, the pak first waits for Wi-Fi
(title "Waiting for network…", 30 s at most) instead of failing every link.
The look follows the NextUI pak design system shared with
nextui-music-player: a teal background with two soft halos, large title,
accent pills for the status and the button hints (grey for empty and error
pages). Each line shows the link name and its status; the **detail panel** on
the right shows the selected link: its mode (`MIRROR` / `ADD`) and state
chips, what the state means, a progress bar and its last sync.

| Status                          | Meaning                                       |
|---------------------------------|-----------------------------------------------|
| `Waiting` / `Checking…`         | Waiting its turn / being checked              |
| `New`                           | Something to sync — counts are in the panel and on the detail screen |
| `Up to date`                    | Nothing to copy or delete                     |
| `Done`                          | Synced — counts are on the detail screen       |
| `Partial`                       | Synced, but some files failed                 |
| `Error` / `Failed`              | The check / the sync failed — the reason is in the panel, in red |
| `Invalid`                       | The file is wrong for this link — the reason is in the panel |

A red dot before the name means this link's **last sync** failed or was
partial. With no network at all, the list gives way to a "No network" page;
**A** retries.

| Button | Action                                                           |
|--------|------------------------------------------------------------------|
| **A**  | Sync everything — all valid links, in order                      |
| **Y**  | Options: the selected link's detail, or re-read the file and check again |
| **X**  | Re-read the file and check again (shortcut, listed in the START help) |
| **B**  | Quit, or cancel during a sync                                    |
| **START** | The controls help of the screen                               |

### Running a sync

Press **A**. Links are synced one after another, on this same screen: the
active line shows its progress **by volume** (percentage of the data to copy
that has been transferred; deletions are not counted). A failing link never stops
the ones after it — its error is recorded and shown.

**B** cancels the current link and all remaining ones. Whatever was already
copied stays in place, and no partly-downloaded file is ever left behind.

The device doesn't go to sleep on its own while a sync runs (the power button
still works), so a long transfer isn't cut off by the screen timeout.

### Detail screen

Press **Y** on a link, then **Link details**. Under the mode and state chips,
it shows, in this order: the result of the last check,
the last sync, and the link's configuration.

The check gives one figure per line — files to copy and their volume, files to
delete and the volume they free (mirror mode), and the **net effect on the SD
card**, which is negative when mirror mode frees more than it copies. The last
sync gives its date, status, counters and the list of errors (up to 50, with
the total).

Long values, such as paths and error messages, wrap onto several lines rather
than being cut off. Use up/down to scroll, **B** to go back.

**A** syncs this link alone — shown as **Retry** after a failed sync. The run
happens on the main screen, like a full sync with a single link.

## Sync modes

| Mode                       | Copies new and changed files | Deletes local files missing from the server |
|----------------------------|:----------------------------:|:-------------------------------------------:|
| **Add** (`"add"`, default) | yes                          | no                                          |
| **Mirror** (`"mirror"`)    | yes                          | yes                                         |

In **Mirror** mode the local folder becomes an exact copy of the remote
folder. When the check found local files to delete, pressing **A** (on the
list or on a link's detail) first shows a confirm dialog with the links and
how many files they would lose: **A DELETE & SYNC** goes ahead, **B CANCEL**
stops. Deletions:

- **only** affect that link's destination folder, never anything outside it;
- happen **only after** every file copied successfully — if any file failed,
  nothing is deleted;
- are counted on the link's detail screen after a check, before you start the
  sync (the main screen only shows `New`).

Files are compared by **name and size**: a remote file modified without any
size change is not re-copied.

## Where data is stored

| Data                | Location                                             | Hand-editable |
|---------------------|------------------------------------------------------|:-------------:|
| Servers and links   | `Samba Sync.toml` (SD card root)                     | yes           |
| Last sync per link  | `.userdata/shared/samba-sync/state/<link>.txt`       | not advised   |
| Run log             | `sambasync.txt` in the NextUI logs folder            | —             |

## Current limitations

- **Lightly tested**: it runs on a TrimUI Brick against a real share, and on
  the desktop build against a throwaway Samba server — that is the whole of it
  so far.
- **Checking blocks the UI** while a link is being checked: the screen updates
  between links, and **B** only takes effect between two links.
- At most **4096 files per side** of a link; beyond that the link reports an
  error instead of syncing a partial listing.

Out of scope:

- Creating or editing links from the console.
- Syncing to the server (push) or two-way sync.
- Extension filters or exclusions.
- Automatic sync (at boot, scheduled, in the background).
- Resuming an interrupted file where it left off.

## Building

### Requirements

- Docker (for cross-compiling to the console)
- A checkout of [NextUI](https://github.com/LoveRetro/NextUI)
- `adb` to push the binary to the console (optional)

### Setup

```sh
git clone --recursive https://github.com/dalexanco/nextui-samba-sync.git
cd nextui-samba-sync

# Link to the workspace/ folder of your NextUI checkout
ln -s /path/to/NextUI/workspace .nextui-workspace
```

If you cloned without `--recursive`, fetch libsmb2 with
`git submodule update --init`.

### Build

| Command                          | Result                                                        |
|----------------------------------|---------------------------------------------------------------|
| `sh build-tg5040.sh`             | Cross-compiles for the TrimUI Brick (Docker) and pushes via ADB |
| `sh build-tg5050.sh`             | Same for the TrimUI Smart Pro                                 |
| `sh build-desktop.sh`            | Builds and runs the pak on your machine (Linux/macOS)         |
| `sh build-desktop.sh --build`    | Build only, don't run                                         |
| `make -C test`                   | Host tests of the UI layout and pixel maths                   |

The binary is written to `bin/<platform>/sambasync.elf`. libsmb2 is built
once per platform into `lib/build/`.

To test without a NAS, a throwaway Samba container is enough, for example:

```sh
docker run -d -p 1445:445 -v "$PWD/testshare:/share" dperson/samba \
  -u "tester;secret" -s "Roms;/share;yes;no;no;tester" -p
```

### Code layout

```
src/
  main.cpp          start-up, then the page stack
  screens/          the two screens, as C++ pages (links_list_page, link_detail_page)
  ui/, input/       UI framework (views, pages, input) from nextui-music-player, C++17
  ui_theme*.c       colour roles and the teal / Neutral accents
  sync_config.c     reads Samba Sync.toml
  link_state.c      last sync result, per link
  sync_queue.c      runs the check or the sync across links
  sync_engine.c     check, copy and delete for one link
  smb_client.c      SMB access (on top of libsmb2)
  local_fs.c        listing and folder creation on the SD card
  vendor/tomlc17/   vendored TOML parser
lib/
  libsmb2/          libsmb2 (git submodule)
  build-libsmb2.sh  static per-platform build of libsmb2
```

## Technical documentation

- [SPEC.md](SPEC.md): detailed functional spec (screens, flows, behavior).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (in French): architecture, data
  model, build, error handling, technical risks.

## Credits and licenses

- Inspired by [nextui-gift-code](https://github.com/dalexanco/nextui-gift-code).
- UI framework (views, pages, input, theme) and design system copied from
  nextui-music-player, adapted to C++17.
- SMB client: [libsmb2](https://github.com/sahlberg/libsmb2) by Ronnie
  Sahlberg, LGPL-2.1, statically linked.
- TOML parser: [tomlc17](https://github.com/cktan/tomlc17) by CK Tan, MIT,
  vendored in `src/vendor/tomlc17/`.
- Built for [NextUI](https://github.com/LoveRetro/NextUI).
