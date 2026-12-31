@echo off
setlocal
cd /d "%~dp0"
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "base=%CD%\.build\windows-samples\Samples\Win7Samples\multimedia\directshow\baseclasses"
if not exist ".build\base" mkdir ".build\base"
if not exist ".build\base\streams.lib" (
  pushd ".build\base"
  cl /nologo /c /O2 /MT /EHsc /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /I"%base%" "%base%\*.cpp" >compile.log 2>&1
  if errorlevel 1 (findstr /c:"error " compile.log & exit /b 1)
  lib /nologo /out:streams.lib *.obj
  popd
)
cl /nologo /c /MT /O2 /DTWINKLE_SOURCE camera.c /Fo.build\capture.obj
if errorlevel 1 exit /b 1
cl /nologo /LD /MT /EHsc /O2 /DUNICODE /D_UNICODE /I"%base%" native-camera.cpp .build\capture.obj .build\base\streams.lib strmiids.lib ole32.lib oleaut32.lib winmm.lib uuid.lib advapi32.lib /link /def:native-camera.def /out:TwinkleCamSource.dll
