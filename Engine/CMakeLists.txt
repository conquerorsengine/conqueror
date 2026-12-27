project(Engine)

# Collect all source files
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    "src/Core/*.cpp"
    "src/Platform/*.cpp"
    "src/Renderer/*.cpp"
    "src/Scene/*.cpp"
    "src/Terrain/*.cpp"
    "src/Particles/*.cpp"
    "src/Grid/*.cpp"
    "src/Timeline/*.cpp"
    "src/Addons/*.cpp"
    "src/UI/*.cpp"
    "src/Scripting/*.cpp"
    "src/XR/*.cpp"
    "src/AISystem/*.cpp"
    "src/AISystem/**/*.cpp"
    "src/Networking/*.cpp"
    "src/Networking/Encryption/*.cpp"
    "src/Networking/NAT/*.cpp"
    "src/Networking/Replication/*.cpp"
    "src/Networking/RPC/*.cpp"
)

# 3D physics: without Jolt (CQ_ENABLE_JOLT=OFF, QNX) an empty implementation is compiled instead of
# the back end
if(TARGET Jolt)
    list(FILTER ENGINE_SOURCES EXCLUDE REGEX ".*/Physics3D/JoltBackendUnavailable\\.cpp$")
else()
    list(FILTER ENGINE_SOURCES EXCLUDE REGEX ".*/Physics3D/JoltBackend\\.cpp$")
endif()

# The Tint bridge is compiled in a separate library (with Tint's include paths); it does not go into
# the engine sources
list(FILTER ENGINE_SOURCES EXCLUDE REGEX ".*/WebGPU/TintBridge\\.cpp$")

# Filter the platform-specific sources (no functionality was removed, they just must not compile on the wrong platform)
# NOTE: the files under Platform/Windows are portable GLFW code and compile on Linux too;
# only the Linux/ folder, which needs dlfcn.h, is excluded on Windows.
if(WIN32)
    list(FILTER ENGINE_SOURCES EXCLUDE REGEX "src/Platform/Linux/.*")
endif()

# Linux: shared libEngine.so is easy to shadow with another copy on LD_LIBRARY_PATH / ld.so cache.
# Static linking ships all renderer code inside the executable so you always run what you compiled.
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    option(CQ_LINUX_ENGINE_CORE_STATIC "Build Engine as static on Linux (avoids wrong libEngine.so at runtime)" OFF)
else()
    set(CQ_LINUX_ENGINE_CORE_STATIC OFF)
endif()

# Windows/macOS: the engine core is static. C++ script DLLs talk to the engine only through a C ABI (CQHostApi), so no DLL
# export list (CQ_API on every class) is needed. HarmonyOS: the editor / player .so carries the engine inside it.
if(CQ_LINUX_ENGINE_CORE_STATIC OR WIN32 OR APPLE OR ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "QNX" OR EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_library(${PROJECT_NAME} STATIC ${ENGINE_SOURCES})
else()
    add_library(${PROJECT_NAME} SHARED ${ENGINE_SOURCES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_BUILD_DLL)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_DYNAMIC_LINK)
endif()

# sljit: ConquerorScript JIT back end (x86-32/64, ARM32/64, RISC-V, PPC, s390x, LoongArch, MIPS)
set(CQ_SLJIT_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/../External/sljit/sljit_src/sljitLir.c)
# Web: WebAssembly cannot produce machine code; iOS gives no executable memory: the JIT is not compiled (CQSJit.cpp leaves it
# to the interpreter)
if(NOT EMSCRIPTEN AND NOT IOS)
    target_sources(${PROJECT_NAME} PRIVATE ${CQ_SLJIT_SOURCE})
endif()
set_source_files_properties(${CQ_SLJIT_SOURCE} PROPERTIES
    SKIP_PRECOMPILE_HEADERS ON
    COMPILE_OPTIONS "$<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>")
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../External/sljit/sljit_src)
# OpenXR headers (the loader with dlopen at run time: libopenxr_loader.so.1 / openxr_loader.dll)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../External/openxr/include)
target_compile_definitions(${PROJECT_NAME} PRIVATE SLJIT_CONFIG_AUTO=1)

# The AMD FidelityFX Super Resolution 2 SDK core (MIT): the OpenGL back end
# src/Renderer/FSR2/FSR2GL.cpp
set(CQ_FSR2_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../External/FidelityFX-FSR2/src/ffx-fsr2-api)
set(CQ_FSR2_SOURCES ${CQ_FSR2_DIR}/ffx_fsr2.cpp ${CQ_FSR2_DIR}/ffx_assert.cpp)
target_sources(${PROJECT_NAME} PRIVATE ${CQ_FSR2_SOURCES})
set_source_files_properties(${CQ_FSR2_SOURCES} PROPERTIES
    SKIP_PRECOMPILE_HEADERS ON
    COMPILE_DEFINITIONS "FFX_GCC=1"
    COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/W0,-w;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/Renderer/FSR2/fsr2_compat.h>")
target_compile_definitions(${PROJECT_NAME} PRIVATE FFX_GCC=1)

# Position Independent Code (needed for shared libraries)
set_target_properties(${PROJECT_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Symbol visibility
set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
)

# Include directories
target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
# The external libraries' headers are system headers: their compiler warnings are not shown
target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/glfw/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/glad/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/glm
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/spdlog/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/IconFontCppHeaders
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/mujoco/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/yaml-cpp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/entt/single_include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/imguizmo
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/stb
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/freetype/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/assimp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/miniaudio
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/nativefiledialog-extended/src/include
    ${CMAKE_BINARY_DIR}/External/assimp/include
)

# Link libraries
target_link_libraries(${PROJECT_NAME} PUBLIC
    glfw
    glad
    glm
    spdlog
    imgui
    yaml-cpp
    EnTT
    imguizmo
    stb
    freetype
    assimp
    glslang
    glslang-default-resource-limits
    spirv-cross-core
    spirv-cross-glsl
    spirv-cross-hlsl
    spirv-cross-msl
    spirv-cross-reflect
)


# Compression libraries
if(TARGET zlibstatic)
    target_link_libraries(${PROJECT_NAME} PUBLIC zlibstatic)
else()
    target_link_libraries(${PROJECT_NAME} PUBLIC z)
endif()

# ── Scripting languages ──
# Luau (embedded, on every platform)
target_link_libraries(${PROJECT_NAME} PRIVATE Luau.Compiler Luau.VM Luau.CodeGen)
# Crunch (crnlib): decoding .crn textures (engine) and encoding (editor build)
target_link_libraries(${PROJECT_NAME} PUBLIC crnlib)
target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_LUAU_ENABLED)

# ── Vulkan back end ── (the GL -> Vulkan 1.2/1.3 translation layer; chosen with --vulkan / CQ_RENDERER=vulkan / Player Settings)
# The headers are in External/Vulkan-Headers; the loader is opened at run time (VulkanLoader): no Vulkan SDK is needed and
# the executable opens without vulkan-1.dll / libvulkan too (falls back to OpenGL / D3D11).
if(ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "QNX" OR EMSCRIPTEN OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    # Android / QNX / HarmonyOS: OpenGL ES 3.x (EGL). The Vulkan back end is off for now since it uses a GLFW surface. Web: WebGL 2 / WebGPU. iOS:
    # Metal
    option(CQ_ENABLE_VULKAN "Build the Vulkan backend" OFF)
else()
    option(CQ_ENABLE_VULKAN "Build the Vulkan backend" ON)
endif()
if(CQ_ENABLE_VULKAN)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../External/Vulkan-Headers/include)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_VULKAN_ENABLED)
    message(STATUS "Conqueror: Vulkan backend enabled (runtime-loaded)")
endif()

# Intel XeSS: the headers in External/xess (MIT); libxess.dll (Windows only) is opened at run time
# (Upscalers/XeSSUpscaler.cpp)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../External/xess/include)

# ── NVIDIA DLSS (an optional plug-in) ── NVIDIA's DLSS SDK (the NVIDIA RTX SDKs licence: it cannot go into an open source distribution) is not in the repository:
# it is downloaded with Tools/DLSS/fetch-dlss-sdk.sh <folder> --accept-nvidia-license, and when -DCQ_DLSS_SDK_DIR=<folder> (or the environment
# variable with the same name) is given, Upscalers/DLSSUpscaler.cpp is compiled with NGX and the DLSS runtime library is copied next to the player.
# The engine draws with OpenGL; DLSS runs on NGX's Vulkan path through OpenGL <-> Vulkan image sharing (VkGLInterop): Vulkan is needed.
set(CQ_DLSS_SDK_DIR "$ENV{CQ_DLSS_SDK_DIR}" CACHE PATH "NVIDIA DLSS SDK folder (Tools/DLSS/fetch-dlss-sdk.sh); empty = build without DLSS")
if(CQ_DLSS_SDK_DIR AND EXISTS "${CQ_DLSS_SDK_DIR}/include/nvsdk_ngx.h" AND CQ_ENABLE_VULKAN
   AND (WIN32 OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")))
    # Only the DLSS file sees the NGX headers (the rest of the engine is independent of the SDK; so not everything recompiles when
    # the definition changes)
    # (as a system folder: the SDK's own warnings are not ours)
    if(MSVC)
        set(_cq_dlss_include "/external:I${CQ_DLSS_SDK_DIR}/include" "/external:W0")
    else()
        set(_cq_dlss_include "-isystem${CQ_DLSS_SDK_DIR}/include")
    endif()
    set_source_files_properties(src/Renderer/Upscalers/DLSSUpscaler.cpp PROPERTIES
        COMPILE_DEFINITIONS CQ_DLSS_ENABLED SKIP_PRECOMPILE_HEADERS ON
        COMPILE_OPTIONS "${_cq_dlss_include}")
    if(WIN32)
        target_link_libraries(${PROJECT_NAME} PUBLIC "${CQ_DLSS_SDK_DIR}/lib/Windows_x86_64/x64/nvsdk_ngx_d.lib")
        set(_cq_dlss_runtime "${CQ_DLSS_SDK_DIR}/lib/Windows_x86_64/rel/nvngx_dlss.dll")
    else()
        target_link_libraries(${PROJECT_NAME} PUBLIC "${CQ_DLSS_SDK_DIR}/lib/Linux_x86_64/libnvsdk_ngx.a" ${CMAKE_DL_LIBS})
        file(GLOB _cq_dlss_runtime "${CQ_DLSS_SDK_DIR}/lib/Linux_x86_64/rel/libnvidia-ngx-dlss.so.*")
    endif()
    # NGX looks for the DLSS library next to the game: into the build folder of the editor / player (Build Settings copies it into
    # built games)
    if(_cq_dlss_runtime)
        file(COPY ${_cq_dlss_runtime} DESTINATION ${CMAKE_BINARY_DIR}/bin)
        # Linux: built games take the lib/ folder (NGX looks next to the game and in lib/)
        if(NOT WIN32)
            file(COPY ${_cq_dlss_runtime} DESTINATION ${CMAKE_BINARY_DIR}/lib)
        endif()
    endif()
    message(STATUS "Conqueror: NVIDIA DLSS plugin enabled (${CQ_DLSS_SDK_DIR})")
elseif(CQ_DLSS_SDK_DIR)
    message(WARNING "CQ_DLSS_SDK_DIR is set but no usable DLSS SDK was found there (or this platform has no DLSS): building without DLSS")
endif()

# ── WebGPU back end ── (the GL -> WebGPU translation layer, the same front end as the Metal / Vulkan layers; Player Settings > Graphics API,
# --webgpu or CQ_RENDERER=webgpu). Shaders SPIR-V -> WGSL with Google Tint: the Dawn source tree is needed
# (Tools/WebGPU/fetch-dawn.sh <folder>, CQ_DAWN_DIR). On the desktop a WebGPU implementation (Dawn / wgpu-native) is opened at run time;
# on the web the browser's WebGPU (emdawnwebgpu). Without Dawn the back end is not compiled, the request falls back to OpenGL.
set(CQ_DAWN_DIR "$ENV{CQ_DAWN_DIR}" CACHE PATH "Dawn source tree for the WebGPU backend's shader translator (Tools/WebGPU/fetch-dawn.sh)")
if(CQ_DAWN_DIR AND EXISTS "${CQ_DAWN_DIR}/src/tint" AND NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    foreach(_opt DAWN_BUILD_SAMPLES DAWN_BUILD_TESTS DAWN_USE_GLFW DAWN_ENABLE_VULKAN DAWN_ENABLE_DESKTOP_GL DAWN_ENABLE_OPENGLES
                 DAWN_ENABLE_NULL DAWN_ENABLE_D3D11 DAWN_ENABLE_D3D12 DAWN_ENABLE_METAL DAWN_ENABLE_SPIRV_VALIDATION DAWN_USE_X11
                 DAWN_USE_WAYLAND TINT_BUILD_GLSL_WRITER TINT_BUILD_GLSL_VALIDATOR TINT_BUILD_HLSL_WRITER TINT_BUILD_MSL_WRITER
                 TINT_BUILD_SPV_WRITER TINT_BUILD_TESTS TINT_BUILD_CMD_TOOLS TINT_BUILD_BENCHMARKS TINT_BUILD_FUZZERS DAWN_FETCH_DEPENDENCIES)
        set(${_opt} OFF CACHE BOOL "" FORCE)
    endforeach()
    foreach(_opt TINT_BUILD_SPV_READER TINT_BUILD_WGSL_WRITER TINT_BUILD_WGSL_READER)
        set(${_opt} ON CACHE BOOL "" FORCE)
    endforeach()
    # Tint's SPIR-V reader needs SPIRV-Tools; Dawn's third-party list returns without adding it on Emscripten: we add it first
    if(NOT TARGET SPIRV-Headers)
        set(SPIRV_HEADERS_SKIP_EXAMPLES ON CACHE BOOL "" FORCE)
        set(SPIRV_HEADERS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
        add_subdirectory(${CQ_DAWN_DIR}/third_party/spirv-headers/src ${CMAKE_BINARY_DIR}/dawn-spirv-headers EXCLUDE_FROM_ALL)
    endif()
    if(NOT TARGET SPIRV-Tools)
        set(SPIRV-Headers_SOURCE_DIR ${CQ_DAWN_DIR}/third_party/spirv-headers/src)
        foreach(_opt SPIRV_SKIP_TESTS SPIRV_SKIP_EXECUTABLES SKIP_SPIRV_TOOLS_INSTALL)
            set(${_opt} ON CACHE BOOL "" FORCE)
        endforeach()
        set(SPIRV_WERROR OFF CACHE BOOL "" FORCE)
        add_subdirectory(${CQ_DAWN_DIR}/third_party/spirv-tools/src ${CMAKE_BINARY_DIR}/dawn-spirv-tools EXCLUDE_FROM_ALL)
    endif()
    add_subdirectory(${CQ_DAWN_DIR} ${CMAKE_BINARY_DIR}/dawn EXCLUDE_FROM_ALL)
    add_library(CQTintBridge STATIC src/Renderer/GraphicsAPIs/WebGPU/TintBridge.cpp)
    target_include_directories(CQTintBridge PRIVATE ${CQ_DAWN_DIR} ${CQ_DAWN_DIR}/include ${CMAKE_BINARY_DIR}/dawn/gen/include)
    target_link_libraries(CQTintBridge PRIVATE tint_api tint_lang_spirv_reader tint_lang_wgsl_writer tint_lang_core_ir dawn_utils_config)
    # Tint's SPIR-V parser includes SPIRV-Tools' generated tables; that target does not declare this order itself
    if(TARGET tint_lang_spirv_reader_parser AND TARGET core_tables)
        add_dependencies(tint_lang_spirv_reader_parser core_tables)
    endif()
    target_compile_definitions(CQTintBridge PRIVATE TINT_BUILD_SPV_READER=1 TINT_BUILD_WGSL_WRITER=1)
    set_target_properties(CQTintBridge PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 20)
    target_link_libraries(${PROJECT_NAME} PRIVATE CQTintBridge)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_WEBGPU_ENABLED)
    if(EMSCRIPTEN)
        target_compile_options(${PROJECT_NAME} PUBLIC --use-port=emdawnwebgpu)
        target_link_options(${PROJECT_NAME} PUBLIC --use-port=emdawnwebgpu)
    else()
        target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../External/webgpu-headers/include)
    endif()
    message(STATUS "Conqueror: WebGPU backend enabled (Tint from ${CQ_DAWN_DIR})")
else()
    message(STATUS "Conqueror: WebGPU backend disabled (set CQ_DAWN_DIR to a Dawn source tree, see Tools/WebGPU/fetch-dawn.sh)")
endif()

# ── Direct3D 11 back end ── (the Windows default; the GL -> D3D11 translation layer, HLSL with
# SPIRV-Cross)
if(WIN32)
    if(MSVC)
        target_link_libraries(${PROJECT_NAME} PUBLIC d3d11 dxgi d3dcompiler dxguid)
    else()
        target_link_libraries(${PROJECT_NAME} PUBLIC d3d11 dxgi d3dcompiler_47 dxguid)
    endif()
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_D3D11_ENABLED)
    message(STATUS "Conqueror: Direct3D 11 backend enabled")
    # Direct3D 12: d3d12.dll is opened at run time (falls back to D3D11 / OpenGL before Windows 10)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_D3D12_ENABLED)
    message(STATUS "Conqueror: Direct3D 12 backend enabled (runtime-loaded)")
    # 316: DXR 1.1 inline ray queries compile the shaders with ray queries with DXC (SM 6.5, DXIL): dxcompiler.dll + dxil.dll are opened
    # at run time (Tools/DXC/fetch-dxc.sh). Otherwise Direct3D 12 does ray tracing with the compute BVH. If found they are copied into
    # bin/, and Build Settings carries the DLLs next to the player into Windows games
    set(CQ_DXC_DIR "$ENV{CQ_DXC_DIR}" CACHE PATH "Folder with dxcompiler.dll and dxil.dll (Tools/DXC/fetch-dxc.sh); empty = no DXR")
    if(CQ_DXC_DIR AND EXISTS "${CQ_DXC_DIR}/dxcompiler.dll" AND EXISTS "${CQ_DXC_DIR}/dxil.dll")
        file(GLOB _cq_dxc_runtime "${CQ_DXC_DIR}/dxcompiler.dll" "${CQ_DXC_DIR}/dxil.dll" "${CQ_DXC_DIR}/DXC-*.txt")
        file(COPY ${_cq_dxc_runtime} DESTINATION ${CMAKE_BINARY_DIR}/bin)
        message(STATUS "Conqueror: DirectX Shader Compiler runtime copied (Direct3D 12 hardware ray queries)")
    elseif(CQ_DXC_DIR)
        message(WARNING "CQ_DXC_DIR is set but dxcompiler.dll / dxil.dll were not found there: Direct3D 12 ray tracing uses the compute BVH")
    endif()
endif()

# ── Metal back end ── (the macOS default; the GL -> Metal translation layer, MSL with SPIRV-Cross;
# Objective-C++ / ARC)
if(APPLE)
    enable_language(OBJCXX)
    file(GLOB CQ_METAL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Renderer/GraphicsAPIs/Metal/*.mm")
    target_sources(${PROJECT_NAME} PRIVATE ${CQ_METAL_SOURCES})
    # The precompiled header is compiled for C++ without ARC; Objective-C++ files with ARC on cannot
    # use it
    set_source_files_properties(${CQ_METAL_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
    if(IOS)
        # iOS / iPadOS: the UIKit window + input (GLFW functions), gamepads; audio (miniaudio) with AVAudioSession
        file(GLOB CQ_IOS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Platform/iOS/*.mm")
        target_sources(${PROJECT_NAME} PRIVATE ${CQ_IOS_SOURCES})
        set_source_files_properties(${CQ_IOS_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
        # miniaudio includes AVFoundation (an Objective-C header) on iOS: the audio engine is compiled as
        # Objective-C++
        set_source_files_properties(src/Core/Audio/AudioEngine.cpp PROPERTIES COMPILE_FLAGS "-x objective-c++" SKIP_PRECOMPILE_HEADERS ON)
        target_link_libraries(${PROJECT_NAME} PUBLIC "-framework Metal" "-framework QuartzCore" "-framework UIKit" "-framework Foundation"
                              "-framework GameController" "-framework AVFoundation" "-framework AudioToolbox" "-framework CoreAudio"
                              "-framework CoreFoundation" "-framework CoreVideo" "-framework CoreGraphics" "-framework Accelerate"
                              # ARKit (XR Plug-in Management > ARKit): a weak link, the game opens on a device without ARKit, AR says
                              # "Unavailable"
                              "-weak_framework ARKit")
    else()
        target_link_libraries(${PROJECT_NAME} PUBLIC "-framework Metal" "-framework QuartzCore" "-framework Cocoa")
        # Godot StatusIndicator: the menu bar icon (NSStatusItem); iOS has no menu bar, not compiled there
        target_sources(${PROJECT_NAME} PRIVATE src/Scene/StatusIndicatorMac.mm)
        set_source_files_properties(src/Scene/StatusIndicatorMac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
    endif()
    # MetalFX (Upscaling > MetalFX): macOS 13 / iOS 16 and later; a weak link, the game opens on an old system, MetalFX stays grey
    # The iOS Simulator SDK has no MetalFX (MetalFXUpscaler.mm compiles a placeholder there)
    if(NOT CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
        target_link_libraries(${PROJECT_NAME} PUBLIC "-weak_framework MetalFX")
    endif()
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_METAL_ENABLED)
    message(STATUS "Conqueror: Metal backend enabled")
endif()

# If GLFW was built with Wayland only (AGL / Yocto: GLFW_BUILD_X11=OFF) or X11 only, so ImGui's GLFW back end does
# not call the functions of the missing platform (glfwGetX11Display ...)
if(DEFINED GLFW_BUILD_X11 AND NOT GLFW_BUILD_X11)
    target_compile_definitions(${PROJECT_NAME} PRIVATE IMGUI_IMPL_GLFW_DISABLE_X11)
endif()
if(DEFINED GLFW_BUILD_WAYLAND AND NOT GLFW_BUILD_WAYLAND)
    target_compile_definitions(${PROJECT_NAME} PRIVATE IMGUI_IMPL_GLFW_DISABLE_WAYLAND)
endif()

# The default OpenGL profile (if --gl / CQ_GL_PROFILE is not given): for embedded / automotive Linux images, e.g.
# "es3.2"
set(CQ_DEFAULT_GL_PROFILE "" CACHE STRING "Default GL profile when none is requested (4.6, 4.1, 3.3, es3.2, es3.0 ...)")
if(CQ_DEFAULT_GL_PROFILE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_DEFAULT_GL_PROFILE="${CQ_DEFAULT_GL_PROFILE}")
endif()

# Python (embedded CPython): if the development files are found (the host's Python cannot be used on Android /
# HarmonyOS)
if(NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT EMSCRIPTEN AND NOT IOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    find_package(Python3 COMPONENTS Development.Embed QUIET)
endif()
if(Python3_Development.Embed_FOUND AND NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT IOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    get_target_property(_cq_engine_type ${PROJECT_NAME} TYPE)
    if(_cq_engine_type STREQUAL "SHARED_LIBRARY" AND NOT WIN32)
        # Python as a separate module (libCQPython.so): the engine opens it when needed. A built game opens on
        # a machine without Python too; only the Python scripts are disabled.
        get_target_property(_cq_engine_sources ${PROJECT_NAME} SOURCES)
        list(FILTER _cq_engine_sources EXCLUDE REGEX ".*/Scripting/Python/PythonRuntime\\.cpp$")
        set_target_properties(${PROJECT_NAME} PROPERTIES SOURCES "${_cq_engine_sources}")
        target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_PYTHON_MODULE)
        add_library(CQPython SHARED src/Scripting/Python/PythonRuntime.cpp)
        target_link_libraries(CQPython PRIVATE ${PROJECT_NAME} Python3::Python)
        # On the BSDs Python's link flags (-lintl ...) point at the packages in /usr/local/lib; the linker does not search there by itself
        if(CMAKE_SYSTEM_NAME MATCHES "BSD|DragonFly")
            target_link_directories(CQPython PRIVATE /usr/local/lib)
        endif()
        target_compile_definitions(CQPython PRIVATE CQ_PYTHON_ENABLED CQ_PYTHON_MODULE)
        set_target_properties(CQPython PROPERTIES POSITION_INDEPENDENT_CODE ON)
        message(STATUS "ConquerorsEngine: Python scripting enabled as module (${Python3_VERSION})")
    elseif(APPLE)
        # Linked weakly: the programs were tied to the Python of the machine that built them (/opt/homebrew/opt/python@3.15/...), so
        # on a Mac without that Homebrew package neither the Hub nor the editor nor a game started (up to 0.59.16). Without the library
        # only the Python scripts are disabled; the release packages carry it in lib/
        target_include_directories(${PROJECT_NAME} PRIVATE ${Python3_INCLUDE_DIRS})
        target_link_libraries(${PROJECT_NAME} PRIVATE "-Wl,-weak_library,${Python3_LIBRARIES}")
        target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_PYTHON_ENABLED)
        message(STATUS "ConquerorsEngine: Python scripting enabled (${Python3_VERSION}, ${Python3_LIBRARIES}, weak)")
    else()
        target_link_libraries(${PROJECT_NAME} PRIVATE Python3::Python)
        target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_PYTHON_ENABLED)
        message(STATUS "ConquerorsEngine: Python scripting enabled (${Python3_VERSION})")
    endif()
endif()

# Java (JNI): headers only; libjvm is loaded at run time (JAVA_HOME). No JVM on HarmonyOS
if(NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT EMSCRIPTEN AND NOT IOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    find_package(JNI QUIET COMPONENTS JVM)
endif()
if(JNI_INCLUDE_DIRS AND NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT IOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    target_include_directories(${PROJECT_NAME} PRIVATE ${JNI_INCLUDE_DIRS})
    target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_JAVA_ENABLED)
    message(STATUS "ConquerorsEngine: Java scripting enabled")
endif()

if(TARGET libzstd_static)
    target_link_libraries(${PROJECT_NAME} PUBLIC libzstd_static)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../External/zstd/lib
    )
else()
    target_link_libraries(${PROJECT_NAME} PUBLIC zstd)
endif()

# ENet (Networking)
if(TARGET enet)
    target_link_libraries(${PROJECT_NAME} PUBLIC enet)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_NETWORKING_ENABLED)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../External/enet/include
    )
endif()

# mbedTLS (Encryption)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../External/mbedtls/include")
    target_link_libraries(${PROJECT_NAME} PUBLIC mbedtls mbedcrypto mbedx509)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_ENCRYPTION_ENABLED)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/../External/mbedtls/include"
    )
endif()

# miniupnpc (NAT Traversal)
if(TARGET libminiupnpc-static)
    target_link_libraries(${PROJECT_NAME} PUBLIC libminiupnpc-static)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_NAT_ENABLED)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../External/miniupnpc/include
    )
endif()

# Physics libraries (optional)
if(TARGET box2d)
    target_link_libraries(${PROJECT_NAME} PUBLIC box2d)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_PHYSICS2D_ENABLED)
endif()

if(TARGET Jolt)
    target_link_libraries(${PROJECT_NAME} PUBLIC Jolt)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_PHYSICS3D_ENABLED)
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../External/JoltPhysics
    )
endif()

# The platform-specific GL functions and types come from glad: so glfw3.h does not look for the system's GL/gl.h
# header (PUBLIC: the player, the editor and the launcher too). On systems with only GLES / Wayland installed like
# AGL / Yocto and the BSDs that header does not exist (CI linux-embedded)
target_compile_definitions(${PROJECT_NAME} PUBLIC GLFW_INCLUDE_NONE)

if(WIN32)
    target_compile_definitions(${PROJECT_NAME} PUBLIC CQ_PLATFORM_WINDOWS)
    # The ImGui back ends (ImGuiBuild.cpp) are compiled inside the engine; so their declarations are not taken
    # for imgui.dll imports
    target_compile_definitions(${PROJECT_NAME} PUBLIC IMGUI_IMPL_API=)
    target_link_libraries(${PROJECT_NAME} PUBLIC ws2_32 winmm gdiplus)
elseif(ANDROID)
    # NativeActivity + EGL + OpenGL ES 3; the android_native_app_glue.h header for GLFWAndroid.cpp
    target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC ${ANDROID_NDK}/sources/android/native_app_glue)
    # so glfw3.h does not look for the desktop GL/gl.h header (the GL functions through glad)
    target_compile_definitions(${PROJECT_NAME} PUBLIC GLFW_INCLUDE_NONE)
    target_link_libraries(${PROJECT_NAME} PUBLIC android log EGL GLESv3 dl)
elseif(CMAKE_SYSTEM_NAME STREQUAL "QNX")
    # QNX: Screen (window / input) + EGL + OpenGL ES; sockets in libsocket, dlopen in libc (no libdl)
    target_compile_definitions(${PROJECT_NAME} PUBLIC GLFW_INCLUDE_NONE _QNX_SOURCE)
    target_link_libraries(${PROJECT_NAME} PUBLIC screen EGL GLESv2 socket m)
elseif(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    # HarmonyOS (OpenHarmony NDK, API 12+): the XComponent surface (ace_ndk) + OHNativeWindow + EGL + OpenGL ES 3.x, a NAPI
    # module (ace_napi), the hilog log, files inside the HAP (rawfile), the screen density (native_display_manager). The
    # API 13+ functions (clipboard) are opened with dlopen at run time: the app installs on HarmonyOS 5.0 (API 12) devices
    # too
    target_compile_definitions(${PROJECT_NAME} PUBLIC GLFW_INCLUDE_NONE)
    target_link_libraries(${PROJECT_NAME} PUBLIC ace_napi.z ace_ndk.z native_window EGL GLESv3 hilog_ndk.z rawfile.z
                          native_display_manager dl m)
elseif(EMSCRIPTEN)
    # Web: GLFW (contrib.glfw3: the browser canvas, HiDPI, gamepads), WebGL 2 (OpenGL ES 3.0; the glad
    # functions with glfwGetProcAddress), growable memory, a file system (the game files are written into
    # memory at startup)
    target_compile_options(${PROJECT_NAME} PUBLIC --use-port=contrib.glfw3)
    target_link_options(${PROJECT_NAME} PUBLIC
        --use-port=contrib.glfw3
        -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1 -sGL_ENABLE_GET_PROC_ADDRESS=1
        -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=4294967296 -sSTACK_SIZE=8388608
        -sFORCE_FILESYSTEM=1 -lidbfs.js)
elseif(IOS)
    # iOS / iPadOS: the frameworks in the Metal section; no X11 / D-Bus
    find_package(Threads REQUIRED)
    target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)
else()
    if(CMAKE_SYSTEM_NAME MATCHES "BSD|DragonFly")
        # BSD: the GL functions from glad; so glfw3.h does not look for the GL/gl.h header that may
        # not be on the system
        target_compile_definitions(${PROJECT_NAME} PUBLIC GLFW_INCLUDE_NONE)
    endif()
    # The ImGui GLFW back end uses the X11 headers (X11/Xatom.h); on the BSDs the packages are under
    # /usr/local/include and the compiler does not search there by itself (the CI FreeBSD job failed because of this)
    if(NOT (DEFINED GLFW_BUILD_X11 AND NOT GLFW_BUILD_X11))
        find_package(X11 QUIET)
        if(X11_FOUND AND X11_INCLUDE_DIR)
            target_include_directories(${PROJECT_NAME} PRIVATE ${X11_INCLUDE_DIR})
        elseif(CMAKE_SYSTEM_NAME MATCHES "BSD|DragonFly")
            target_include_directories(${PROJECT_NAME} PRIVATE /usr/local/include)
        endif()
    endif()
    # Status Indicator (Godot): the system tray icon with D-Bus StatusNotifierItem. libdbus is loaded with dlopen at run time (the
    # feature turns off if missing); only its headers are needed at build time
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(CQ_DBUS QUIET dbus-1)
    endif()
    if(CQ_DBUS_FOUND)
        target_include_directories(${PROJECT_NAME} PRIVATE ${CQ_DBUS_INCLUDE_DIRS})
        target_compile_definitions(${PROJECT_NAME} PRIVATE CQ_HAS_DBUS_HEADERS=1)
    endif()
    # dlopen: in libdl on Linux, in libc on the BSDs (CMAKE_DL_LIBS empty); pthread for std::thread
    find_package(Threads REQUIRED)
    target_link_libraries(${PROJECT_NAME} PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)
    # 32-bit x86: the 8 / 16-byte std::atomic operations are in libatomic (__atomic_load ...)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86)$")
        target_link_libraries(${PROJECT_NAME} PUBLIC atomic)
    endif()
endif()

# Precompiled headers (optional)
target_precompile_headers(${PROJECT_NAME} PRIVATE
    <memory>
    <string>
    <vector>
    <unordered_map>
    <functional>
    <algorithm>
)

# Copy AI .env file to binary output directory
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/Core/AI/.env")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/src/Core/AI/.env" DESTINATION "${CMAKE_BINARY_DIR}/bin")
endif()

cq_apply_sanitizers(${PROJECT_NAME})
