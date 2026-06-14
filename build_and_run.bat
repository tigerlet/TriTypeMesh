@echo off
echo ============================================
echo  TriTypeMesh GUI - One-Click Build + Run
echo ============================================

set "QT_BIN=C:\msys64\mingw64\bin"
set "PATH=%QT_BIN%;%PATH%"

echo [1/3] CMake configuration ...
cmake -B build -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release 2>nul

echo [2/3] Compiling ...
cmake --build build -j8
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    pause
    exit /b 1
)

echo [3/3] Launching application ...
start "" build\TriTypeMesh_gui.exe
echo [Done] Application started.
