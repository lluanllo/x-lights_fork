@echo off
rem compilar.bat [configurar]: Release build of xLights with CMake and Ninja, in XL_BUILD (default C:\xlcmk).
rem "configurar" starts from a clean cache: after a Visual Studio update, or when a compiler path is gone.
setlocal
for %%I in ("%~dp0..\..\..\..") do set "ROOT=%%~fI"
if "%XL_BUILD%"=="" set "XL_BUILD=C:\xlcmk"
if "%XL_JOBS%"=="" set "XL_JOBS=16"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -property installationPath`) do set "VS=%%V"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cd /d "%ROOT%"
set "R=%ROOT:\=/%"
set "WEBP=%R%/dependencies-bundle/wxWidgets/lib/vc_x64_lib/wxwebp.lib"
set "LIBS=%R%/dependencies-bundle/lib"
if /i "%~1"=="configurar" (
  cmake --fresh -G Ninja -S . -B "%XL_BUILD%" -DCMAKE_BUILD_TYPE=Release "-DwxWidgets_ROOT_DIR=%R%/dependencies-bundle/wxWidgets" "-DWEBP_LIB=%WEBP%" "-DWEBPDEMUX_LIB=%WEBP%" "-DCMAKE_EXE_LINKER_FLAGS=/machine:x64 %LIBS%/glslang.lib %LIBS%/SPIRV-Tools-opt.lib %LIBS%/SPIRV-Tools.lib" > "%XL_BUILD%\configure.log" 2>&1
) else (
  cmake -S . -B "%XL_BUILD%" > "%XL_BUILD%\configure.log" 2>&1
)
if errorlevel 1 (echo CONFIGURE FAILED & findstr /i /c:"Error" "%XL_BUILD%\configure.log" & exit /b 1)
cmake --build "%XL_BUILD%" -j %XL_JOBS% > "%XL_BUILD%\build.log" 2>&1
set "CODE=%ERRORLEVEL%"
findstr /r /c:"error C[0-9]" /c:"error LNK" /c:"fatal error" "%XL_BUILD%\build.log"
if "%CODE%"=="0" (echo BUILD OK) else (echo BUILD FAILED, see %XL_BUILD%\build.log)
exit /b %CODE%
