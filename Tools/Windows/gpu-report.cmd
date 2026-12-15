@echo off
rem Conqueror's Engine: a report of this computer's graphics (for bug reports: NVIDIA, AMD, Intel GPUs).
rem   Tools\Windows\gpu-report.cmd "<a Conqueror project folder>"
rem It opens the editor twice: first every shader of the engine is compiled on this GPU and driver, then the anti-aliasing / upscaler self-test runs.
rem The results are in the folder %USERPROFILE%\conqueror-report: send the .zip (or the whole folder) to the developers.
setlocal
if "%~1"=="" (
  echo usage: gpu-report.cmd "a Conqueror project folder (a folder with a .cqproj file)"
  exit /b 1
)
set "OUT=%USERPROFILE%\conqueror-report"
if not exist "%OUT%" mkdir "%OUT%"
cd /d "%~dp0..\..\bin" || exit /b 1
(
  echo timeout 900
  echo wait 90
  echo gpu compile_all_shaders
  echo gpu expect_shaders_ok
  echo quit
) > "%OUT%\shaders.txt"
echo 1/2: compiling every shader on this GPU ...
set "CQ_AUTOMATION=%OUT%\shaders.txt"
conquerorsengine.exe "%~1"
set "CQ_AUTOMATION="
copy /y Conqueror.log "%OUT%\shaders-editor.log" >nul
echo 2/2: the anti-aliasing / upscaler self-test (a few minutes) ...
conquerorsengine.exe "%~1" --upscaler-self-test="%OUT%\self-test.txt"
copy /y Conqueror.log "%OUT%\self-test-editor.log" >nul
ver > "%OUT%\system.txt"
dxdiag /t "%OUT%\dxdiag.txt"
tar -a -c -f "%USERPROFILE%\conqueror-report.zip" -C "%USERPROFILE%" conqueror-report
echo Done. Send %USERPROFILE%\conqueror-report.zip
endlocal
