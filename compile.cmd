@echo off
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if "%~1"=="" (
    cl /nologo /O2 /W3 /utf-8 camera.c /Fe:TwinkleCam.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup
    exit /b
)
cl /nologo /O2 /W3 /utf-8 %*
