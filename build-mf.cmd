@echo off
setlocal
cd /d "%~dp0"
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if not exist ".build" mkdir ".build"
cl /nologo /c /MT /O2 /DTWINKLE_SOURCE camera.c /Fo.build\capture-mf.obj
if errorlevel 1 exit /b 1
cl /nologo /LD /MT /EHsc /std:c++17 /O2 mf-source.cpp .build\capture-mf.obj mfplat.lib mf.lib mfuuid.lib mfsensorgroup.lib ole32.lib ksuser.lib /link /def:native-camera.def /out:TwinkleCamMediaSource.dll
if errorlevel 1 exit /b 1
cl /nologo /MT /EHsc /O2 mf-camera.cpp mfplat.lib mf.lib mfuuid.lib mfsensorgroup.lib mfreadwrite.lib ole32.lib
