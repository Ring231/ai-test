@echo off
chcp 65001 >nul
echo ========================================
echo   五子棋 - C++ 编译脚本
echo ========================================
echo.

:: 尝试 MSVC
where cl >nul 2>&1
if %errorlevel% equ 0 (
    echo [检测到 MSVC 编译器]
    cl /EHsc /std:c++17 /O2 /W3 gomoku.cpp /link user32.lib gdi32.lib /OUT:gomoku.exe
    if %errorlevel% equ 0 (
        echo.
        echo ========================================
        echo   编译成功！可执行文件: gomoku.exe
        echo ========================================
        echo.
        pause
        start gomoku.exe
    ) else (
        echo 编译失败，请检查错误信息。
        pause
    )
    exit /b
)

:: 尝试 MinGW
where g++ >nul 2>&1
if %errorlevel% equ 0 (
    echo [检测到 MinGW 编译器]
    g++ -std=c++17 -O2 -Wall -static gomoku.cpp -lgdi32 -o gomoku.exe -mwindows -municode
    if %errorlevel% equ 0 (
        echo.
        echo ========================================
        echo   编译成功！可执行文件: gomoku.exe
        echo ========================================
        echo.
        pause
        start gomoku.exe
    ) else (
        echo 编译失败，请检查错误信息。
        pause
    )
    exit /b
)

:: 都没找到
echo [错误] 未找到 C++ 编译器（cl.exe 或 g++.exe）。
echo.
echo 请安装以下任一工具：
echo   1. Visual Studio (含 "使用C++的桌面开发" 工作负载)
echo      安装后在 "Developer Command Prompt" 中运行本脚本
echo   2. MinGW-w64: https://winlibs.com
echo.
pause
