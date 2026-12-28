#!/usr/bin/env bash
# OpenGL and Vulkan on a Windows computer without a graphics card (GitHub's runners): Mesa's software drivers beside the programs of a build folder and the
# Vulkan loader. usage: . fetch_mesa_windows.sh <bin folder>   (sourced: it sets the environment of the tests)
# Take it last: afterwards the computer does have a driver for both (windows_without_driver needs one without)
_bin=$(cd "${1:?usage: . fetch_mesa_windows.sh <bin folder>}" && pwd); _version=26.3.3; _work=$(mktemp -d); _drv=$(mktemp -d)
curl -sSfL --retry 5 --retry-all-errors -o "$_work/mesa.7z" "https://github.com/pal1000/mesa-dist-win/releases/download/$_version/mesa3d-$_version-release-msvc.7z" &&
echo "13e1eac06eae95235d9fc539479e76249aae620073db2a9f3724c25a4d92f48c  $_work/mesa.7z" | sha256sum -c - &&
curl -sSfL --retry 5 --retry-all-errors -o "$_work/loader.zip" https://sdk.lunarg.com/sdk/download/latest/windows/vulkan-runtime-components.zip &&
(cd "$_work" && 7z x -y -omesa mesa.7z > /dev/null && 7z x -y -oloader loader.zip > /dev/null) &&
cp "$_work"/mesa/x64/{opengl32.dll,libgallium_wgl.dll} "$_bin/" && cp "$_work"/mesa/x64/*lvp* "$_drv/" || exit 1
_loader=$(find "$_work/loader" -ipath '*x64/vulkan-1.dll' | head -1); cp "$_loader" "$_bin/" || echo "no Vulkan loader in the package"
_icd=$(find "$_drv" -name '*.json' | head -1); echo "OpenGL: Mesa $_version beside the programs, Vulkan: $_icd"
# (the loader does not read VK_DRIVER_FILES in a program with administrator rights, which everything on GitHub's runners has: the registry)
MSYS_NO_PATHCONV=1 reg add 'HKLM\SOFTWARE\Khronos\Vulkan\Drivers' /v "$(cygpath -w "$_icd")" /t REG_DWORD /d 0 /f
export GALLIUM_DRIVER=llvmpipe LIBGL_ALWAYS_SOFTWARE=1
rm -rf -- "$_work"
