cmake_minimum_required(VERSION 3.20)
project(ConquerorsEngine VERSION 0.59.17 LANGUAGES C CXX)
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
    # A library that several others need is named once on the link line (Apple's linker takes them in any order and warns about duplicates; CMake 3.29)
    if(POLICY CMP0156)
        cmake_policy(SET CMP0156 NEW)
    endif()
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
    # The warning level /W4 is set below, after the external libraries
    add_compile_options(/WX- /MP /utf-8 /bigobj)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    # Shipped games come from the same build: -march=native gives "illegal instruction" on other CPUs. The
    # default is a portable base (x86-64-v2: SSE4.2/POPCNT, every CPU since 2009); the native setting is
    # optional.
    option(CQ_NATIVE_ARCH "Optimize for this machine's CPU only (-march=native)" OFF)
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
        # Growable memory with threads: em++ suggests a newer kind of buffer that older browsers do not have
        add_link_options(-Wno-pthreads-mem-growth)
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
    add_compile_definitions(CQ_DEBUG_BUILD)   # not CQ_DEBUG: Log.h has a macro of that name, so "#ifdef CQ_DEBUG" was true in release builds too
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
# 0.58.0: the executables are named in lower case: conquerorsengine, conquerorslauncher, conquerorsruntime. There is ONE file per program: no
# compatibility links with the older names (ConquerorsEngine ..., ConquerorEngine ...) are created. The editor installs of older versions are still
# found by the code that looks for them (ExecutableNames.h); that code only reads.
# The CMake targets have the same names with capitals: ConquerorsEngine, ConquerorsEditor (a library), ConquerorsLauncher, ConquerorsRuntime
function(cq_executable_name target newname previousname oldname)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME ${newname})
    # Windows: the main thread's stack is 1 MB by default (Linux 8 MB). The editor of the FPS template died silently (no crash report, the log ended)
    # in the middle of the Arms_Male.glb import in every run on the CI runner and now and then on a laptop: deep recursion and large frames of the model import
    # (and of the scene loading around it) do not fit into 1 MB; a stack overflow leaves no report. 16 MB is only reserved address space.
    if(WIN32)
        if(MSVC)
            target_link_options(${target} PRIVATE "/STACK:16777216")
        else()
            target_link_options(${target} PRIVATE "-Wl,--stack,16777216")
        endif()
    endif()
endfunction()

add_subdirectory(External)

# Compiler warnings: all of them for our own code, none for the external libraries. Their sources stay as their authors wrote them, so their warnings
# are not ours to fix, and thousands of them hid the ones that are. External/ was added before these options (and switches its own warnings off);
# its headers count as system headers in our files
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()
function(cq_external_headers_are_system directory)
    get_property(_targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_target IN LISTS _targets)
        get_target_property(_includes ${_target} INTERFACE_INCLUDE_DIRECTORIES)
        if(_includes)
            set_property(TARGET ${_target} APPEND PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES ${_includes})
        endif()
    endforeach()
    get_property(_subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(_subdirectory IN LISTS _subdirectories)
        cq_external_headers_are_system("${_subdirectory}")
    endforeach()
endfunction()
cq_external_headers_are_system("${CMAKE_CURRENT_SOURCE_DIR}/External")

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
# libraries the HAP loads (lib/<OHOS_ARCH>/libConquerorsEditor.so, libconqueror.so); the ArkTS side gives the XComponent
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
