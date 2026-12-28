project(ConquerorsRuntime)

# Collect all source files
file(GLOB_RECURSE RUNTIME_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
)

if(ANDROID)
    # Android: the player is the shared library NativeActivity loads (libconqueror.so, android:lib_name="conqueror")
    add_library(conqueror SHARED
        ${RUNTIME_SOURCES}
        ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
    target_include_directories(conqueror PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src)
    # The NDK's file and header: their compiler warnings are not ours
    target_include_directories(conqueror SYSTEM PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
    set_source_files_properties(${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c PROPERTIES COMPILE_OPTIONS "-w"
        COMPILE_DEFINITIONS "ANativeActivity_onCreate=GlueOnCreate")   # called by our own (AndroidMain.cpp)
    target_link_libraries(conqueror PRIVATE Engine)
    # Nothing else calls the glue code's entry point: so the linker does not drop it
    target_link_options(conqueror PRIVATE "-u" "ANativeActivity_onCreate")
    # APK layout: lib/<abi>/libconqueror.so (the per-configuration output folders to the same place
    # too)
    set_target_properties(conqueror PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/${ANDROID_ABI})
    foreach(_cfg RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
        set_target_properties(conqueror PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib/${ANDROID_ABI})
    endforeach()
elseif(IOS)
    # iOS / iPadOS: a UIKit app bundle (conqueror.app). The game files, name, bundle ID and signing with Tools/iOS/package_ios.py
    add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${RUNTIME_SOURCES} src/iOSMain.mm)
    set_source_files_properties(src/iOSMain.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src)
    target_link_libraries(${PROJECT_NAME} PRIVATE Engine)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        OUTPUT_NAME conqueror
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/../Tools/iOS/Info.plist.in
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.conqueror.player"
        MACOSX_BUNDLE_BUNDLE_NAME "Conqueror"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${CMAKE_PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "1")
elseif(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    # HarmonyOS: the player is the shared library the HAP loads: lib/<OHOS_ARCH>/libconqueror.so (the NAPI module
    # "conqueror", XComponent libraryname). The game files are in the HAP's rawfile folder (Tools/HarmonyOS/package_hap.py
    # --player)
    add_library(conqueror SHARED ${RUNTIME_SOURCES})
    target_include_directories(conqueror PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src)
    target_link_libraries(conqueror PRIVATE Engine)
    set_target_properties(conqueror PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/${OHOS_ARCH})
    foreach(_cfg RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
        set_target_properties(conqueror PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib/${OHOS_ARCH})
    endforeach()
elseif(RUNTIME_SOURCES)
    add_executable(${PROJECT_NAME} ${RUNTIME_SOURCES})
    if(NOT EMSCRIPTEN)
        cq_executable_name(${PROJECT_NAME} conquerorsruntime ConquerorsRuntime ConquerorRuntime)
    endif()
    if(WIN32)
    # A GUI program: no black console window (0.59.0 opened one). main() stays the entry point; ParentConsole.h attaches the terminal it was started from
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
        target_link_options(${PROJECT_NAME} PRIVATE "/ENTRY:mainCRTStartup")
    endif()
endif()
if(WIN32 AND CQ_APP_ICON_RC)
        target_sources(${PROJECT_NAME} PRIVATE ${CQ_APP_ICON_RC})
    endif()

    # Include directories
    target_include_directories(${PROJECT_NAME} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../vendor/spdlog/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../vendor/glm
    )

    # Link libraries
    target_link_libraries(${PROJECT_NAME} PRIVATE
        Engine
    )
    # Let the Python module (if any) build with the player
    if(TARGET CQPython)
        add_dependencies(${PROJECT_NAME} CQPython)
    endif()

    # The built game must be portable: libEngine is loaded from the lib/ folder next to the game
    # (both, so ../lib in the build tree works too)
    if(EMSCRIPTEN)
        # Web player: conqueror.js + conqueror.wasm (Tools/Web/package_web.py adds the game files and index.html). The
        # module factory createConqueror(): the page canvas, loading the game data and the progress bar are on the page
        set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME conqueror SUFFIX ".js")
        target_link_options(${PROJECT_NAME} PRIVATE
            -sMODULARIZE=1 -sEXPORT_NAME=createConqueror -sENVIRONMENT=web,worker
            -sEXPORTED_RUNTIME_METHODS=FS,ENV,IDBFS,callMain,addRunDependency,removeRunDependency
            -sEXIT_RUNTIME=0)
        if(CQ_WEB_THREADS)
            target_link_options(${PROJECT_NAME} PRIVATE -sPTHREAD_POOL_SIZE=16 -sPTHREAD_POOL_SIZE_STRICT=0)
        endif()
    elseif(UNIX AND NOT APPLE)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            BUILD_RPATH "\$ORIGIN/lib;\$ORIGIN/../lib"
            INSTALL_RPATH "\$ORIGIN/lib")
    elseif(APPLE)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            BUILD_RPATH "@executable_path/lib;@executable_path/../lib"
            INSTALL_RPATH "@executable_path/lib")
    endif()
else()
    message(STATUS "Runtime sources not found, skipping...")
endif()
