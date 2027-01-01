# 适用 Win10 / Win11，需要 .NET Framework 4.x（系统自带）
# 用法：在本目录执行 build.bat
@echo off
setlocal
set CSC=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe
if not exist "%CSC%" (
  echo [!] 找不到 csc.exe，请确认系统自带 .NET Framework 4.x
  exit /b 1
)
"%CSC%" /nologo /target:winexe /platform:anycpu /optimize+ ^
  /win32icon:"app.ico" /win32manifest:"app.manifest" ^
  /out:"..\MCHOSE-AutoSwitch.exe" ^
  /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.Runtime.WindowsRuntime.dll ^
  /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll ^
  Program.cs ui.cs
if errorlevel 1 (
  echo [!] 编译失败
  exit /b 1
)
echo [OK] ..\MCHOSE-AutoSwitch.exe
