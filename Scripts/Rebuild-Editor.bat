@echo off
rem Rebuilds the Pangea Dawn Editor target, then starts the Editor. Double-click it, then close the Editor.
rem It never closes the Editor itself: unsaved assets would be lost.
setlocal
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "PROJECT=%ROOT%\Pangea_Dawn.uproject"

for /f "tokens=2 delims=:, " %%V in ('findstr /c:"EngineAssociation" "%PROJECT%"') do set "VERSION=%%~V"
rem The first key holds engines registered by hand, the second the ones the Epic launcher installed.
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Epic Games\Unreal Engine\Builds" /v "%VERSION%" 2^>nul ^| findstr REG_SZ') do set "ENGINE=%%B"
if not defined ENGINE for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\%VERSION%" /v InstalledDirectory 2^>nul ^| findstr InstalledDirectory') do set "ENGINE=%%B"
if not exist "%ENGINE%\Engine\Build\BatchFiles\Build.bat" (
    echo Unreal Engine %VERSION% was not found.
    pause
    exit /b 1
)

echo Project: %PROJECT%
echo Engine:  %ENGINE%

"%SystemRoot%\System32\tasklist.exe" /fi "imagename eq UnrealEditor.exe" | "%SystemRoot%\System32\find.exe" /i "UnrealEditor.exe" >nul
if not errorlevel 1 echo Save your assets and close the Unreal Editor. The build starts by itself.

:wait
"%SystemRoot%\System32\tasklist.exe" /fi "imagename eq UnrealEditor.exe" | "%SystemRoot%\System32\find.exe" /i "UnrealEditor.exe" >nul
if not errorlevel 1 (
    "%SystemRoot%\System32\ping.exe" -n 3 127.0.0.1 >nul
    goto wait
)

call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" Pangea_DawnEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 (
    echo.
    echo BUILD FAILED. The cause is in the lines above. The Editor was not started.
    pause
    exit /b 1
)

start "" "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJECT%"
