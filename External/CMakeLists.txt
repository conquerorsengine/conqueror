# External Dependencies

# Their code is not changed, so their compiler warnings are not shown (the options of our own code come after this folder, see the main
# CMakeLists.txt). GCC and Clang: -w also wins over the -Wall a library adds for itself. MSVC: /W0, and a library's own level is taken out again at the
# end of this file (two levels in one command line are a warning too, D9025; so is /w next to the level Visual Studio projects always write)
if(MSVC)
    add_compile_options(/W0)
else()
    add_compile_options(-w)
endif()

# Build every external library with -fPIC (for shared library support)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Third-party libraries are static. (On the desktop GLFW's OFF option defined it first; in builds without GLFW
# — Android — Assimp's ON default was written into the cache and made spdlog / glslang / Jolt shared.)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)

# GLFW
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "QNX" OR EMSCRIPTEN OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    # iOS / iPadOS: Engine/src/Platform/iOS/GLFWiOS.mm (UIKit + CAMetalLayer). Android / QNX have no GLFW: the engine provides the same API with
    # Engine/src/Platform/Android/GLFWAndroid.cpp (NativeActivity + EGL) and Engine/src/Platform/QNX/GLFWQnx.cpp (Screen + EGL). Web:
    # Emscripten's GLFW 3 implementation (contrib.glfw3, the browser canvas) is linked, the headers are the same. HarmonyOS:
    # Engine/src/Platform/OHOS/GLFWOhos.cpp (XComponent + EGL)
    add_library(glfw INTERFACE)
    target_include_directories(glfw INTERFACE glfw/include)
else()
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    # Without the Wayland headers (the OpenBSD / NetBSD base system, GNU/Hurd) GLFW is built with X11 only; a GLFW_BUILD_WAYLAND the user
    # set explicitly is left as it is
    if(UNIX AND NOT APPLE AND NOT DEFINED GLFW_BUILD_WAYLAND)
        find_path(CQ_WAYLAND_CLIENT_INCLUDE wayland-client-core.h)
        if(NOT CQ_WAYLAND_CLIENT_INCLUDE)
            message(STATUS "Wayland headers not found: GLFW is built with X11 only")
            set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
        endif()
    endif()
    add_subdirectory(glfw)
    # GNU/Hurd's glibc needs a feature macro for clock_gettime / CLOCK_MONOTONIC (on Linux GLFW defines it itself)
    if(CMAKE_SYSTEM_NAME STREQUAL "GNU")
        target_compile_definitions(glfw PRIVATE _GNU_SOURCE)
    endif()
endif()

# GLAD
add_library(glad STATIC
    glad/src/glad.c
)
target_include_directories(glad PUBLIC glad/include)

# GLM
add_subdirectory(glm)

# glslang (the GLSL -> SPIR-V compiler; the shader cache and the Vulkan / Metal / DX path)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_PCH OFF CACHE BOOL "" FORCE)
add_subdirectory(glslang)

# SPIRV-Cross (reflection + cross-compiling to GLSL / HLSL / MSL)
set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SHARED OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_STATIC ON CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_C_API OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_CPP OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_UTIL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
add_subdirectory(SPIRV-Cross)

# spdlog
add_subdirectory(spdlog)

# ImGui
# If the engine is built as a DLL, Engine.dll and the exe must share the same ImGui context (GImGui); imgui is then a
# shared DLL. Default: the engine is static on Windows / macOS (a single copy), imgui is static too.
option(CQ_IMGUI_SHARED "Build ImGui/ImGuizmo as DLLs (only needed with a DLL engine on Windows)" OFF)
if(WIN32 AND CQ_IMGUI_SHARED)
    add_library(imgui SHARED
        imgui/imgui.cpp
        imgui/imgui_demo.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui_automation/CQImGuiAutomation.cpp
    )
    # NOTE: target_compile_definitions splits a value with parentheses in the VS vcxproj;
    # the /D flag is passed verbatim with compile_options. MinGW (GCC / Clang) uses the normal definition.
    if(MSVC)
        target_compile_options(imgui PRIVATE "/DIMGUI_API=__declspec(dllexport)")
        target_compile_options(imgui INTERFACE "/DIMGUI_API=__declspec(dllimport)")
    else()
        target_compile_definitions(imgui PRIVATE "IMGUI_API=__declspec(dllexport)")
        target_compile_definitions(imgui INTERFACE "IMGUI_API=__declspec(dllimport)")
    endif()
else()
    add_library(imgui STATIC
        imgui/imgui.cpp
        imgui/imgui_demo.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui_automation/CQImGuiAutomation.cpp
    )
endif()
target_include_directories(imgui PUBLIC imgui imgui_automation)
# UI automation hooks (the engine's Automation system finds / clicks widgets by label)
target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_TEST_ENGINE)

# ImNodes
add_library(imnodes STATIC
    imnodes/imnodes.cpp
    imnodes/imnodes_internal.h
    imnodes/imnodes.h
)
target_include_directories(imnodes PUBLIC imnodes)
target_link_libraries(imnodes PUBLIC imgui)

# ImGuiColorTextEdit
add_library(imguicolortextedit STATIC
    ImGuiColorTextEdit/TextEditor.cpp
)
target_include_directories(imguicolortextedit PUBLIC ImGuiColorTextEdit)
target_link_libraries(imguicolortextedit PUBLIC imgui)

# yaml-cpp
set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
add_subdirectory(yaml-cpp)

# EnTT
add_subdirectory(entt)

# ImGuizmo
# ImGuizmo.h used to reuse the IMGUI_API macro for its own API; when imgui
# was a shared DLL the macro turned into dllimport and broke the static imguizmo
# link. ImGuizmo.h now uses IMGUZMO_API; on Windows imguizmo is a shared DLL
# too (one state, one context).
if(WIN32 AND CQ_IMGUI_SHARED)
    add_library(imguizmo SHARED
        ImGuizmo/ImGuizmo.cpp
    )
    if(MSVC)
        target_compile_options(imguizmo PRIVATE "/DIMGUZMO_API=__declspec(dllexport)")
        target_compile_options(imguizmo INTERFACE "/DIMGUZMO_API=__declspec(dllimport)")
    else()
        target_compile_definitions(imguizmo PRIVATE "IMGUZMO_API=__declspec(dllexport)")
        target_compile_definitions(imguizmo INTERFACE "IMGUZMO_API=__declspec(dllimport)")
    endif()
else()
    add_library(imguizmo STATIC
        ImGuizmo/ImGuizmo.cpp
    )
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "NetBSD")
    target_compile_definitions(imguizmo PRIVATE alloca=__builtin_alloca)   # the C library's alloca does not work in strict C++ mode (the linker warns)
endif()
target_include_directories(imguizmo PUBLIC ImGuizmo)
target_link_libraries(imguizmo PUBLIC imgui)

# STB
add_library(stb STATIC
    stb/stb_image_impl.cpp
)
target_include_directories(stb PUBLIC stb)

# FreeType
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
# FreeType is built with FT_DISABLE_ZLIB, without its own bundled zlib;
# the ZLIB_* left in the cache from earlier are cleared here so they do not break freetype
unset(ZLIB_FOUND CACHE)
unset(ZLIB_FOUND)
unset(ZLIB_INCLUDE_DIR CACHE)
unset(ZLIB_INCLUDE_DIRS CACHE)
unset(ZLIB_LIBRARY CACHE)
unset(ZLIB_LIBRARIES CACHE)
add_subdirectory(freetype)

# zlib — the copy in External is used (Windows has no system zlib; Assimp uses it too)
# FreeType is built with FT_DISABLE_ZLIB and does not expect ZLIB; ZLIB_* is given here for Assimp.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/zlib/CMakeLists.txt")
    set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    # Only the static one is linked. The shared one (nobody used it) lay next to the engine and could hide the system's libz.so.1 from GTK
    set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(zlib)
else()
    message(WARNING "zlib not found in External/zlib")
endif()

# Assimp (uses External/zlib)
set(ZLIB_FOUND TRUE)
set(ZLIB_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/zlib;${CMAKE_CURRENT_BINARY_DIR}/zlib")
set(ZLIB_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/zlib;${CMAKE_CURRENT_BINARY_DIR}/zlib")
set(ZLIB_LIBRARY zlibstatic)
set(ZLIB_LIBRARIES zlibstatic)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB OFF CACHE BOOL "" FORCE)
set(CMAKE_POLICY_DEFAULT_CMP0175 OLD)   # its custom commands for MSVC do not say when they run; CMake asks for that since 3.31
add_subdirectory(assimp)
unset(CMAKE_POLICY_DEFAULT_CMP0175)
# MinGW (msvcrt): with the old CRT version assimp picks _fstat32, which msvcrt.dll does not export; make it take the _fstat64 path
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_definitions(assimp PRIVATE __MSVCRT_VERSION__=0x0601)
endif()

# NFD (Native File Dialog) — used by the editor / launcher only; the player has no file dialog (so Android, QNX and
# player-only builds do not pull in GTK / X11). In the HarmonyOS editor the NFD functions are bound to the system's document
# picker (ArkTS DocumentViewPicker): Engine/src/Platform/OHOS/NFDOhos.cpp
if(ANDROID OR CQ_RUNTIME_ONLY OR CMAKE_SYSTEM_NAME STREQUAL "QNX" OR EMSCRIPTEN OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_library(nfd INTERFACE)
    target_include_directories(nfd INTERFACE nativefiledialog-extended/src/include)
else()
    set(NFD_PORTAL OFF CACHE BOOL "" FORCE)
    add_subdirectory(nativefiledialog-extended)
endif()

# Box2D (2D Physics)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/box2d/CMakeLists.txt)
    set(BOX2D_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(BOX2D_BUILD_TESTBED OFF CACHE BOOL "" FORCE)
    set(BOX2D_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    add_subdirectory(box2d)
else()
    message(WARNING "Box2D not found in External/box2d - 2D physics will not be available")
endif()

# JoltPhysics (3D Physics)
# QNX: Jolt does not know the platform (Core.h "Unknown platform"); on QNX 3D physics is off by default, 2D physics (Box2D) on
set(_cq_jolt_default ON)
if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
    set(_cq_jolt_default OFF)
endif()
option(CQ_ENABLE_JOLT "Build JoltPhysics (3D physics backend)" ${_cq_jolt_default})
if(CQ_ENABLE_JOLT AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JoltPhysics/Build/CMakeLists.txt)
    set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
    set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
    set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
    set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
    if(ANDROID)
        # Android (API < 29) uses emulated TLS; at link time Jolt's ThinLTO objects produced native TLS and
        # clashed with the engine's emulated TLS references (ProfileThread::sInstance)
        set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
    elseif(OHOS OR CMAKE_SYSTEM_NAME MATCHES "NetBSD|OpenBSD")
        # Jolt tests whether the compiler can optimise at link time and prints a notice either way: on HarmonyOS (it can, set below) the test project
        # loads the SDK's toolchain file, which names an old CMake; the BSD compilers cannot
        set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
    endif()
    # The rest of the project uses /MD (the dynamic CRT); Jolt's default /MT gives LNK2038
    set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
    # Jolt's GPU compute back ends (hair simulation etc.) are not used by the engine: they must not require a shader compiler
    # (glslc / dxc) or end up in the binary
    foreach(_jolt_gpu JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL JPH_USE_CPU_COMPUTE)
        set(${_jolt_gpu} OFF CACHE BOOL "" FORCE)
    endforeach()
    # A distributable binary must not require AVX / AVX2 / FMA / F16C (an x86-64-v2 baseline); a local build runs at full speed
    if(NOT CQ_NATIVE_ARCH)
        foreach(_jolt_opt USE_AVX USE_AVX2 USE_AVX512 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD)
            set(${_jolt_opt} OFF CACHE BOOL "" FORCE)
        endforeach()
    endif()
    add_subdirectory(JoltPhysics/Build)
    if(OHOS)
        set_target_properties(Jolt PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON INTERPROCEDURAL_OPTIMIZATION_DISTRIBUTION ON)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "NetBSD")
        target_compile_definitions(Jolt PUBLIC alloca=__builtin_alloca)   # as for ImGuizmo above; its headers use it too
    endif()
    # MinGW GCC: Jolt's -Werror treats the Windows API function pointer casts as errors
    if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(Jolt PRIVATE -Wno-cast-function-type)
    endif()
else()
    message(WARNING "JoltPhysics not found in External/JoltPhysics - 3D physics will not be available")
endif()

# zstd
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/zstd/build/cmake/CMakeLists.txt")
    set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(zstd/build/cmake)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib/zstd.h")
    # If the build/cmake submodule is missing, build a minimal static lib from the External/zstd/lib sources
    # (Windows has no system zstd; so the build goes on without it)
    file(GLOB ZSTD_COMMON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib/common/*.c")
    file(GLOB ZSTD_COMPRESS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib/compress/*.c")
    file(GLOB ZSTD_DECOMPRESS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib/decompress/*.c")
    file(GLOB ZSTD_DICT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib/dictBuilder/*.c")
    add_library(libzstd_static STATIC
        ${ZSTD_COMMON_SOURCES}
        ${ZSTD_COMPRESS_SOURCES}
        ${ZSTD_DECOMPRESS_SOURCES}
        ${ZSTD_DICT_SOURCES}
    )
    target_compile_definitions(libzstd_static PRIVATE ZSTD_DISABLE_ASM=1)
    set_target_properties(libzstd_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(libzstd_static PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/zstd/lib")
    message(STATUS "zstd build/cmake missing - using External/zstd/lib fallback (libzstd_static)")
else()
    message(WARNING "zstd not found - using system zstd")
endif()
# HarmonyOS's musl has no qsort_r (zstd picks GNU qsort_r when it sees __linux__): the dictionary builder uses the standard qsort
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS" AND TARGET libzstd_static)
    target_compile_definitions(libzstd_static PRIVATE ZDICT_QSORT=0)
endif()

# ENet (Networking). Web: the browser has no UDP sockets (multiplayer on the web needs WebSocket / WebRTC), ENet is not built
if(EMSCRIPTEN)
    message(STATUS "Web: ENet (UDP) and NAT traversal are not available in browsers")
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/enet/CMakeLists.txt)
    add_subdirectory(enet)
    if(MSVC)
        # Its /W3 comes after the options of this folder and stays: flags of two enums added up, two old functions of Windows
        target_compile_options(enet PRIVATE /wd5287 /wd4996)
    endif()
else()
    message(WARNING "ENet not found in External/enet - Networking will not be available")
endif()

# mbedTLS (Encryption)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/mbedtls/CMakeLists.txt")
    set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
    # New compiler-specific warnings in third-party code must not break the build (-Werror off)
    set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
    
    # GCC 15 support: Disable false positive warnings on unterminated strings & zero-init union warnings
    # (only GCC knows these flags; Clang / MinGW-Clang report an error)
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unterminated-string-initialization")
        if(CMAKE_C_COMPILER_VERSION VERSION_GREATER_EQUAL 15)
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fzero-init-padding-bits=unions")
        endif()
    elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
        include(CheckCCompilerFlag)
        check_c_compiler_flag(-Wunterminated-string-initialization CQ_CLANG_HAS_UNTERMINATED_WARNING)
        if(CQ_CLANG_HAS_UNTERMINATED_WARNING)
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unterminated-string-initialization")
        endif()
    endif()
    
    # It names CMake 3.5 as its oldest version and CMake asks for 3.10: no notice about it, only for this folder (CMake 4 has its own setting)
    if(CMAKE_VERSION VERSION_LESS 4.0)
        set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)
    else()
        set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
    endif()
    add_subdirectory("mbedtls")
    unset(CMAKE_WARN_DEPRECATED CACHE)
    unset(CMAKE_POLICY_VERSION_MINIMUM)
    if(APPLE)
        # These two are empty with this configuration, and Apple's ranlib warns about a library without a single symbol: each gets one
        foreach(_lib everest p256m)
            if(TARGET ${_lib})
                file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cq_${_lib}_symbol.c" CONTENT "const int cq_${_lib}_symbol = 1;\n")
                target_sources(${_lib} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/cq_${_lib}_symbol.c")
            endif()
        endforeach()
    endif()
else()
    message(WARNING "mbedTLS not found in External/mbedtls - Encryption will not be available")
endif()

# miniupnpc (NAT Traversal)
if(EMSCRIPTEN)
    # the browser has no UPnP
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/miniupnpc/CMakeLists.txt)
    set(UPNPC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(UPNPC_BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
    set(UPNPC_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(UPNPC_BUILD_STATIC ON CACHE BOOL "" FORCE)
    add_subdirectory(miniupnpc)
else()
    message(WARNING "miniupnpc not found in External/miniupnpc - NAT traversal will not be available")
endif()

# Luau (the Roblox Lua dialect): the scripting VM + compiler + native code generator
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_WEB OFF CACHE BOOL "" FORCE)
set(LUAU_WERROR OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_SHARED OFF CACHE BOOL "" FORCE)
add_subdirectory(luau)

# Crunch (crnlib): the real encoder / decoder behind Use Crunch Compression
add_subdirectory(crunch)
foreach(luau_target Luau.Common Luau.Ast Luau.Bytecode Luau.Inliner Luau.Compiler Luau.Config Luau.Analysis Luau.CodeGen Luau.VM Luau.Require Luau.CLI.lib isocline)
    if(TARGET ${luau_target})
        set_target_properties(${luau_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
endforeach()

# MSVC: /W0 is the only warning level (see the top of this file)
function(cq_only_level_zero directory)
    get_property(_targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_target IN LISTS _targets)
        get_target_property(_options ${_target} COMPILE_OPTIONS)
        if(NOT _options)
            set(_options "")
        endif()
        # Twice: two levels in a row share the separator. ":" and ">": inside a generator expression (yaml-cpp)
        foreach(_pass RANGE 1)
            string(REGEX REPLACE "(^|[;:])[/-](W[0-4]|Wall|WX|w)([;>]|$)" "\\1\\3" _options "${_options}")
        endforeach()
        list(APPEND _options /W0)
        set_property(TARGET ${_target} PROPERTY COMPILE_OPTIONS "${_options}")
    endforeach()
    get_property(_subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(_subdirectory IN LISTS _subdirectories)
        cq_only_level_zero("${_subdirectory}")
    endforeach()
endfunction()
if(MSVC)
    cq_only_level_zero("${CMAKE_CURRENT_SOURCE_DIR}")
endif()
