project(ConquerorsEngine)

# HarmonyOS: the editor is the shared library the HAP loads: lib/<OHOS_ARCH>/libConquerorsEditor.so (the NAPI module
# "ConquerorsEditor", XComponent libraryname). The resources are not copied next to the .so: Tools/HarmonyOS/package_hap.py puts
# them into the HAP's rawfile folder, the app extracts them on first launch
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_library(${PROJECT_NAME} SHARED Main.cpp OhosMain.cpp)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../Editor/src)
    target_link_libraries(${PROJECT_NAME} PRIVATE Engine ConquerorsEditor)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ConquerorsEditor
                          LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/${OHOS_ARCH})
    foreach(_cfg RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${PROJECT_NAME} PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib/${OHOS_ARCH})
    endforeach()
    cq_apply_sanitizers(${PROJECT_NAME})
    return()
endif()

# Create executable
add_executable(${PROJECT_NAME}
    Main.cpp
)
cq_executable_name(${PROJECT_NAME} conquerorsengine ConquerorsEngine ConquerorEngine)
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
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../Editor/src
)

# Link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    Engine
    ConquerorsEditor
)

# Prefer Engine from this build tree (Linux often picks up another libEngine.so otherwise).
if(UNIX AND NOT APPLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        BUILD_RPATH "$ORIGIN/../lib"
        INSTALL_RPATH "$ORIGIN/../lib")
elseif(APPLE)
    # libpython of the release packages (lib/)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        BUILD_RPATH "@executable_path/../lib"
        INSTALL_RPATH "@executable_path/../lib")
endif()

# Set runtime library to dynamic (/MD) for all configs
set_target_properties(${PROJECT_NAME} PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
)

# Set as startup project in Visual Studio
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${PROJECT_NAME})

# Sync the resources to the output folder: runs on every build (only changed files are copied), so
# they stay current even when only Resources change (e.g. the C# host resources).
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
    set(CQ_COPY_DIR_CMD copy_directory_if_different)
else()
    set(CQ_COPY_DIR_CMD copy_directory)
endif()
add_custom_target(SyncResources ALL
    # Files deleted from the project templates are deleted from the output too (otherwise they would
    # be copied into new projects)
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR}/Resources/Templates/Projects
    -DDST=$<TARGET_FILE_DIR:${PROJECT_NAME}>/Resources/Templates/Projects
    -P ${CMAKE_SOURCE_DIR}/Tools/Templates/PruneStale.cmake
    COMMAND ${CMAKE_COMMAND} -E ${CQ_COPY_DIR_CMD}
    ${CMAKE_SOURCE_DIR}/Resources
    $<TARGET_FILE_DIR:${PROJECT_NAME}>/Resources
    COMMAND ${CMAKE_COMMAND} -E ${CQ_COPY_DIR_CMD}
    ${CMAKE_SOURCE_DIR}/Engine/src/Shaders
    $<TARGET_FILE_DIR:${PROJECT_NAME}>/Engine/src/Shaders
    # Default input mappings: so that the editor finds them outside the source tree too (install /
    # distribution)
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/Engine/src/Core/Input
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/Engine/src/Core/Input/default.cqinput
    $<TARGET_FILE_DIR:${PROJECT_NAME}>/Engine/src/Core/Input/default.cqinput
    VERBATIM
)
add_dependencies(${PROJECT_NAME} SyncResources)

# Copy shaders to output directory
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/Engine/src
    VERBATIM
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/Engine/src/Shaders
    $<TARGET_FILE_DIR:${PROJECT_NAME}>/Engine/src/Shaders
    VERBATIM
)

cq_apply_sanitizers(${PROJECT_NAME})
