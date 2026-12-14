cmake_minimum_required(VERSION 3.20)
project(ConquerorEngine VERSION 0.58.0 LANGUAGES C CXX)
# The version is in two places: here and in Engine/src/Core/Base/Version.h (the editor's --version, the Hub and the release packages
# read it from there). In 0.575.3 only this one was updated, and the editor and packages thought they were 0.573.3: configuration
# stops if they differ
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/Engine/src/Core/Base/Version.h" CQ_VERSION_LINE REGEX "^#define CQ_ENGINE_VERSION \"")
if(NOT CQ_VERSION_LINE MATCHES "\"${PROJECT_VERSION}\"")
    message(FATAL_ERROR "Engine/src/Core/Base/Version.h (${CQ_VERSION_LINE}) does not match project VERSION ${PROJECT_VERSION}")
endif()
# macOS: the Metal back end is Objective-C++ (.mm). The language must be enabled at the top level: enabled
# only inside Engine/, the Ninja generator stopped with a "CMAKE_OBJCXX_COMPILE_OBJECT not set" error (the CI
# macOS job)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()
# Windows: the resource compiler (MSVC rc / MinGW windres) for the executable icon (Resources/Logo/AppIcon/Conqueror.rc)
if(WIN32)
    enable_language(RC)
    set(CQ_APP_ICON_RC "${CMAKE_SOURCE_DIR}/Resources/Logo/AppIcon/Conqueror.rc")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# C++ modules are not used: module scanning (P1689) with Ninja + GCC is unnecessary, and with an apostrophe
# in the path ("Conqueror's_Engine") GCC's module mapper could not parse the path and stopped the build
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_ENABLE_EXPORTS ON)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# So the outputs are in the same layout as on Linux (build/bin, build/lib) with the VS multi-config
# generator too
foreach(_cfg RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib)
endforeach()

# Global compiler flags
if(MSVC)
    # /utf-8: the sources are UTF-8 (non-ASCII text, icon characters); /bigobj: large translation units (EditorLayer,
    # SceneSerializer)
    add_compile_options(/W4 /WX- /MP /utf-8 /bigobj)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    # Shipped games come from the same build: -march=native gives "illegal instruction" on other CPUs. The
    # default is a portable base (x86-64-v2: SSE4.2/POPCNT, every CPU since 2009); the native setting is
    # optional.
    option(CQ_NATIVE_ARCH "Optimize for this machine's CPU only (-march=native)" OFF)
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(CQ_NATIVE_ARCH)
        add_compile_options(-march=native)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
        add_compile_options(-march=x86-64-v2)
    endif()
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-g -O0)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        add_compile_options(-O3 -DNDEBUG)
    endif()
endif()

# MinGW (GCC/Clang) Windows build: the C++ runtime is linked statically (no libc++/libstdc++ DLL needed in the game
# folder)
if(WIN32 AND NOT MSVC)
    add_link_options(-static)
endif()

# Web (Emscripten, WebAssembly): the player only. The engine threads (job pool, Jolt, texture streaming) run in Web Workers
# (SharedArrayBuffer: the page is served with COOP / COEP headers, the service worker in the Build output provides this on GitHub
# Pages / itch.io too); C++ exceptions with WebAssembly exceptions (all current browsers)
if(EMSCRIPTEN)
    set(CQ_RUNTIME_ONLY ON CACHE BOOL "" FORCE)
    # Player Settings > Web > Threads: when off (the default, opens on any server) the engine starts no threads, the
    # jobs run in order on the main thread
    option(CQ_WEB_THREADS "Web player with threads (SharedArrayBuffer, needs COOP / COEP)" OFF)
    add_compile_options(-fwasm-exceptions)
    add_link_options(-fwasm-exceptions)
    if(CQ_WEB_THREADS)
        add_compile_options(-pthread)
        add_link_options(-pthread)
        add_compile_definitions(CQ_WEB_THREADS=1)
    endif()
endif()

# HarmonyOS (the OpenHarmony NDK toolchain): the toolchain file gives --gcc-toolchain to every compile, and clang counts it
# as an unused argument; so third-party code compiled with -Werror (Jolt) does not stop on this warning
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_compile_options(-Wno-unused-command-line-argument)
endif()

# Debug/Release configurations
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_definitions(CQ_DEBUG)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_definitions(CQ_RELEASE)
endif()

# Memory bug hunting: cmake -DCQ_ENABLE_ASAN=ON (only the engine / editor code is instrumented)
option(CQ_ENABLE_ASAN "Build engine/editor code with AddressSanitizer + UBSan" OFF)
function(cq_apply_sanitizers target)
    if(CQ_ENABLE_ASAN AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize=vptr)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

# External dependencies
# 0.58.0: the executables are named in lower case: conquerorsengine, conquerorslauncher, conquerorsruntime. The names of earlier releases (the CamelCase
# "Conqueror's" names of 0.57.x: ConquerorsEngine ..., and the first names: ConquerorEngine ...) stay in the same folder as compatibility
# links: the users' shortcuts, scripts and the Hub of older versions keep working. Windows and macOS do not tell the case apart: a name that is
# the new name in another case is not linked (it would be the file itself).
# The CMake target names do not change (like --target ConquerorRuntime in CI and the build scripts)
function(cq_executable_name target newname previousname oldname)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME ${newname})
    if(EMSCRIPTEN OR ANDROID OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "OHOS")
        return()
    endif()
    string(TOLOWER "${newname}" _cq_new_lower)
    foreach(_cq_link ${previousname} ${oldname})
        string(TOLOWER "${_cq_link}" _cq_link_lower)
        if((WIN32 OR APPLE) AND _cq_link_lower STREQUAL _cq_new_lower)
            continue()
        endif()
        if(WIN32)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_FILE_DIR:${target}>/${_cq_link}.exe"
                COMMAND ${CMAKE_COMMAND} -E create_hardlink "$<TARGET_FILE:${target}>" "$<TARGET_FILE_DIR:${target}>/${_cq_link}.exe"
                VERBATIM)
        else()
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_FILE_DIR:${target}>/${_cq_link}"
                COMMAND ${CMAKE_COMMAND} -E create_symlink "$<TARGET_FILE_NAME:${target}>" "$<TARGET_FILE_DIR:${target}>/${_cq_link}"
                VERBATIM)
        endif()
    endforeach()
endfunction()

add_subdirectory(External)

# Engine Core
add_subdirectory(Engine)

# Engine + player only: Android (the NDK toolchain; libconqueror.so, NativeActivity) and embedded / automotive Linux
# images (AGL, Yocto: -DCQ_RUNTIME_ONLY=ON). The editor, the launcher and the command line tools are desktop
# applications. APK packaging: Tools/Android/package_apk.py, the AGL layer: Tools/AGL/meta-conqueror
option(CQ_RUNTIME_ONLY "Build only the engine and the game player (embedded / automotive images)" OFF)
# iOS / iPadOS (CMAKE_SYSTEM_NAME=iOS, Tools/iOS/package_ios.py): the player app only (.app)
if(ANDROID OR CQ_RUNTIME_ONLY OR CMAKE_SYSTEM_NAME STREQUAL "QNX" OR IOS)
    add_subdirectory(Runtime)
    return()
endif()

# HarmonyOS PC / tablet (the OpenHarmony native SDK toolchain, CMAKE_SYSTEM_NAME=OHOS): the editor and the player are shared
# libraries the HAP loads (lib/<OHOS_ARCH>/libConquerorEditor.so, libconqueror.so); the ArkTS side gives the XComponent
# surface. The launcher (hub) and the command line tools cannot run as separate processes (a HAP app is a single process). The
# HAP template and packager: Tools/HarmonyOS
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_subdirectory(Editor)
    add_subdirectory(Runtime)
    add_subdirectory(Main)
    return()
endif()

# Editor
add_subdirectory(Editor)

# Launcher
add_subdirectory(Launcher)

# Runtime
add_subdirectory(Runtime)

# Main executable
add_subdirectory(Main)

# Command line tools (cqs: ConquerorScript)
add_subdirectory(Tools/cqs)
