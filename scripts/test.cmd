@echo off
rem usage: scripts\test.cmd [Debug|Release|RelWithDebInfo] [nocuda] [ctest args]
setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "OUT=build\%CONFIG%"
if /i not "%~2"=="nocuda" goto run
set "OUT=%OUT%-nocuda"
shift /2
:run
call "%~dp0env.cmd" || exit /b 1
cd /d "%~dp0.."
ctest --test-dir %OUT% --output-on-failure %2 %3 %4 %5
