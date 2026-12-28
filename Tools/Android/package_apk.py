#!/usr/bin/env python3
"""Conqueror Engine -> Android APK packager.

Turns a built game folder (the folder Build makes in the editor: .cqproj, Assets/, Resources/, Engine/src/Shaders ...)
into a NativeActivity-based APK. The player (libconqueror.so) is compiled with the Android NDK; there is no Java code.

  python3 Tools/Android/package_apk.py <game-folder> --out MyGame.apk [--abi arm64-v8a --abi x86_64] [--build]
                                       [--automotive | --tv | --chromeos] [--install] [--run]

Requirements: the Android SDK (build-tools: aapt2, zipalign, apksigner; platforms/android-NN/android.jar), the NDK (only
--build), JDK (keytool / apksigner). The SDK path is $ANDROID_HOME, $ANDROID_SDK_ROOT or ~/Android/Sdk.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import struct
import zipfile
import zlib
from pathlib import Path

ENGINE_ROOT = Path(__file__).resolve().parents[2]
DEFAULT_ABIS = ["arm64-v8a", "x86_64"]
MIN_SDK = 26          # Android 8.0: AAudio, EGL/GLES 3.2 are common
TARGET_SDK = 36
AUTOMOTIVE_TARGET_SDK = 34   # apps targeting 35+ are forced to draw under the system bars
# Meta Quest (and other Android OpenXR headsets): Khronos's Android OpenXR loader is put into the APK. The same version as
# the headers (External/openxr), downloaded from Maven Central and verified with SHA-256; if External/openxr/android/<abi>/
# exists it is used
OPENXR_LOADER_VERSION = "1.1.47"
OPENXR_LOADER_SHA256 = "125d0537f99fc348c65bd84f67e43b482940aa0cb25c5e73a20f2827feb92677"
OPENXR_LOADER_URL = ("https://repo1.maven.org/maven2/org/khronos/openxr/openxr_loader_for_android/{v}/"
                     "openxr_loader_for_android-{v}.aar")
# The Google ARCore SDK (com.google.ar:core; "ARCore Additional Terms of Service",
# https://developers.google.com/ar/develop/terms): not in the repository, downloaded from Google Maven for the APK of projects
# with ARCore on and verified with SHA-256
ARCORE_VERSION = "1.57.0"
ARCORE_SHA256 = "df53bb8ea8e3a9f32e256b91909959d60b2e4c60d8fcc56b905b4c3e926f5c72"
ARCORE_MIN_APK_VERSION = "262070000"   # com.google.ar.core.min_apk_version in the AAR manifest
ARCORE_URL = "https://dl.google.com/dl/android/maven2/com/google/ar/core/{v}/core-{v}.aar"


def log(msg):
    print(f"[package_apk] {msg}", flush=True)


def fail(msg):
    print(f"[package_apk] ERROR: {msg}", file=sys.stderr, flush=True)
    sys.exit(1)


def run(cmd, **kw):
    log("$ " + " ".join(str(c) for c in cmd))
    r = subprocess.run([str(c) for c in cmd], **kw)
    if r.returncode != 0:
        fail(f"command failed ({r.returncode}): {cmd[0]}")
    return r


def version_key(name):
    return [int(p) if p.isdigit() else p for p in re.split(r"[.\-]", name)]


def find_sdk(explicit):
    for candidate in (explicit, os.environ.get("ANDROID_HOME"), os.environ.get("ANDROID_SDK_ROOT"),
                      str(Path.home() / "Android" / "Sdk"), str(Path.home() / "Library" / "Android" / "sdk"),
                      str(Path(os.environ.get("LOCALAPPDATA", "")) / "Android" / "Sdk") if os.environ.get("LOCALAPPDATA") else None):
        if candidate and (Path(candidate) / "build-tools").is_dir():
            return Path(candidate)
    fail("Android SDK not found (set ANDROID_HOME)")


def latest_dir(parent, prefix=""):
    if not parent.is_dir():
        return None
    dirs = [d for d in parent.iterdir() if d.is_dir() and d.name.startswith(prefix)]
    if not dirs:
        return None
    return max(dirs, key=lambda d: version_key(d.name[len(prefix):]))


def tool(build_tools, name):
    for suffix in ("", ".exe", ".bat"):
        p = build_tools / (name + suffix)
        if p.exists():
            return p
    fail(f"{name} not found in {build_tools}")


def find_ndk(sdk, explicit):
    for candidate in (explicit, os.environ.get("ANDROID_NDK_HOME"), os.environ.get("ANDROID_NDK_ROOT")):
        if candidate and Path(candidate, "build", "cmake", "android.toolchain.cmake").exists():
            return Path(candidate)
    ndk = latest_dir(sdk / "ndk")
    if ndk and (ndk / "build" / "cmake" / "android.toolchain.cmake").exists():
        return ndk
    fail("Android NDK not found (sdkmanager \"ndk;29.0.14206865\" or set ANDROID_NDK_HOME)")


def build_native(sdk, ndk_arg, abi, build_root, build_type):
    """Compiles libconqueror.so for the given ABI; returns its path."""
    ndk = find_ndk(sdk, ndk_arg)
    build_dir = build_root / f"android-{abi}"
    if not (build_dir / "CMakeCache.txt").exists():
        generator = ["-G", "Ninja"] if shutil.which("ninja") else []
        run(["cmake", "-S", ENGINE_ROOT, "-B", build_dir, *generator,
             f"-DCMAKE_TOOLCHAIN_FILE={ndk / 'build' / 'cmake' / 'android.toolchain.cmake'}",
             f"-DANDROID_ABI={abi}", f"-DANDROID_PLATFORM=android-{MIN_SDK}", "-DANDROID_STL=c++_static",
             f"-DCMAKE_BUILD_TYPE={build_type}"])
    run(["cmake", "--build", build_dir, "--target", "conqueror", "-j", str(max(2, os.cpu_count() or 2))])
    lib = build_dir / "lib" / abi / "libconqueror.so"
    if not lib.exists():
        fail(f"build finished but {lib} is missing")
    return lib


def strip_library(lib, work_dir, sdk, ndk_arg):
    """Strips the debug info (NDK llvm-strip); if not found the library is used as it is."""
    try:
        ndk = find_ndk(sdk, ndk_arg)
    except SystemExit:
        return lib
    strip = next(iter(sorted((ndk / "toolchains" / "llvm" / "prebuilt").glob("*/bin/llvm-strip*"))), None)
    if not strip:
        return lib
    work_dir.mkdir(parents=True, exist_ok=True)
    out = work_dir / lib.name
    r = subprocess.run([str(strip), "--strip-unneeded", "-o", str(out), str(lib)])
    if r.returncode != 0 or not out.exists():
        return lib
    log(f"stripped {lib.name}: {lib.stat().st_size // (1024 * 1024)} MB -> {out.stat().st_size // (1024 * 1024)} MB")
    return out


def find_native(abi, lib_dir, build_root):
    candidates = []
    if lib_dir:
        candidates += [Path(lib_dir) / abi / "libconqueror.so", Path(lib_dir) / "lib" / abi / "libconqueror.so",
                       Path(lib_dir) / "libconqueror.so"]
    candidates += [build_root / f"android-{abi}" / "lib" / abi / "libconqueror.so",
                   build_root / f"android-{abi}" / "lib" / "libconqueror.so"]
    for c in candidates:
        if c.exists():
            return c
    return None


def read_project(game_dir):
    """(.cqproj path, game name, version) — a simple YAML read (no dependencies)."""
    projects = sorted(game_dir.glob("*.cqproj"))
    if not projects:
        fail(f"no .cqproj in {game_dir} (build the game in the editor first, or pass the project folder)")
    text = projects[0].read_text(encoding="utf-8", errors="replace")
    name = re.search(r"^\s*Name:\s*(.+?)\s*$", text, re.M)
    version = re.search(r"^\s*Version:\s*(.+?)\s*$", text, re.M)
    clean = lambda m, d: (m.group(1).strip().strip("'\"") if m else d) or d
    return projects[0], clean(name, projects[0].stem), clean(version, "1.0")


def is_desktop_binary(path):
    if path.suffix.lower() in (".exe", ".dll", ".so", ".dylib", ".pdb"):
        return True
    if path.suffix == "" and path.is_file():
        with open(path, "rb") as f:
            return f.read(4) == b"\x7fELF"
    return False


def collect_game_files(game_dir):
    """The files to package in the game folder (except the desktop binaries and lib/)."""
    files = []
    for root, dirs, names in os.walk(game_dir):
        rel_root = Path(root).relative_to(game_dir)
        if rel_root == Path("."):
            dirs[:] = [d for d in dirs if d not in ("lib", "Library", "Logs", "Temp", ".git")]
        dirs.sort()
        for n in sorted(names):
            p = Path(root) / n
            if rel_root == Path(".") and is_desktop_binary(p):
                continue
            if n in ("imgui.ini",) or n.endswith((".log", ".tmp")):
                continue
            files.append(p.relative_to(game_dir).as_posix())
    return files


def read_png_rgba(path):
    """An 8-bit RGB / RGBA, non-interlaced PNG -> (width, height, RGBA bytes); None if not supported (no extra library needed)"""
    data = Path(path).read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos, idat, w = 8, b"", 0
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or ctype not in (2, 6) or interlace:
                return None
            bpp = 4 if ctype == 6 else 3
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = w * bpp
    out, prev, i = bytearray(), bytearray(stride), 0
    for _ in range(h):
        f, line = raw[i], bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        for x in range(w):
            px = line[x * bpp:x * bpp + bpp]
            out += px if bpp == 4 else px + b"\xff"
    return w, h, bytes(out)


def write_png(path, w, h, rgba):
    rows = b"".join(b"\x00" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    chunk = lambda k, d: struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d) & 0xFFFFFFFF)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def make_tv_banner(icon, out):
    """The Android TV launcher banner (320x180): a dark background, the icon in the middle (a plain background if none)"""
    w, h = 320, 180
    px = bytearray(b"\x1c\x24\x38\xff" * (w * h))
    img = read_png_rgba(icon) if icon and Path(icon).is_file() else None
    if img:
        iw, ih, data = img
        size = 140
        x0, y0 = (w - size) // 2, (h - size) // 2
        for y in range(size):
            sy = y * ih // size
            for x in range(size):
                sx = x * iw // size
                r, g, b, a = data[(sy * iw + sx) * 4:(sy * iw + sx) * 4 + 4]
                o = ((y0 + y) * w + x0 + x) * 4
                for k, v in enumerate((r, g, b)):
                    px[o + k] = (v * a + px[o + k] * (255 - a)) // 255
    write_png(out, w, h, bytes(px))


def icon_look(path):
    """What the icon is: ("tile", colour of its edge) for a filled square, also with round corners; ("shape", a background it can be seen on) for a logo"""
    img = read_png_rgba(path)
    if not img:
        return "tile", "#1c2438"
    w, h, data = img
    at = lambda x, y: data[(y * w + x) * 4:(y * w + x) * 4 + 4]
    edge = []
    for i in range(33):
        x, y = w // 4 + i * (w // 2) // 32, h // 4 + i * (h // 2) // 32
        edge += [at(x, 1), at(x, h - 2), at(1, y), at(w - 2, y)]
    filled = [c for c in edge if c[3] > 200]
    if len(filled) > 0.9 * len(edge):
        return "tile", "#%02x%02x%02x" % tuple(sum(c[k] for c in filled) // len(filled) for k in range(3))
    seen = [c for c in (at(x, y) for y in range(0, h, max(h // 64, 1)) for x in range(0, w, max(w // 64, 1))) if c[3] > 128]
    bright = sum(0.21 * c[0] + 0.72 * c[1] + 0.07 * c[2] for c in seen) / max(len(seen), 1)
    return "shape", "#1c2438" if bright > 160 else "#ffffff"


def icon_inset(icon, percent):
    """The free room around the icon in a square picture: percent on every side, more above and below (or beside) an icon that is not square"""
    head = Path(icon).read_bytes()[:24]
    w, h = struct.unpack(">II", head[16:24]) if head[:8] == b"\x89PNG\r\n\x1a\n" else (1, 1)
    side = 100 - 2 * percent
    x, y = ((100 - side * min(a / b, 1.0)) / 2 for a, b in ((w, h), (h, w)))
    return " ".join(f'android:inset{name}="{value:.1f}%"' for name, value in (("Left", x), ("Right", x), ("Top", y), ("Bottom", y)))


def write_icon_resources(res, icon):
    """The launcher icon as an adaptive icon (without one Android puts it small into a white box, in the launcher and on the launch screen) and the launch
    screen's picture: the icon in its own shape"""
    kind, colour = icon_look(icon)
    for folder in ("mipmap-xxxhdpi", "mipmap-anydpi-v26", "drawable-nodpi", "drawable", "values"):
        (res / folder).mkdir(parents=True, exist_ok=True)
    shutil.copyfile(icon, res / "mipmap-xxxhdpi" / "ic_launcher.png")
    shutil.copyfile(icon, res / "drawable-nodpi" / "cq_icon.png")
    # The launcher shows the middle 72 of the layer's 108 dp: a tile fills them, a logo stays inside the circle of 66 dp
    (res / "mipmap-anydpi-v26" / "ic_launcher.xml").write_text(f"""<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/cq_icon_background"/>
    <foreground><inset android:drawable="@drawable/cq_icon" {icon_inset(icon, 16.6 if kind == 'tile' else 27)}/></foreground>
</adaptive-icon>
""", encoding="utf-8")
    # The launch screen's picture is 288 dp wide, what lies in the circle of 192 dp is seen
    (res / "drawable" / "cq_splash.xml").write_text(f"""<?xml version="1.0" encoding="utf-8"?>
<inset xmlns:android="http://schemas.android.com/apk/res/android" android:drawable="@drawable/cq_icon" {icon_inset(icon, 27)}/>
""", encoding="utf-8")
    return colour, "#000000" if kind == "tile" else colour


def write_theme(res, parent, icon, splash_background):
    """The app's theme: the system's launch screen (Android 12 and newer always shows one) and the window before the first frame have the same background"""
    head = '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n'
    base = (f'    <style name="CqApp" parent="{parent}">\n'
            '        <item name="android:windowBackground">@color/cq_splash_background</item>\n')
    for folder in ("values", "values-v31"):
        (res / folder).mkdir(parents=True, exist_ok=True)
    (res / "values" / "cq_theme.xml").write_text(head + (f'    <color name="cq_icon_background">{icon}</color>\n' if icon else "") +
                                                 f'    <color name="cq_splash_background">{splash_background}</color>\n' + base + "    </style>\n</resources>\n",
                                                 encoding="utf-8")
    (res / "values-v31" / "cq_theme.xml").write_text(head + base +
        '        <item name="android:windowSplashScreenBackground">@color/cq_splash_background</item>\n'
        f'        <item name="android:windowSplashScreenAnimatedIcon">{"@drawable/cq_splash" if icon else "@android:color/transparent"}</item>\n'
        "    </style>\n</resources>\n", encoding="utf-8")


def openxr_loader(abi, cache_dir):
    """libopenxr_loader.so for <abi> (the Khronos Android loader; Apache-2.0)"""
    vendored = ENGINE_ROOT / "External" / "openxr" / "android" / abi / "libopenxr_loader.so"
    if vendored.is_file():
        return vendored
    cache_dir = Path(cache_dir) / f"openxr-loader-{OPENXR_LOADER_VERSION}"
    out = cache_dir / abi / "libopenxr_loader.so"
    if out.is_file():
        return out
    cache_dir.mkdir(parents=True, exist_ok=True)
    aar = cache_dir / f"openxr_loader_for_android-{OPENXR_LOADER_VERSION}.aar"
    if not aar.is_file():
        import urllib.request
        url = OPENXR_LOADER_URL.format(v=OPENXR_LOADER_VERSION)
        log(f"downloading the OpenXR loader {OPENXR_LOADER_VERSION} from Maven Central")
        tmp = aar.with_suffix(".part")
        with urllib.request.urlopen(url, timeout=120) as r, open(tmp, "wb") as f:
            shutil.copyfileobj(r, f)
        if hashlib.sha256(tmp.read_bytes()).hexdigest() != OPENXR_LOADER_SHA256:
            tmp.unlink()
            fail("OpenXR loader download does not match its SHA-256 (not used)")
        tmp.rename(aar)
    with zipfile.ZipFile(aar) as z:
        name = f"jni/{abi}/libopenxr_loader.so"
        if name not in z.namelist():
            fail(f"the OpenXR loader has no {abi} library")
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(z.read(name))
    return out


def bundletool_jar(cache_dir):
    """bundletool (Google, Apache-2.0): comes with the Android module; otherwise downloaded from GitHub (SHA-256 from GitHub's record)"""
    env = os.environ.get("CQ_BUNDLETOOL")
    if env and Path(env).is_file():
        return Path(env)
    bundled = Path(__file__).resolve().parents[2] / "Modules" / "android" / "bundletool" / "bundletool.jar"
    if bundled.is_file():
        return bundled
    cache = Path(cache_dir) / "bundletool"
    found = sorted(cache.glob("bundletool-all-*.jar"))
    if found:
        return found[-1]
    import json
    import urllib.request
    req = urllib.request.Request("https://api.github.com/repos/google/bundletool/releases/latest", headers={"User-Agent": "conqueror"})
    with urllib.request.urlopen(req, timeout=60) as r:
        rel = json.loads(r.read())
    asset = next((a for a in rel["assets"] if a["name"].startswith("bundletool-all-") and a["name"].endswith(".jar")), None)
    if not asset or not (asset.get("digest") or "").startswith("sha256:"):
        fail("bundletool: no verifiable download found (set CQ_BUNDLETOOL to a bundletool-all.jar)")
    log(f"downloading {asset['name']} (bundletool, Apache-2.0) from GitHub")
    cache.mkdir(parents=True, exist_ok=True)
    tmp = cache / (asset["name"] + ".part")
    with urllib.request.urlopen(asset["browser_download_url"], timeout=300) as r, open(tmp, "wb") as f:
        shutil.copyfileobj(r, f)
    if hashlib.sha256(tmp.read_bytes()).hexdigest() != asset["digest"].split(":", 1)[1]:
        tmp.unlink()
        fail("bundletool download does not match its SHA-256 (not used)")
    out = cache / asset["name"]
    tmp.rename(out)
    return out


def arcore_aar(cache_dir):
    """ARCore SDK .aar (Google Maven; ARCore Additional Terms of Service)"""
    out = Path(cache_dir) / f"arcore-{ARCORE_VERSION}" / f"core-{ARCORE_VERSION}.aar"
    if out.is_file():
        return out
    import urllib.request
    out.parent.mkdir(parents=True, exist_ok=True)
    log(f"downloading the ARCore SDK {ARCORE_VERSION} from Google Maven (ARCore Additional Terms of Service)")
    tmp = out.with_suffix(".part")
    with urllib.request.urlopen(ARCORE_URL.format(v=ARCORE_VERSION), timeout=180) as r, open(tmp, "wb") as f:
        shutil.copyfileobj(r, f)
    if hashlib.sha256(tmp.read_bytes()).hexdigest() != ARCORE_SHA256:
        tmp.unlink()
        fail("ARCore SDK download does not match its SHA-256 (not used)")
    tmp.rename(out)
    return out


# A change that is not listed here ends the activity, and with it the game: a system font / theme change (assetsPaths, also sent right after
# the first boot), the language, the font size, a SIM card. The game handles all of them by itself, so every change this SDK knows is listed
CONFIG_CHANGES = ("mcc|mnc|locale|touchscreen|keyboard|keyboardHidden|navigation|screenLayout|fontScale|uiMode|orientation|density|"
                  "screenSize|smallestScreenSize|layoutDirection|colorMode|grammaticalGender|fontWeightAdjustment|assetsPaths")


def known_config_changes(platform):
    """CONFIG_CHANGES without the names an older SDK platform does not know (aapt2 refuses those)"""
    attrs = Path(platform) / "data" / "res" / "values" / "attrs_manifest.xml"
    if not attrs.is_file():
        return CONFIG_CHANGES
    text = attrs.read_text(encoding="utf-8", errors="replace")
    start = text.find('<attr name="configChanges"')
    names = set(re.findall(r'<flag name="(\w+)"', text[start:text.find("</attr>", start)])) if start >= 0 else set()
    return "|".join(n for n in CONFIG_CHANGES.split("|") if n in names) or CONFIG_CHANGES


def manifest_xml(package, label, version_code, version_name, orientation, automotive, debuggable, icon=False, variant="phone",
                 banner=False, arcore=False, player=False, config_changes=CONFIG_CHANGES):
    automotive_feature = ('    <uses-feature android:name="android.hardware.type.automotive" android:required="true"/>\n'
                          if automotive else "")
    # Android TV: the TV launcher (leanback), remote / gamepad; the same APK runs on a phone too
    # (required=false)
    if variant == "tv":
        automotive_feature += ('    <uses-feature android:name="android.software.leanback" android:required="false"/>\n'
                               '    <uses-feature android:name="android.hardware.faketouch" android:required="false"/>\n')
    # ChromeOS (an Android app): a PC-class device with a keyboard / mouse / touchpad
    if variant == "chromeos":
        automotive_feature += ('    <uses-feature android:name="android.hardware.type.pc" android:required="false"/>\n'
                               '    <uses-feature android:name="android.hardware.faketouch" android:required="false"/>\n')
    # Meta Quest: head tracking required (headsets only), the OpenXR runtime broker (the Khronos loader finds it)
    queries = ""
    app_meta = ""
    if variant == "quest":
        automotive_feature += ('    <uses-feature android:name="android.hardware.vr.headtracking" android:required="true" android:version="1"/>\n'
                               '    <uses-permission android:name="org.khronos.openxr.permission.OPENXR"/>\n'
                               '    <uses-permission android:name="org.khronos.openxr.permission.OPENXR_SYSTEM"/>\n')
        queries = ('    <queries>\n'
                   '        <provider android:authorities="org.khronos.openxr.runtime_broker;org.khronos.openxr.system_runtime_broker"/>\n'
                   '        <intent><action android:name="org.khronos.openxr.OpenXRRuntimeService"/></intent>\n'
                   '    </queries>\n')
        app_meta = '        <meta-data android:name="com.oculus.supportedDevices" android:value="quest2|questpro|quest3|quest3s"/>\n'
    # Android XR (Samsung Galaxy XR ...): developer.android.com/develop/xr/openxr/get-started: the OpenXR feature, the
    # full space (unmanaged) start mode, the system's OpenXR library (libopenxr.google.so) and the IMMERSIVE_HMD
    # category
    if variant == "androidxr":
        automotive_feature += ('    <uses-feature android:name="android.software.xr.api.openxr" android:version="0x00010000" android:required="true"/>\n'
                               '    <uses-permission android:name="org.khronos.openxr.permission.OPENXR"/>\n'
                               '    <uses-permission android:name="org.khronos.openxr.permission.OPENXR_SYSTEM"/>\n')
        queries = ('    <queries>\n'
                   '        <provider android:authorities="org.khronos.openxr.runtime_broker;org.khronos.openxr.system_runtime_broker"/>\n'
                   '        <intent><action android:name="org.khronos.openxr.OpenXRRuntimeService"/></intent>\n'
                   '    </queries>\n')
        app_meta = ('        <property android:name="android.window.PROPERTY_XR_ACTIVITY_START_MODE"\n'
                    '            android:value="XR_ACTIVITY_START_MODE_FULL_SPACE_UNMANAGED"/>\n'
                    '        <uses-native-library android:name="libopenxr.google.so" android:required="false"/>\n')
    # ARCore: the camera permission, the AR camera feature, Google Play Services for AR (if missing ARCore's install
    # activity installs it)
    has_code = "false"
    if arcore:
        has_code = "true"
        automotive_feature += ('    <uses-permission android:name="android.permission.CAMERA"/>\n'
                               '    <uses-feature android:name="android.hardware.camera.ar" android:required="true"/>\n')
        queries += ('    <queries>\n'
                    '        <package android:name="com.google.ar.core"/>\n'
                    '        <package android:name="com.android.vending"/>\n'
                    '        <intent><action android:name="com.google.android.play.core.install.BIND_INSTALL_SERVICE"/></intent>\n'
                    '    </queries>\n')
        app_meta += ('        <meta-data android:name="com.google.ar.core" android:value="required"/>\n'
                     f'        <meta-data android:name="com.google.ar.core.min_apk_version" android:value="{ARCORE_MIN_APK_VERSION}"/>\n'
                     '        <activity android:name="com.google.ar.core.InstallActivity" android:configChanges="keyboardHidden|orientation|screenSize"\n'
                     '            android:excludeFromRecents="true" android:exported="false" android:launchMode="singleTop"\n'
                     '            android:theme="@android:style/Theme.Material.Light.Dialog.Alert"/>\n')
    target_sdk = AUTOMOTIVE_TARGET_SDK if automotive else TARGET_SDK
    icon_attr = ' android:icon="@mipmap/ic_launcher"' if icon else ""
    if banner:
        icon_attr += ' android:banner="@drawable/banner"'
    # Conqueror Player (264): .cqspace files open in this app with "Open" (file manager, downloads, sharing)
    player_filter = ("""            <intent-filter>
                <action android:name="android.intent.action.VIEW"/>
                <category android:name="android.intent.category.DEFAULT"/>
                <category android:name="android.intent.category.BROWSABLE"/>
                <data android:scheme="content"/>
                <data android:scheme="file"/>
                <data android:mimeType="application/x-cqspace"/>
                <data android:mimeType="application/octet-stream"/>
            </intent-filter>
""" if player else "")
    tv_category = '                <category android:name="android.intent.category.LEANBACK_LAUNCHER"/>\n' if variant == "tv" else ""
    if variant == "quest":
        tv_category = ('                <category android:name="com.oculus.intent.category.VR"/>\n'
                       '                <category android:name="org.khronos.openxr.intent.category.IMMERSIVE_HMD"/>\n')
    if variant == "androidxr":
        tv_category = '                <category android:name="org.khronos.openxr.intent.category.IMMERSIVE_HMD"/>\n'
    # ChromeOS: the window is resizable, a 1280x720 free-form window at start
    resizable = ' android:resizeableActivity="true"' if variant == "chromeos" else ' android:resizeableActivity="false"' if variant in ("quest", "androidxr") else ""
    layout = ('            <layout android:defaultWidth="1280dp" android:defaultHeight="720dp" android:gravity="center"\n'
              '                android:minWidth="640dp" android:minHeight="360dp"/>\n') if variant == "chromeos" else ""
    return f"""<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    package="{package}" android:versionCode="{version_code}" android:versionName="{version_name}">
    <uses-sdk android:minSdkVersion="{MIN_SDK}" android:targetSdkVersion="{target_sdk}"/>
    <uses-feature android:glEsVersion="0x00030000" android:required="true"/>
    <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
    <uses-feature android:name="android.hardware.gamepad" android:required="false"/>
{automotive_feature}    <uses-permission android:name="android.permission.INTERNET"/>
{queries}    <application android:label="{label}"{icon_attr} android:hasCode="{has_code}" android:extractNativeLibs="true"
        android:isGame="true" android:appCategory="game" android:debuggable="{str(debuggable).lower()}">
{app_meta}        <activity android:name="android.app.NativeActivity" android:exported="true"
            android:configChanges="{config_changes}"
            android:screenOrientation="{orientation}" android:launchMode="singleTask"
            android:theme="@style/CqApp"{resizable}>
            <meta-data android:name="android.app.lib_name" android:value="conqueror"/>
{layout}            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
{tv_category}            </intent-filter>
{player_filter}
        </activity>
    </application>
</manifest>
"""


def ensure_keystore(path, keytool):
    if path.exists():
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    run([keytool, "-genkeypair", "-keystore", path, "-storepass", "android", "-keypass", "android", "-alias", "androiddebugkey",
         "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Android Debug,O=Android,C=US"],
        stdout=subprocess.DEVNULL)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir", nargs="?", help="built game folder (or project folder) containing the .cqproj; not needed with --player")
    ap.add_argument("--player", action="store_true", help="Conqueror Player app without a game: opens .cqspace files (264)")
    ap.add_argument("--out", help="output .apk (default: <game_dir>/../<Name>.apk)")
    ap.add_argument("--abi", action="append", help=f"target ABI (repeatable; default {' '.join(DEFAULT_ABIS)})")
    ap.add_argument("--lib-dir", help="folder with <abi>/libconqueror.so")
    ap.add_argument("--build-root", default=str(ENGINE_ROOT / "build"), help="where android-<abi> build folders live")
    ap.add_argument("--build", action="store_true", help="compile libconqueror.so with the NDK if missing")
    ap.add_argument("--rebuild", action="store_true", help="always (re)compile libconqueror.so")
    ap.add_argument("--build-type", default="Release")
    ap.add_argument("--package", help="application id (default com.conqueror.<name>)")
    ap.add_argument("--label", help="launcher label (default: project name)")
    ap.add_argument("--version-code", type=int, default=1)
    ap.add_argument("--orientation", default="sensorLandscape",
                    choices=["sensorLandscape", "landscape", "portrait", "sensorPortrait", "fullSensor", "unspecified"])
    ap.add_argument("--automotive", action="store_true", help="Android Automotive OS (requires android.hardware.type.automotive)")
    ap.add_argument("--tv", action="store_true", help="Android TV / Google TV: leanback launcher entry and banner (also installs on phones)")
    ap.add_argument("--chromeos", action="store_true", help="ChromeOS: resizable window, keyboard / mouse device class")
    ap.add_argument("--arcore", action="store_true",
                    help="Google ARCore (phones / tablets): adds the ARCore SDK from Google Maven, camera permission and AR feature")
    ap.add_argument("--androidxr", action="store_true",
                    help="Android XR headsets (Samsung Galaxy XR ...): OpenXR feature, full space start mode, bundled OpenXR loader; "
                         "default ABI arm64-v8a")
    ap.add_argument("--quest", action="store_true",
                    help="Meta Quest (Android OpenXR headsets): VR launcher category, head tracking, bundled OpenXR loader; "
                         "default ABI arm64-v8a")
    ap.add_argument("--banner", help="Android TV banner .png (320x180); default: made from --icon")
    ap.add_argument("--icon", help="launcher icon .png (square, 192 px or larger)")
    ap.add_argument("--release", action="store_true", help="not debuggable")
    ap.add_argument("--aab", action="store_true", help="Android App Bundle (.aab) for Google Play instead of an APK (bundletool + jarsigner)")
    ap.add_argument("--keystore", help="signing keystore (default: ~/.android/debug.keystore, created if missing)")
    ap.add_argument("--ks-pass", default="android")
    ap.add_argument("--key-alias", default="androiddebugkey")
    ap.add_argument("--sdk", help="Android SDK folder")
    ap.add_argument("--ndk", help="Android NDK folder")
    ap.add_argument("--install", action="store_true", help="adb install -r the APK")
    ap.add_argument("--run", action="store_true", help="start the game after installing")
    args = ap.parse_args()

    if args.player:
        game_dir = Path(tempfile.mkdtemp(prefix="cq_player_"))
        name, version_name = "Conqueror Player", "1.0"
        args.package = args.package or "com.conqueror.player"
    else:
        if not args.game_dir:
            fail("give the game folder (or use --player)")
        game_dir = Path(args.game_dir).resolve()
        if not game_dir.is_dir():
            fail(f"{game_dir} is not a folder")
        project_file, name, version_name = read_project(game_dir)
    safe = re.sub(r"[^A-Za-z0-9_]", "", name.replace(" ", "_")) or "game"
    if safe[0].isdigit():
        safe = "g" + safe
    package = args.package or f"com.conqueror.{safe.lower()}"
    label = (args.label or name).replace("&", "&amp;").replace("\"", "&quot;").replace("<", "&lt;")
    out = Path(args.out).resolve() if args.out else game_dir.parent / f"{safe}.{'aab' if args.aab else 'apk'}"
    xr = args.quest or args.androidxr
    abis = args.abi or (["arm64-v8a"] if xr else DEFAULT_ABIS)
    build_root = Path(args.build_root).resolve()

    sdk = find_sdk(args.sdk)
    build_tools = latest_dir(sdk / "build-tools")
    platform = latest_dir(sdk / "platforms", "android-")
    if not build_tools or not platform or not (platform / "android.jar").exists():
        fail(f"build-tools / platforms missing in {sdk} (sdkmanager \"build-tools;37.0.0\" \"platforms;android-{TARGET_SDK}\")")
    aapt2, zipalign, apksigner = tool(build_tools, "aapt2"), tool(build_tools, "zipalign"), tool(build_tools, "apksigner")
    log(f"SDK {sdk}  build-tools {build_tools.name}  {platform.name}  package {package}")

    # 1) Player libraries
    libs = {}
    for abi in abis:
        lib = None if args.rebuild else find_native(abi, args.lib_dir, build_root)
        if lib is None:
            if not (args.build or args.rebuild):
                fail(f"libconqueror.so for {abi} not found (pass --build to compile it with the NDK)")
            lib = build_native(sdk, args.ndk, abi, build_root, args.build_type)
        libs[abi] = lib
        log(f"{abi}: {lib} ({lib.stat().st_size // 1024} KB)")

    # 2) Game files + a version stamp (extracted again on the device when it changes)
    files = collect_game_files(game_dir)
    digest = hashlib.sha1()
    for rel in files:
        st = (game_dir / rel).stat()
        digest.update(f"{rel}\0{st.st_size}\0{int(st.st_mtime)}\n".encode())
    for abi, lib in libs.items():
        digest.update(f"{abi}\0{lib.stat().st_size}\0{int(lib.stat().st_mtime)}\n".encode())
    stamp = f"{version_name}-{digest.hexdigest()[:16]}"
    log(f"{len(files)} game files, asset version {stamp}")

    with tempfile.TemporaryDirectory(prefix="cq_apk_") as tmp:
        tmp = Path(tmp)
        # Launcher icon and launch screen
        icon = Path(args.icon) if args.icon else None
        res_flags = []
        has_icon = bool(icon and icon.is_file())
        icon_background, splash_background = None, "#000000"
        if has_icon:
            icon_background, splash_background = write_icon_resources(tmp / "res", icon)
        elif args.icon:
            log(f"icon not found: {args.icon} (APK without a launcher icon)")
        # In a car the system bars cannot be hidden: with a non-fullscreen theme and a target SDK without the edge-to-edge enforcement the window goes into the
        # area between the bars
        write_theme(tmp / "res", "android:Theme.DeviceDefault.NoActionBar" if args.automotive else "android:Theme.NoTitleBar.Fullscreen", icon_background, splash_background)
        # The Android TV banner (the TV launcher shows it instead of the icon)
        has_banner = False
        if args.tv:
            drawable = tmp / "res" / "drawable-xhdpi"
            drawable.mkdir(parents=True, exist_ok=True)
            if args.banner and Path(args.banner).is_file():
                shutil.copyfile(args.banner, drawable / "banner.png")
            else:
                make_tv_banner(icon if has_icon else None, drawable / "banner.png")
            has_banner = True
        run([aapt2, "compile", "--dir", tmp / "res", "-o", tmp / "res.zip"])
        res_flags = ["-R", tmp / "res.zip", "--auto-add-overlay"]
        # ARCore: the AAR's resources (the install activity's layout and texts) are linked, the R class is
        # generated
        arcore_dir = None
        if args.arcore:
            arcore_dir = tmp / "arcore"
            with zipfile.ZipFile(arcore_aar(build_root)) as z:
                z.extractall(arcore_dir)
            run([aapt2, "compile", "--dir", arcore_dir / "res", "-o", tmp / "arcore_res.zip"])
            res_flags += ["-R", tmp / "arcore_res.zip", "--auto-add-overlay", "--extra-packages", "com.google.ar.core",
                          "--java", tmp / "gen"]
        variant = ("tv" if args.tv else "chromeos" if args.chromeos else "quest" if args.quest else "androidxr" if args.androidxr
                   else "phone")
        orientation = "unspecified" if args.chromeos else "landscape" if xr else args.orientation
        (tmp / "AndroidManifest.xml").write_text(manifest_xml(package, label, args.version_code, version_name,
                                                              orientation, args.automotive, not args.release, has_icon,
                                                              variant, has_banner, args.arcore, args.player,
                                                              known_config_changes(platform)),
                                                 encoding="utf-8")
        base = tmp / "base.apk"
        run([aapt2, "link", "-o", base, "-I", platform / "android.jar", "--manifest", tmp / "AndroidManifest.xml",
             "--min-sdk-version", str(MIN_SDK),
             "--target-sdk-version", str(AUTOMOTIVE_TARGET_SDK if args.automotive else TARGET_SDK)] + res_flags +
            (["--proto-format"] if args.aab else []))

        # ARCore's Java side: AAR classes.jar + R classes -> classes.dex (javac + d8; NativeActivity stays without
        # code)
        dex = None
        if arcore_dir is not None:
            javac = shutil.which("javac") or fail("javac not found (install a JDK)")
            d8 = tool(build_tools, "d8")
            sources = [str(p) for p in (tmp / "gen").rglob("*.java")]
            (tmp / "rclasses").mkdir()
            run([javac, "--release", "11", "-nowarn", "-cp", platform / "android.jar", "-d", tmp / "rclasses"] + sources)
            classes = [str(p) for p in (tmp / "rclasses").rglob("*.class")]
            (tmp / "dex").mkdir()
            run([d8, "--release", "--min-api", str(MIN_SDK), "--lib", platform / "android.jar", "--output", tmp / "dex",
                 arcore_dir / "classes.jar"] + classes)
            dex = tmp / "dex" / "classes.dex"
        if args.aab:
            # App Bundle: the base module (manifest/, res/, resources.pb, assets/, lib/, dex/) -> bundletool ->
            # jarsigner
            module = tmp / "base.zip"
            with zipfile.ZipFile(base) as pz, zipfile.ZipFile(module, "w", zipfile.ZIP_DEFLATED) as z:
                for info in pz.infolist():
                    data = pz.read(info.filename)
                    if info.filename == "AndroidManifest.xml":
                        z.writestr("manifest/AndroidManifest.xml", data)
                    elif info.filename == "resources.pb" or info.filename.startswith("res/"):
                        z.writestr(info.filename, data)
                    else:
                        z.writestr("root/" + info.filename, data)
                z.writestr("assets/cq_files.txt", stamp + "\n" + "\n".join(files) + "\n")
                for rel in files:
                    z.write(game_dir / rel, "assets/" + rel)
                for abi, lib in libs.items():
                    z.write(strip_library(lib, tmp / abi, sdk, args.ndk), f"lib/{abi}/libconqueror.so")
                    if xr:
                        z.write(openxr_loader(abi, build_root), f"lib/{abi}/libopenxr_loader.so")
                    if arcore_dir is not None:
                        for name in ("libarcore_sdk_c.so", "libarcore_sdk_jni.so"):
                            z.write(arcore_dir / "jni" / abi / name, f"lib/{abi}/{name}")
                if dex is not None:
                    z.write(dex, "dex/classes.dex")
            java = shutil.which("java") or fail("java not found (install a JDK)")
            jarsigner = shutil.which("jarsigner") or fail("jarsigner not found (install a JDK)")
            bundletool = bundletool_jar(build_root)
            out.parent.mkdir(parents=True, exist_ok=True)
            run([java, "-jar", bundletool, "build-bundle", f"--modules={module}", f"--output={out}", "--overwrite"])
            keystore = Path(args.keystore) if args.keystore else Path.home() / ".android" / "debug.keystore"
            if not args.keystore:
                keytool = shutil.which("keytool") or fail("keytool not found (install a JDK)")
                ensure_keystore(keystore, keytool)
            # The Google Play upload key signature (v1 / JAR): SHA-256 + RSA
            run([jarsigner, "-keystore", keystore, "-storepass", args.ks_pass, "-keypass", args.ks_pass,
                 "-sigalg", "SHA256withRSA", "-digestalg", "SHA-256", out, args.key_alias])
            log(f"App Bundle ready: {out} ({out.stat().st_size // (1024 * 1024)} MB)")
            return

        # So aapt2's asset filter (folders starting with "_", "." files) does not drop game files: add them with zipfile
        unaligned = tmp / "unaligned.apk"
        shutil.copyfile(base, unaligned)
        stored = (".png", ".jpg", ".jpeg", ".ogg", ".mp3", ".zst", ".ktx2", ".webp")
        with zipfile.ZipFile(unaligned, "a") as z:
            z.writestr("assets/cq_files.txt", stamp + "\n" + "\n".join(files) + "\n", zipfile.ZIP_DEFLATED)
            for rel in files:
                compress = zipfile.ZIP_STORED if rel.lower().endswith(stored) else zipfile.ZIP_DEFLATED
                z.write(game_dir / rel, "assets/" + rel, compress)
            for abi, lib in libs.items():
                z.write(strip_library(lib, tmp / abi, sdk, args.ndk), f"lib/{abi}/libconqueror.so", zipfile.ZIP_DEFLATED)
                if xr:
                    z.write(openxr_loader(abi, build_root), f"lib/{abi}/libopenxr_loader.so", zipfile.ZIP_DEFLATED)
                if arcore_dir is not None:
                    for name in ("libarcore_sdk_c.so", "libarcore_sdk_jni.so"):
                        lib_path = arcore_dir / "jni" / abi / name
                        if not lib_path.is_file():
                            fail(f"the ARCore SDK has no {abi} {name}")
                        z.write(lib_path, f"lib/{abi}/{name}", zipfile.ZIP_DEFLATED)
            if dex is not None:
                z.write(dex, "classes.dex", zipfile.ZIP_DEFLATED)

        aligned = tmp / "aligned.apk"
        # -P 16: .so alignment for devices with a 16 KB page size (build-tools 35+); -p in older
        # versions
        r = subprocess.run([str(zipalign), "-P", "16", "-f", "4", str(unaligned), str(aligned)], capture_output=True, text=True)
        if r.returncode != 0:
            run([zipalign, "-p", "-f", "4", unaligned, aligned])

        keystore = Path(args.keystore) if args.keystore else Path.home() / ".android" / "debug.keystore"
        if not args.keystore:
            keytool = shutil.which("keytool") or fail("keytool not found (install a JDK)")
            ensure_keystore(keystore, keytool)
        out.parent.mkdir(parents=True, exist_ok=True)
        run([apksigner, "sign", "--ks", keystore, "--ks-pass", f"pass:{args.ks_pass}", "--ks-key-alias", args.key_alias,
             "--out", out, aligned])
    log(f"APK ready: {out} ({out.stat().st_size // (1024 * 1024)} MB)")

    if args.install or args.run:
        adb = sdk / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb")
        run([adb, "install", "-r", out])
        if args.run:
            run([adb, "shell", "am", "start", "-n", f"{package}/android.app.NativeActivity"])


if __name__ == "__main__":
    main()
