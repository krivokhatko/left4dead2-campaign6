@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
set "FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%FINDER%" goto :missing
for /f "usebackq tokens=*" %%I in (`"%FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto :missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" || exit /b 1
if not exist build mkdir build
cd build || exit /b 1
set "OPTIONS=/nologo /std:c++17 /permissive- /EHsc /MT /O2 /W4 /WX /utf-8 /guard:cf"
cl.exe %OPTIONS% ..\tests\PluginTests.cpp /Fe:tests.exe /link /Brepro /guard:cf || exit /b 1
tests.exe || exit /b 1
rem Both plugins take the product version from the launcher source.
for /f "tokens=2 delims=()" %%V in ('findstr /c:"AssemblyVersion(" ..\src\launcher\Launcher.cs') do set "VERSION=%%~V"
if not defined VERSION (echo No AssemblyVersion in src\launcher\Launcher.cs. & exit /b 1)
set "RESOURCE=rc.exe /nologo /dCAMPAIGN6_VERSION=%VERSION% /dCAMPAIGN6_VERSION_COMMAS=%VERSION:.=,%"
%RESOURCE% /fo client.res ..\src\plugin\version.rc || exit /b 1
%RESOURCE% /dCAMPAIGN6_DEDICATED /fo server.res ..\src\plugin\version.rc || exit /b 1
cl.exe %OPTIONS% /LD ..\src\plugin\plugin.cpp client.res /Fe:campaign6.dll /link /Brepro /guard:cf bcrypt.lib shell32.lib || exit /b 1
cl.exe %OPTIONS% /LD /DCAMPAIGN6_DEDICATED ..\src\plugin\plugin.cpp server.res /Fo:server.obj /Fe:campaign6_server.dll /link /Brepro /guard:cf bcrypt.lib shell32.lib || exit /b 1
exit /b 0
:missing
echo Install Visual Studio Build Tools with the x86 C++ tools and Windows SDK.
exit /b 1
