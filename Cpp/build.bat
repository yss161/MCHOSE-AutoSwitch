# 需要 MinGW-w64（w64devkit 或 MSYS2 的 mingw64）的 g++ 与 windres 在 PATH 里
# 用法：在本目录执行 build.bat
@echo off
setlocal
where g++ >nul 2>nul
if errorlevel 1 (
  echo [!] PATH 里没有 g++，请先装 MinGW-w64 或 w64devkit
  exit /b 1
)
echo [1/2] 编译资源...
windres res.rc -O coff -o res.o
if errorlevel 1 goto fail

echo [2/2] 编译链接...
g++ mchose.cpp res.o -o ..\MCHOSE-AutoSwitch-Cpp.exe ^
  -std=c++17 -O2 -municode -mwindows -static -s ^
  -lgdiplus -lcomctl32 -lshell32 -lsetupapi -lhid -lole32 -loleaut32 -luuid ^
  -luser32 -lgdi32 -ladvapi32 -lwinmm -lpsapi -lwinhttp
if errorlevel 1 goto fail

del /q res.o 2>nul
echo [OK] ..\MCHOSE-AutoSwitch-Cpp.exe
exit /b 0

:fail
echo [!] 编译失败
exit /b 1
