#!/usr/bin/env bash
# The .deb and .rpm the way a user has them: installed by the system's package manager, started as a normal user through the command in /usr/bin, and removed.
# In fresh containers of Ubuntu, Debian and Fedora, on the software renderer. usage: check_linux_packages.sh <path of both files without .deb / .rpm>
# The Launcher makes a 3D project and opens it; the editor must show its first frame and close, and nothing may have been written into /opt
set -euo pipefail
FILES=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
ENGINE=$(command -v docker || command -v podman)
ln "$FILES.deb" "$WORK/engine.deb" 2>/dev/null || cp "$FILES.deb" "$WORK/engine.deb"
ln "$FILES.rpm" "$WORK/engine.rpm" 2>/dev/null || cp "$FILES.rpm" "$WORK/engine.rpm"
cat > "$WORK/inside.sh" <<'I'
set -eu
case $1 in
    deb) export DEBIAN_FRONTEND=noninteractive; apt-get update -qq >/dev/null
         apt-get install -y -qq --no-install-recommends /w/engine.deb >/tmp/install.log 2>&1 || { tail -30 /tmp/install.log; exit 1; }
         apt-get install -y -qq --no-install-recommends xvfb xauth libgl1-mesa-dri procps >/dev/null 2>&1 ;;
    rpm) dnf install -y -q --setopt=install_weak_deps=False /w/engine.rpm >/tmp/install.log 2>&1 || { tail -30 /tmp/install.log; exit 1; }
         dnf install -y -q --setopt=install_weak_deps=False xorg-x11-server-Xvfb xauth mesa-dri-drivers util-linux procps-ng >/dev/null 2>&1 ;;
esac
echo "installed: $(du -sm /opt/conquerorsengine | cut -f1) MB; $(ls /usr/share/applications/conquerorsengine.desktop /usr/share/icons/hicolor/256x256/apps/conquerorsengine.png | wc -l) of 2 menu files"
missing=$(ldd /opt/conquerorsengine/bin/conquerorslauncher /opt/conquerorsengine/bin/conquerorsengine /opt/conquerorsengine/bin/conquerorsruntime | grep "not found" || true)
[ -z "$missing" ] || { echo "missing libraries: $missing"; exit 1; }
useradd -m tester; touch /tmp/before; sleep 1
cat > /tmp/run.sh <<'R'
export HOME=/home/tester CQ_HUB_CONFIG_DIR=/home/tester/hub CQ_AUDIO_NULL=1 LIBGL_ALWAYS_SOFTWARE=1 GDK_BACKEND=x11; cd ~; mkdir -p hub projects
printf 'timeout 200\nwait 20\nhub create_open basic3d FromPackage /home/tester/projects\nwait 600\nquit\n' > hub.txt
# The Launcher stays behind the editor it started until that ends
CQ_AUTOMATION=$HOME/hub.txt CQ_REAL_START=1 conquerorslauncher > launcher.txt 2>&1 &
for i in $(seq 240); do grep -qs "First frame shown" ~/.local/share/ConquerorsEngine/Logs/Conqueror.log && break; sleep 1; done
sleep 5; pgrep -f bin/conquerorsengine > /dev/null && echo "the editor runs" || { echo "the editor does not run"; tail -n 40 launcher.txt; tail -n 40 ~/.local/share/ConquerorsEngine/Logs/Conqueror.log; exit 1; }
grep -h "First frame shown" ~/.local/share/ConquerorsEngine/Logs/Conqueror.log | tail -1
grep -hiE "\[error\]|permission denied|read-only file" ~/.local/share/ConquerorsEngine/Logs/*.log | sort | uniq -c | head -20
pkill -f bin/conquerorsengine; pkill -f bin/conquerorslauncher; sleep 2; find ~/.local/share/ConquerorEngine ~/.local/share/ConquerorsEngine -maxdepth 2 | head -20
R
chmod 755 /tmp/run.sh; su tester -s /bin/bash -c "xvfb-run -a -s '-screen 0 1600x900x24' bash /tmp/run.sh"
written=$(find /opt/conquerorsengine -newer /tmp/before | head -5); [ -z "$written" ] || { echo "written into /opt: $written"; exit 1; }
case $1 in deb) apt-get remove -y -qq conquerorsengine >/dev/null 2>&1 ;; rpm) dnf remove -y -q conquerorsengine >/dev/null 2>&1 ;; esac
[ ! -e /opt/conquerorsengine ] && [ ! -e /usr/bin/conquerorslauncher ] || { echo "something is left after the removal:"; find /opt/conquerorsengine | head; exit 1; }
echo "removed without leftovers"
I
one() {   # one <image> <deb|rpm>
    "$ENGINE" run --rm --security-opt label=disable -v "$WORK:/w:ro" "$1" bash /w/inside.sh "$2" > "$WORK/$3.log" 2>&1 && r=PASS || r=FAIL
    { echo "== $r $1 (.$2)"; cat "$WORK/$3.log"; } ; [ $r = PASS ]
}
one docker.io/library/ubuntu:24.04 deb ubuntu & a=$!; one docker.io/library/debian:13 deb debian & b=$!; one registry.fedoraproject.org/fedora:43 rpm fedora & c=$!
fail=0; for p in $a $b $c; do wait $p || fail=1; done; exit $fail
