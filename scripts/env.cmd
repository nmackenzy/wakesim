@echo off
rem finds visual studio and cmake, sets them up for the calling script
set "VSI=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
set "VSDIR="
if not exist "%VSI%\vswhere.exe" goto novs
set "PATH=%PATH%;%VSI%"
for /f "usebackq delims=" %%i in (`vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
set "VSCM=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%PATH%;%ProgramFiles%\CMake\bin;%VSCM%\CMake\bin;%VSCM%\Ninja"
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
where cmake >nul 2>nul || (echo cmake not found & exit /b 1)
where ninja >nul 2>nul || (echo ninja not found & exit /b 1)
exit /b 0
:novs
echo visual studio c++ tools not found
exit /b 1
