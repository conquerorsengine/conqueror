#!/usr/bin/env bash
# The macOS release files of this machine's processor: the editor archive (.tar.gz, .zip), the disk image with the app, and the player
# with its libraries for the Mac module. usage (on a Mac, from the repository's root): build_macos.sh <arm64|x86_64> <channel>
# CROSS=1: for the other processor (GitHub has no free Apple Silicon machine at times); such an app has to be started on a machine of its own (check_mac_app.sh)
set -euo pipefail
ARCH=$1; CHANNEL=$2
CROSS_FLAGS=()
if [ "${CROSS:-0}" = 1 ]; then CROSS_FLAGS=(-DCMAKE_SYSTEM_NAME=Darwin "-DCMAKE_SYSTEM_PROCESSOR=$ARCH" "-DCMAKE_OSX_ARCHITECTURES=$ARCH"); fi
[ "$(uname -m)" = "$ARCH" ] || [ "${CROSS:-0}" = 1 ] || { echo "this machine is $(uname -m), not $ARCH"; exit 1; }

# The Python of the package, with a name the loader looks for in the package's own lib/ (the build machine's Homebrew Python was
# written into the programs up to 0.59.16: they started on no other Mac)
python3 Tools/Release/fetch_toolchain.py python "macos-$ARCH" py
DYLIB=$(ls py/lib/libpython3.*.dylib | head -1); STD=$(basename "$DYLIB" .dylib); STD=${STD#lib}
install_name_tool -id "@rpath/$(basename "$DYLIB")" "$DYLIB"
codesign --force --sign - "$DYLIB"

# macOS 13.3: the oldest system whose C++ library has everything the engine uses (std::to_chars for floating point numbers)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=13.3 \
  -DPython3_ROOT_DIR="$PWD/py" -DPython3_FIND_STRATEGY=LOCATION -DPython3_FIND_FRAMEWORK=NEVER "${CROSS_FLAGS[@]+"${CROSS_FLAGS[@]}"}"
cmake --build build --parallel
mkdir -p build/lib && cp "$DYLIB" build/lib/ && rm -rf "build/lib/$STD" && cp -R "py/lib/$STD" "build/lib/$STD" && cp py/BUNDLED.txt "build/lib/$STD/"

# Only system libraries and the package's own
for f in build/bin/conquerorsengine build/bin/conquerorslauncher build/bin/conquerorsruntime build/bin/cqs; do
  otool -L "$f" | tail -n +2 | awk '{ print $1 }' | grep -vE '^(/usr/lib/|/System/Library/|@rpath/libpython3)' && { echo "$f needs the libraries above, a user's Mac does not have them"; exit 1; }
  echo "$f: $(otool -l "$f" | awk '/LC_BUILD_VERSION/ { f = 1 } f && $1 == "minos" { print "macOS " $2; exit }'), $(lipo -archs "$f")"
done

# Where the editor and the player look for the package's Python (without it the Python scripts are off, and nothing says so)
for f in build/bin/conquerorsengine build/bin/conquerorsruntime; do
  otool -l "$f" | grep -q "path @executable_path/../lib " || { echo "$f does not look into lib/"; exit 1; }
done

python3 Tools/Release/package.py editor --bin build/bin --lib build/lib --host "macos-$ARCH" --out dist --channel "$CHANNEL" --zip
VERSION=$(python3 -c "import sys; sys.path.insert(0, 'Tools/Release'); import package; print(package.engine_version())")
mkdir -p stage && tar -xzf dist/conquerorsengine-*-macos-"$ARCH".tar.gz -C stage
Tools/Release/make_mac_app.sh stage "$VERSION" "$ARCH" dist
mkdir -p "raw/$ARCH/bin" "raw/$ARCH/lib"
cp build/bin/conquerorsruntime "raw/$ARCH/bin/" && cp -R "build/lib/$(basename "$DYLIB")" "build/lib/$STD" "raw/$ARCH/lib/"
ls -la dist
