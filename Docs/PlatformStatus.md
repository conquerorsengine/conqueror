# Platform status

What is tested where, platform by platform.

| Platform | Status |
|----------|--------|
| Linux (x86-64) | primary platform; full automated test suite passes on OpenGL and on Vulkan (with validation layers) |
| Windows (x64) | builds with MSVC or MinGW (clang/gcc); the cross-compiled build was tested under Wine on OpenGL, Vulkan, Direct3D 11 and Direct3D 12 |
| macOS | editor, player and hub build for Apple Silicon and Intel in CI (Xcode); the CI starts the app from the disk image, opens a 3D template in the editor with the Metal backend and checks the image; not tested on a physical Mac here |
| iOS / iPadOS | player app (UIKit, Metal) built on a Mac with Xcode, from Build Settings or `Tools/iOS/package_ios.py`; in CI the editor builds a 3D template for the iOS Simulator and the app runs and renders there; device builds compile and are signed with the team's certificate (not tested on a device) |
| Web | WebAssembly player (WebGL 2 or WebGPU) built with Emscripten; tested in headless Chromium |
| Android 8.0+ (arm64-v8a, x86_64) | player only (NativeActivity, OpenGL ES 3); APKs built from the editor or `Tools/Android/package_apk.py`; tested on the Android 15 emulator |
| Android Automotive OS | same APK with the automotive feature; tested on the Android 14 Automotive emulator |
| Automotive Grade Linux / Yocto | Yocto layer in `Tools/AGL/meta-conqueror` (Wayland, OpenGL ES 3.2, player only); the configuration is tested on desktop Linux, not in a real AGL image |
| QNX 7.1 / 8.0 | Screen + EGL platform layer and toolchain file; **not compiled** (needs the QNX SDP) |
| HarmonyOS 5+ PC (2in1) and tablet (arm64-v8a, x86_64) | editor and player as native libraries of a HAP app (ArkTS XComponent + EGL, OpenGL ES 3, system file picker); both compile and link with the OpenHarmony 6.0 native SDK (CI job), HAP project template and packager in `Tools/HarmonyOS`; **not run yet** (no HarmonyOS device or emulator was available) |
| FreeBSD, OpenBSD, NetBSD (x86-64) | players built in CI inside FreeBSD / OpenBSD / NetBSD virtual machines and cross-compiled from Linux; not run on a BSD desktop yet |
| Portable game (`.cqspace`) | one file that the player opens on every platform ([Docs/Learn/24-Platforms.md](Learn/24-Platforms.md#portable-game-package-cqspace)); tested with the desktop player |

See [Docs/Learn/29-Automotive.md](Learn/29-Automotive.md) for Android, Android Automotive, AGL and QNX, and
[Docs/Learn/24-Platforms.md](Learn/24-Platforms.md#harmonyos-pc-and-tablet) for HarmonyOS.
