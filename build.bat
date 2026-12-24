@echo off
setlocal EnableExtensions
cd /d "%~dp0"

if not exist build mkdir build
if not exist "build\libViceHook.a" (
    echo Generating build\libViceHook.a from ViceHook.def ...
    dlltool -d include\vicehook\ViceHook.def -l build\libViceHook.a -D ViceHook.dll
    if errorlevel 1 exit /b 1
)

echo Building build\JourneyMod.asi ...
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-class-memaccess -shared ^
    -Iinclude -Isrc ^
    src\main.cpp src\data_loader.cpp src\story_sync.cpp src\tracker.cpp src\mission_ctrl.cpp ^
    src\discovery.cpp src\journey_guide.cpp src\esp.cpp src\live_code.cpp src\ui_hud.cpp ^
    src\ui_menu_actions.cpp src\ui_menu.cpp ^
    -static -Lbuild -lViceHook -luser32 -lkernel32 ^
    -o build\JourneyMod.asi
if errorlevel 1 (
    echo Build FAILED.
    exit /b 1
)

set "MODS_DIR=%LOCALAPPDATA%\VODKA\mods"
if exist "%MODS_DIR%" (
    echo Deploying to %MODS_DIR% ...
    copy /Y build\JourneyMod.asi "%MODS_DIR%\JourneyMod.asi" >nul
    if not exist "%MODS_DIR%\JourneyMod" mkdir "%MODS_DIR%\JourneyMod"
    copy /Y data\JourneyMod_data.tsv "%MODS_DIR%\JourneyMod\JourneyMod_data.tsv" >nul
    echo Deployed! Press Insert in GTA 6 to hot-reload.
) else (
    echo Built build\JourneyMod.asi ^(VODKA mods folder not found^).
)
exit /b 0
