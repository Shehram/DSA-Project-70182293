@echo off
setlocal
cd /d "%~dp0"
if /i "%~1"=="build" goto build
if not exist build\EVORA_App.exe goto build
powershell.exe -NoProfile -Command "$exe=(Get-Item 'build\EVORA_App.exe').LastWriteTimeUtc; if(Get-ChildItem main.cpp,src\*.h,src\*.cpp,libraries\*.h,libraries\*.hpp | Where-Object {$_.LastWriteTimeUtc -gt $exe}) {exit 1}"
if not errorlevel 1 goto run

:build
where cl >nul 2>nul
if errorlevel 1 (
 for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not exist build mkdir build
cl /nologo /EHsc /std:c++17 /utf-8 /bigobj /W3 /Fo:build\main.obj /Fe:build\EVORA_App.exe main.cpp bcrypt.lib ws2_32.lib
if errorlevel 1 exit /b 1
if /i "%~1"=="build" exit /b 0

:run
if /i "%~1"=="test" (
 build\EVORA_App.exe --test
 exit /b
)
build\EVORA_App.exe
pause
