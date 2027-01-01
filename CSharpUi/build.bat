# 适用 Win10 / Win11，需要 .NET Framework 4.x（系统自带）
# 用法：在本目录执行 build.bat（输出到仓库根目录 ..\MCHOSE-AutoSwitch-UI.exe）
@echo off
setlocal
set FW=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319
set CSC=%FW%\csc.exe
if not exist "%CSC%" (
  echo [!] 找不到 csc.exe，请确认系统自带 .NET Framework 4.x
  exit /b 1
)
taskkill /f /im MCHOSE-AutoSwitch-UI.exe >nul 2>nul
"%CSC%" /nologo /target:winexe /platform:anycpu /optimize+ /codepage:65001 ^
  /win32icon:"..\CSharp\app.ico" /win32manifest:"..\CSharp\app.manifest" ^
  /out:"..\MCHOSE-AutoSwitch-UI.exe" ^
  /resource:"MainWindow.xaml,MainWindow.xaml" ^
  /r:"%FW%\System.dll" /r:"%FW%\System.Core.dll" /r:"%FW%\System.Drawing.dll" /r:"%FW%\System.Web.Extensions.dll" ^
  /r:"%FW%\WPF\PresentationCore.dll" /r:"%FW%\WPF\PresentationFramework.dll" /r:"%FW%\WPF\WindowsBase.dll" /r:"%FW%\System.Xaml.dll" ^
  Program.cs EngineClient.cs MainWindow.cs
if errorlevel 1 (
  echo [!] 编译失败
  exit /b 1
)
echo [OK] ..\MCHOSE-AutoSwitch-UI.exe
