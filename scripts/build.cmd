@echo off
rem usage: scripts\build.cmd [Debug|Release|RelWithDebInfo] [nocuda] [cmake args]
rem output: build\<config>[-nocuda]. set CUDA_ROOT to override the cuda 13 folder
setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "OUT=build\%CONFIG%"
if /i "%~2"=="nocuda" goto nocuda
if defined CUDA_ROOT goto cuda
for /d %%d in ("%ProgramFiles%\NVIDIA GPU Computing Toolkit\CUDA\v13.*") do set "CUDA_ROOT=%%d"
if defined CUDA_ROOT goto cuda
echo cuda toolkit 13 not found. install it, or run: scripts\build.cmd %CONFIG% nocuda
exit /b 1
:cuda
set "CUDA_ROOT=%CUDA_ROOT:\=/%"
set CUDA_ARGS=-DCUDAToolkit_ROOT="%CUDA_ROOT%" -DCMAKE_CUDA_COMPILER="%CUDA_ROOT%/bin/nvcc.exe"
goto run
:nocuda
set "OUT=%OUT%-nocuda"
set "CUDA_ARGS=-DWAKESIM_CUDA=OFF"
shift /2
:run
call "%~dp0env.cmd" || exit /b 1
cd /d "%~dp0.."
cmake -S . -B %OUT% -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% %CUDA_ARGS% %2 %3 %4 %5 || exit /b 1
cmake --build %OUT% || exit /b 1
