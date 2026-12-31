@echo off
setlocal

set "QT_ROOT=D:\Qt"
set "QT_CMAKE=%QT_ROOT%\Tools\CMake_64\bin\cmake.exe"
set "QT_MINGW=%QT_ROOT%\Tools\mingw1310_64\bin"
set "PATH=%QT_MINGW%;%QT_CMAKE%;%PATH%"

set "BUILD_DIR=%~dp0build"
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

echo [FileTransferAgent] Toolchain: %QT_MINGW%\g++.exe
echo [FileTransferAgent] CMake:     %QT_CMAKE%
echo [FileTransferAgent] Standard:  ISO C++23 (no Qt libraries)

"%QT_CMAKE%" -S "%~dp0." -B "%BUILD_DIR%" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="%~dp0qt-toolchain.cmake"
if errorlevel 1 exit /b 1

"%QT_CMAKE%" --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 exit /b 1

echo [FileTransferAgent] Output: %~dp0bin\FileTransferAgent.exe
endlocal
