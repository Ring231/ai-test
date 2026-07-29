@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo ============================================
echo   IACR ePrint 论文自动下载
echo   %date% %time%
echo ============================================
echo.
C:\Users\83752\.workbuddy\binaries\python\versions\3.14.3\python.exe iacr_downloader.py
echo.
echo 按任意键关闭...
pause >nul
