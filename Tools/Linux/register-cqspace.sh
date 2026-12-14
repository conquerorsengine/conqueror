#!/bin/sh
# Opens .cqspace files with the Conqueror Player (264): MIME type + .desktop entry + icon, for this user only. usage:
# Tools/Linux/register-cqspace.sh <the conquerorsruntime folder>   (e.g. the bin/ folder of the hub installation)
set -e
BIN="$(cd "${1:?give the folder of conquerorsruntime}" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
[ -x "$BIN/conquerorsruntime" ] || { echo "no conquerorsruntime in $BIN" >&2; exit 1; }
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p "$APPS"
sed "s|^Exec=conquerorsruntime|Exec=\"$BIN/conquerorsruntime\"|" "$HERE/conqueror-player.desktop" > "$APPS/conqueror-player.desktop"
xdg-mime install --novendor "$HERE/conqueror-cqspace.xml"
ICON="$BIN/Resources/Logo/AppIcon/conqueror_256.png"
[ -f "$ICON" ] && xdg-icon-resource install --novendor --size 256 "$ICON" conqueror-engine || true
xdg-mime default conqueror-player.desktop application/x-cqspace
update-desktop-database "$APPS" 2>/dev/null || true
echo ".cqspace files now open with $BIN/conquerorsruntime"
