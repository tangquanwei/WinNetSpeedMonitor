@echo off
REM NetSpeedMonitor 编译脚本
REM 需要安装 Visual Studio 和 CMake

echo ========================================
echo   NetSpeedMonitor Build Script
echo ========================================
echo.

REM 检查 CMake 是否可用
where cmake >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake not found. Please install CMake and add to PATH.
    pause
    exit /b 1
)

REM 创建构建目录
if not exist "build" mkdir build
cd build

echo [1/3] Configuring project...
cmake .. -G "Visual Studio 17 2022" -A x64
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake configuration failed.
    cd ..
    pause
    exit /b 1
)

echo.
echo [2/3] Building Release version...
cmake --build . --config Release
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed.
    cd ..
    pause
    exit /b 1
)

echo.
echo [3/3] Build completed successfully!
echo.
echo Output: build\bin\Release\NetSpeedMonitor.exe
echo.

cd ..

REM 可选：复制到根目录
if exist "build\bin\Release\NetSpeedMonitor.exe" (
    copy /Y "build\bin\Release\NetSpeedMonitor.exe" "NetSpeedMonitor.exe" >nul
    echo Copied to: NetSpeedMonitor.exe
)

echo.
echo ========================================
echo   Build Complete!
echo ========================================
pause
