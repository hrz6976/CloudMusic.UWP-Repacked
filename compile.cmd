@echo off
setlocal
cd /d "%~dp0"
if defined VCToolsInstallDir goto build
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" exit /b 1
for /f "usebackq delims=" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vs=%%i"
if not defined vs exit /b 1
call "%vs%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
:build
if not exist work mkdir work
pushd work
cl /nologo /EHsc /std:c++20 /utf-8 ..\test_qr.cpp /Fe:test_qr.exe || exit /b 1
test_qr.exe || exit /b 1
echo LIBRARY NeteaseMusic.dll>Music.def
echo EXPORTS>>Music.def
echo RHBinder__ShimExeMain>>Music.def
lib /nologo /machine:x64 /def:Music.def /out:Music.lib || exit /b 1
set "LIB=%VCToolsInstallDir%lib\x64\store;%LIB%"
set "FLAGS=/nologo /DWINAPI_FAMILY=WINAPI_FAMILY_APP /D_WIN32_WINNT=0x0A00 /DUNICODE /D_UNICODE /DNOMINMAX /O2 /EHsc /MD /std:c++20 /bigobj /utf-8 /W3 /guard:cf"
cl %FLAGS% /c ..\qr\qrcodegen.cpp || exit /b 1
cl %FLAGS% ..\host.cpp qrcodegen.obj Music.lib WindowsApp.lib /link /APPCONTAINER /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /GUARD:CF /OUT:Player.exe
exit /b %errorlevel%
