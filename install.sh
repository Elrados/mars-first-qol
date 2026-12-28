#!/bin/bash
# Installs or removes Mars First QoL on Linux (Steam/Proton).
#   ./install.sh             install or update
#   ./install.sh uninstall   remove
# Set GAME_DIR if the game is not found by itself.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
NAME="Mars First Logistics"

find_game() {
    local root lib
    for root in "$HOME/.steam/steam" "$HOME/.local/share/Steam" "$HOME/.steam/debian-installation" \
                "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
        [ -f "$root/steamapps/libraryfolders.vdf" ] || continue
        while read -r lib; do
            if [ -f "$lib/steamapps/common/$NAME/$NAME.exe" ]; then
                echo "$lib/steamapps/common/$NAME"
                return
            fi
        done < <(sed -n 's/.*"path"[[:space:]]*"\(.*\)".*/\1/p' "$root/steamapps/libraryfolders.vdf")
    done
}

GAME_DIR="${GAME_DIR:-$(find_game)}"
[ -f "$GAME_DIR/$NAME.exe" ] || { echo "Game not found. Try: GAME_DIR=\"/path/to/$NAME\" $0"; exit 1; }
if pgrep -f "[M]ars First Logistics\.exe" > /dev/null; then
    echo "Please close the game first."
    exit 1
fi

if [ "$1" = uninstall ]; then
    rm -f "$GAME_DIR/version.dll" "$GAME_DIR/MarsFirstQoL.log" "$GAME_DIR/MarsFirstQoL.ini"
    echo "Mars First QoL removed. You can also delete the launch option in Steam."
    exit 0
fi

DLL="$HERE/version.dll"                          # release package
[ -f "$DLL" ] || DLL="$HERE/build/version.dll"   # source folder
[ -f "$DLL" ] || { echo "version.dll not found. Run ./build.sh first."; exit 1; }
cp "$DLL" "$GAME_DIR/version.dll.new"
mv "$GAME_DIR/version.dll.new" "$GAME_DIR/version.dll"
echo "Mars First QoL installed in $GAME_DIR"
echo
echo "One more step, only needed once: in Steam, right-click the game > Properties > General > Launch options:"
echo '    WINEDLLOVERRIDES="version=n,b" %command%'
