@echo off
setlocal
pushd "%~dp0"
where cmake.exe >nul 2>&1
if errorlevel 1 goto missing
cmake -P Build.cmake
if errorlevel 1 goto failed
echo Open the new ZIP in the output folder and extract it before testing.
start "" explorer.exe "%~dp0output"
popd
pause
exit /b 0
:missing
echo CMake missing. Try opening this file from Developer Command Prompt for VS.
:failed
echo Build failed. Do not publish an older ZIP.
popd
pause
exit /b 1
