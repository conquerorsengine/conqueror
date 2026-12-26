#!/usr/bin/env bash
# Conqueror's Engine as a .deb (Debian, Ubuntu, Mint) and a .rpm (Fedora, RHEL, openSUSE). usage, on Debian / Ubuntu with dpkg-dev and rpm:
#   make_linux_packages.sh <the extracted editor archive: bin/ lib/ Tools/ conqueror-install.json> <version> <x86_64|aarch64> <out dir>
# Everything lies in /opt/conquerorsengine; /usr/bin has the commands conquerorslauncher and conquerorsengine, the menu entry starts the Launcher. The install is
# read-only for the user: modules, the window layout and the shader cache go to ~/.local/share/ConquerorEngine (EditorInstalls::ModulesDir)
set -euo pipefail
SRC=$(cd "$1" && pwd); VERSION=$2; ARCH=$3; mkdir -p "$4"; OUT=$(cd "$4" && pwd)
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
case $ARCH in x86_64) DEBARCH=amd64 ;; aarch64) DEBARCH=arm64 ;; *) echo "unknown architecture: $ARCH" >&2; exit 1 ;; esac
[ -x "$SRC/bin/conquerorslauncher" ] && [ -f "$SRC/conqueror-install.json" ] || { echo "$SRC is not an extracted editor archive" >&2; exit 1; }
SUMMARY="Game engine and editor for 2D and 3D games"
DESCRIPTION="The Launcher (project hub), the editor and the Linux player of Conqueror's Engine."
URL=https://conquerorsengine.com
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
TREE=$WORK/tree; APP=/opt/conquerorsengine
mkdir -p "$TREE$APP" "$TREE/usr/bin" "$TREE/usr/share/applications" "$TREE/usr/share/doc/conquerorsengine"
cp -a "$SRC"/. "$TREE$APP/"
# The programs find their files beside themselves: started by their whole path, not through a link
for program in conquerorslauncher conquerorsengine; do
    printf '#!/bin/sh\nexec %s/bin/%s "$@"\n' "$APP" "$program" > "$TREE/usr/bin/$program"
    chmod 755 "$TREE/usr/bin/$program"
done
cat > "$TREE/usr/share/applications/conquerorsengine.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Conqueror's Engine
Comment=$SUMMARY
Exec=$APP/bin/conquerorslauncher
Icon=conquerorsengine
Categories=Development;IDE;
Terminal=false
DESKTOP
for size in 16 24 32 48 64 128 256 512; do
    install -Dm644 "$ROOT/Resources/Logo/AppIcon/conqueror_$size.png" "$TREE/usr/share/icons/hicolor/${size}x$size/apps/conquerorsengine.png"
done
install -m644 "$ROOT/LICENSE" "$TREE/usr/share/doc/conquerorsengine/copyright"
chmod -R u+rwX,go+rX,go-w "$TREE"

# ---- .deb: the libraries the programs are linked with become the packages of this system that have them
mkdir -p "$WORK/shlibs/debian"
printf 'Source: conquerorsengine\n\nPackage: conquerorsengine\nArchitecture: any\nDescription: x\n' > "$WORK/shlibs/debian/control"
# Python scripting is a part that is loaded only when its Python is there: recommended, not needed (Debian 13 has no Python 3.12)
PYTHON=$(objdump -p "$TREE$APP/lib/libCQPython.so" 2>/dev/null | sed -n 's/^ *NEEDED *\(libpython[0-9.]*\.so[0-9.]*\)$/\1/p'); PYTHON=${PYTHON%%.so*}
mapfile -t ELF < <(find "$TREE$APP/bin" "$TREE$APP/lib" -type f ! -name 'libCQPython.so' -exec sh -c 'head -c4 "$1" | grep -q ELF' _ {} \; -print)
DEPENDS=$(cd "$WORK/shlibs" && dpkg-shlibdeps -O --ignore-missing-info -l"$TREE$APP/lib" "${ELF[@]}" 2>"$WORK/shlibs.log" | sed -n 's/^shlibs:Depends=//p') || { cat "$WORK/shlibs.log" >&2; exit 1; }
[ -n "$DEPENDS" ] || { echo "no dependencies found" >&2; cat "$WORK/shlibs.log" >&2; exit 1; }
mkdir -p "$TREE/DEBIAN"
cat > "$TREE/DEBIAN/control" <<CONTROL
Package: conquerorsengine
Version: $VERSION
Architecture: $DEBARCH
Maintainer: Conqueror's Engine <conquerorsengine@users.noreply.github.com>
Installed-Size: $(du -sk --exclude=DEBIAN "$TREE" | cut -f1)
Depends: $DEPENDS, libgl1, curl
Recommends: libvulkan1, mesa-vulkan-drivers, xdg-utils${PYTHON:+, ${PYTHON}t64 | $PYTHON}
Section: devel
Priority: optional
Homepage: $URL
Description: $SUMMARY
 $DESCRIPTION
CONTROL
dpkg-deb --root-owner-group -Zxz -b "$TREE" "$OUT/conquerorsengine-$VERSION-linux-$ARCH.deb"
rm -rf "$TREE/DEBIAN"

# ---- .rpm: rpm finds the libraries itself; the engine's own ones and the helper scripts in Tools are not asked for or offered
cat > "$WORK/engine.spec" <<SPEC
Name: conquerorsengine
Version: ${VERSION//-/\~}
Release: 1
Summary: $SUMMARY
License: MPL-2.0
URL: $URL
Requires: curl, libGL.so.1()(64bit)
Recommends: vulkan-loader, mesa-vulkan-drivers, xdg-utils${PYTHON:+, $PYTHON.so.1.0()(64bit)}
%global debug_package %{nil}
%global __os_install_post %{nil}
%global _build_id_links none
%global __provides_exclude_from ^$APP/.*\$
%global __requires_exclude_from ^$APP/Tools/.*\$
%global __requires_exclude ^(libpython.*|$(find "$TREE$APP/lib" -name '*.so*' -printf '%f\n' | sort -u | sed 's/[.+]/\\\\&/g' | paste -sd'|'))
%description
$DESCRIPTION
%install
mkdir -p %{buildroot}
cp -a "$TREE"/. %{buildroot}/
%files
%defattr(-,root,root,-)
$APP
/usr/bin/conquerorslauncher
/usr/bin/conquerorsengine
/usr/share/applications/conquerorsengine.desktop
/usr/share/icons/hicolor/*/apps/conquerorsengine.png
/usr/share/doc/conquerorsengine
SPEC
rpmbuild -bb --target "$ARCH" --define "_topdir $WORK/rpm" --define "_binary_payload w19.zstdio" "$WORK/engine.spec" > "$WORK/rpm.log" 2>&1 || { tail -40 "$WORK/rpm.log" >&2; exit 1; }
cp "$WORK/rpm/RPMS/$ARCH/"*.rpm "$OUT/conquerorsengine-$VERSION-linux-$ARCH.rpm"
ls -la "$OUT"/conquerorsengine-"$VERSION"-linux-"$ARCH".{deb,rpm}
