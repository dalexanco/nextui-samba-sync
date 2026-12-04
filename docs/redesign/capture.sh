#!/bin/sh
# Captures the screenshots of docs/redesign/ from the desktop build, through
# the screenshot driver (src/ui_shots.h). Local dev tool, not shipped.
#
# Needs a test Samba share on localhost:1445 with user tester/secret and a
# share "Roms" holding GBA/ (a few large files, so a sync can be caught
# mid-way), Bios/ (gba_bios.bin, scph1001.bin) and Saves/, e.g.:
#
#   docker run -d -p 1445:445 -v "$PWD/share:/share" dperson/samba \
#     -u "tester;secret" -s "Roms;/share;yes;no;no;tester" -p
#
# Usage: sh docs/redesign/capture.sh <out-dir> <before|after>
# Writes "Samba Sync.toml", a state file and a Shots/ folder into the desktop
# fake SD card (/var/tmp/nextui/sdcard) and removes them when done.
set -e

OUT=$1
VARIANT=$2
[ -n "$OUT" ] && [ -n "$VARIANT" ] || { echo "usage: $0 <out-dir> <before|after>" >&2; exit 1; }
HERE=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

SD=/var/tmp/nextui/sdcard
CONFIG="$SD/Samba Sync.toml"
STATE="$SD/.userdata/shared/samba-sync/state"

cleanup() {
    rm -f "$CONFIG" "$STATE/roms-gba.txt" "$STATE/bios.txt" "$STATE/saves.txt"
    rm -rf "$SD/Shots"
}
trap cleanup EXIT

writeConfig() {
    cat > "$CONFIG" <<'EOF'
[settings]
timeout = 3

[servers."Living Room NAS"]
host = "127.0.0.1"
port = 1445
username = "tester"
password = "secret"

[servers."Office NAS"]
host = "127.0.0.1"
port = 1445
username = "tester"
password = "wrong"

[servers."Old NAS"]
host = "127.0.0.1"
port = 1

[links."Roms GBA"]
server = "Living Room NAS"
share = "Roms"
remote = "GBA"
local = "Shots/Roms/Game Boy Advance (GBA)"
mode = "mirror"

[links."Bios"]
server = "Living Room NAS"
share = "Roms"
remote = "Bios"
local = "Shots/Bios"

[links."Saves"]
server = "Office NAS"
share = "Roms"
remote = "Saves"
local = "Shots/Saves"

[links."Screenshots"]
server = "Old NAS"
share = "Pictures"
local = "Shots/Screenshots"

[links."Music"]
server = "Home Server"
share = "Music"
local = "Shots/Music"
EOF
}

prepare() {
    cleanup
    writeConfig
    mkdir -p "$SD/Shots/Bios" "$SD/Shots/Roms/Game Boy Advance (GBA)" "$STATE"
    printf 'bios1\n' > "$SD/Shots/Bios/gba_bios.bin"
    printf 'bios2\n' > "$SD/Shots/Bios/scph1001.bin"
    # A local file the remote lacks: mirror mode will delete it.
    printf 'old\n' > "$SD/Shots/Roms/Game Boy Advance (GBA)/Old Hack (USA).gba"
    now=$(date +%s)
    cat > "$STATE/bios.txt" <<EOF
name=Bios
status=ok
time=$((now - 86400))
copied=2
bytes=12
deleted=0
errors=0
EOF
    cat > "$STATE/saves.txt" <<EOF
name=Saves
status=partial
time=$((now - 7200))
copied=14
bytes=1834567
deleted=0
errors=2
error=Not enough space	Pokemon Ruby (USA).sav
error=Write refused	Zelda Minish Cap (EU).sav
EOF
}

run() {
    # $1: script, $2: extra env (optional)
    cd "$HERE"
    env DYLD_LIBRARY_PATH=/var/tmp/nextui/lib LD_LIBRARY_PATH=/var/tmp/nextui/lib \
        SAMBASYNC_SHOTS="$1" $2 ./bin/desktop/sambasync.elf 2>&1 | grep '^shots:' || true
}

# Opening a link's detail: Y before the redesign, Y then A (options panel,
# first row) after it.
if [ "$VARIANT" = before ]; then DETAIL="key:Y;wait:300"; else DETAIL="key:Y;wait:300;key:A;wait:300"; fi

# 1. List after the check, the detail of a link with something to sync, the
#    detail of a link whose last sync failed, then a full sync.
prepare
SCRIPT="wait:500;idle;wait:300;shot:$OUT/01-list.png"
SCRIPT="$SCRIPT;$DETAIL;shot:$OUT/02-detail-new.png"
# The detail asks too before a sync that deletes; B cancels the dialog
[ "$VARIANT" = after ] && SCRIPT="$SCRIPT;key:A;wait:400;shot:$OUT/12-confirm-delete-detail.png;key:B;wait:300"
SCRIPT="$SCRIPT;key:B;wait:300"
SCRIPT="$SCRIPT;key:DOWN;key:DOWN;wait:200;shot:$OUT/03-list-error.png"
SCRIPT="$SCRIPT;$DETAIL;shot:$OUT/04-detail-errors.png;key:B;wait:300;key:UP;key:UP;wait:200"
if [ "$VARIANT" = after ]; then
    SCRIPT="$SCRIPT;key:Y;wait:300;shot:$OUT/08-options.png;key:B;wait:300"
    SCRIPT="$SCRIPT;key:START;wait:300;shot:$OUT/09-help.png;key:B;wait:300"
fi
# After the redesign, a sync that deletes local files asks first (§8): A confirms.
if [ "$VARIANT" = after ]; then
    SCRIPT="$SCRIPT;key:A;wait:400;shot:$OUT/11-confirm-delete.png;key:A;wait:1500;shot:$OUT/05-sync-running.png"
else
    SCRIPT="$SCRIPT;key:A;wait:1500;shot:$OUT/05-sync-running.png"
fi
SCRIPT="$SCRIPT;idle;wait:300;shot:$OUT/06-sync-finished.png;quit"
run "$SCRIPT"

# 2. Empty states: no configuration, then an unreadable one.
cleanup
run "wait:800;shot:$OUT/07-no-config.png;quit"
printf '[links."Roms"\nserver = \n' > "$CONFIG"
run "wait:800;shot:$OUT/07b-config-error.png;quit"

# 3. No network (after only: the driver fakes it).
if [ "$VARIANT" = after ]; then
    prepare
    # Only unreachable links: every check fails, as it would offline.
    sed -n '1,/^\[links."Roms GBA"\]/p' "$CONFIG" | sed '$d' > "$CONFIG.tmp"
    sed -n '/^\[links."Screenshots"\]/,/^$/p' "$CONFIG" >> "$CONFIG.tmp"
    mv "$CONFIG.tmp" "$CONFIG"
    run "wait:500;idle;wait:300;shot:$OUT/10-no-network.png;quit" SAMBASYNC_SHOTS_NO_NETWORK=1
fi
