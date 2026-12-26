project(ConquerorEditor)

# Collect all source files
file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
)

# Create library
add_library(${PROJECT_NAME} STATIC ${EDITOR_SOURCES})

# Include directories
target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../Engine/src
)
# The external libraries' headers are system headers: their compiler warnings are not shown
target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/IconFontCppHeaders
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/imnodes
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/glm
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/yaml-cpp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/entt/single_include
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/imguizmo
    ${CMAKE_CURRENT_SOURCE_DIR}/../External/ImGuiColorTextEdit
)

# Link libraries
target_link_libraries(${PROJECT_NAME} PUBLIC
    Engine
    imgui
    imnodes
    imguizmo
    imguicolortextedit
    nfd
)

if(APPLE)
    # libpython of the release packages (lib/)
    set_target_properties(${PROJECT_NAME} PROPERTIES BUILD_RPATH "@executable_path/../lib" INSTALL_RPATH "@executable_path/../lib")
endif()

cq_apply_sanitizers(${PROJECT_NAME})

# Build the Python script module together with the editor
if(TARGET CQPython)
    add_dependencies(${PROJECT_NAME} CQPython)
endif()
