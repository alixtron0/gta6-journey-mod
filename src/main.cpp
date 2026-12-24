#include <windows.h>
#include <atomic>
#include <cstdio>

#include "types_data.h"
#include "data_loader.h"
#include "story_sync.h"
#include "discovery.h"
#include "journey_guide.h"
#include "tracker.h"
#include "mission_ctrl.h"
#include "ui_hud.h"
#include "ui_menu.h"
#include "live_code.h"

#ifndef XINPUT_GAMEPAD_LEFT_SHOULDER
#define XINPUT_GAMEPAD_LEFT_SHOULDER 0x0100
#define XINPUT_GAMEPAD_DPAD_UP       0x0001
#endif
#ifndef VK_GAMEPAD_A
#define VK_GAMEPAD_A 0xC3
#define VK_GAMEPAD_B 0xC4
#define VK_GAMEPAD_X 0xC5
#define VK_GAMEPAD_Y 0xC6
#endif

namespace jm {

static std::atomic<bool> g_reqToggleMenu{false};
static std::atomic<bool> g_reqTogglePause{false};
static std::atomic<bool> g_reqToggleMaster{false};
static std::atomic<bool> g_reqReload{false};
static std::atomic<bool> g_reqMarkDiscovery{false};
static std::atomic<bool> g_reqNextStep{false};
static std::atomic<bool> g_reqCancelAutoDrive{false};
static std::atomic<bool> g_reqUnstick{false};

static int g_claimMenu = 0;
static int g_claimPause = 0;
static int g_claimUnstick = 0;

void refreshInputClaims() {
    if (g_claimMenu > 0) { inputRelease(g_claimMenu); g_claimMenu = 0; }
    if (g_claimPause > 0) { inputRelease(g_claimPause); g_claimPause = 0; }
    if (g_claimUnstick > 0) { inputRelease(g_claimUnstick); g_claimUnstick = 0; }

    int mk[2] = {}, mcnt = 0;
    switch (g_app.cfg.menuKeyPreset) {
        case MKEY_ALT_J: mk[0] = VK_MENU; mk[1] = 'J'; mcnt = 2; break;
        case MKEY_F11:   mk[0] = VK_F11; mcnt = 1; break;
        case MKEY_F12:   mk[0] = VK_F12; mcnt = 1; break;
        case MKEY_HOME:  mk[0] = VK_HOME; mcnt = 1; break;
        case MKEY_ALT_M: mk[0] = VK_MENU; mk[1] = 'M'; mcnt = 2; break;
        default:         mk[0] = VK_MENU; mk[1] = 'J'; mcnt = 2; break;
    }
    const int kPause[2] = {VK_MENU, 'K'};
    const int kUnstick[2] = {VK_MENU, 'U'};
    g_claimMenu = inputClaim(g_app.self, "JourneyMod", mk, mcnt, "Open Journey Mod Drawer");
    g_claimPause = inputClaim(g_app.self, "JourneyMod", kPause, 2, "Pause / Resume Active Journey");
    g_claimUnstick = inputClaim(g_app.self, "JourneyMod", kUnstick, 2, "Free Player Control / Cancel Auto-Drive");
}

static bool isMenuToggleKey(DWORD key, bool altDown) {
    switch (g_app.cfg.menuKeyPreset) {
        case MKEY_ALT_J: return altDown && key == 'J';
        case MKEY_F11:   return !altDown && key == VK_F11;
        case MKEY_F12:   return !altDown && key == VK_F12;
        case MKEY_HOME:  return !altDown && key == VK_HOME;
        case MKEY_ALT_M: return altDown && key == 'M';
        default:         return altDown && key == 'J';
    }
}

static void onKeyEvent(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    const bool altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;

    if (!isUp && !wasDown && isMenuToggleKey(key, altDown)) {
        g_reqToggleMenu = true;
        return;
    }
    if (g_app.menuOpen) {
        menuHandleKey(key, isUp);
        return;
    }
    if (isUp || wasDown) return;

    if ((g_app.mission.autoDriving || g_guided.autoDriving) &&
        (key == 'W' || key == 'A' || key == 'S' || key == 'D' || key == 'F' || key == VK_SPACE || key == VK_ESCAPE)) {
        g_reqCancelAutoDrive = true;
        return;
    }

    if (altDown && key == 'U') { g_reqUnstick = true; return; }
    if (altDown && key == 'K' && (g_guided.active || g_app.mission.state != MS_IDLE)) { g_reqTogglePause = true; return; }
    if (altDown && key == 'L' && g_guided.active) { g_reqNextStep = true; return; }
    if (altDown && key == 'N' && g_discovery.active) { g_reqMarkDiscovery = true; return; }

    if (key == VK_ESCAPE || key == VK_BACK || key == VK_GAMEPAD_B) {
        liveCodeDismiss();
        g_app.passwordLatchUntilMs = 0;
        g_app.passwordLatchedIdx = -1;
    }
    if (g_app.playerOnFoot && g_app.nearestSafeIdx >= 0 && g_app.nearestSafeDist <= 14.0f) {
        if (key == 'E' || key == 'F' || key == VK_RETURN || key == VK_GAMEPAD_A || key == VK_GAMEPAD_X || key == VK_GAMEPAD_Y) {
            g_app.passwordLatchedIdx = g_app.nearestSafeIdx;
            g_app.passwordLatchUntilMs = GetTickCount64() + 30000ull;
        }
    }
}

static void onPauseRowOpenMenu(int, void*) { g_reqToggleMenu = true; }
static void onPauseRowToggleMaster(int, void*) { g_reqToggleMaster = true; }
static void onPauseRowPauseMission(int, void*) { g_reqTogglePause = true; }
static void onPauseRowUnstick(int, void*) { g_reqUnstick = true; }

static void registerNativeSettingsTab() {
    if (getHookFeature("settingsSectionAdd") != 1) return;
    int sec = settingsSectionAdd("Journey Mod");
    if (sec <= 0) return;
    settingsRowAdd(sec, "Open Journey Drawer (Alt+J)", onPauseRowOpenMenu, nullptr);
    settingsRowAdd(sec, "Toggle Map & Minimap Icons", onPauseRowToggleMaster, nullptr);
    settingsRowAdd(sec, "Pause / Resume Journey (Alt+K)", onPauseRowPauseMission, nullptr);
    settingsRowAdd(sec, "Free Player Control (Alt+U)", onPauseRowUnstick, nullptr);
    logMsg("Registered native Pause > Settings tab 'Journey Mod'");
}

static void onUnload() {
    menuClose();
    guidedStop();
    missionCleanup();
    trackerClearAllBlips();
    saveConfig();
    saveProgress();
    logMsg("JourneyMod unloaded cleanly");
}

static void pollPadCombo() {
    static bool prevCombo = false;
    VhPad pad{};
    if (!getPadState(&pad)) { prevCombo = false; return; }
    const bool combo = (pad.buttons & XINPUT_GAMEPAD_LEFT_SHOULDER) && (pad.buttons & XINPUT_GAMEPAD_DPAD_UP);
    if (combo && !prevCombo) g_reqToggleMenu = true;
    prevCombo = combo;
}

static void scriptMain() {
    logMsg("scriptMain started (game build %u, ViceHook 0x%06X)", getGameVersion(), getHookVersion());
    refreshInputClaims();
    liveCodeInit();
    loadPoiDatabase();
    loadProgress();

    char bootMsg[112];
    std::snprintf(bootMsg, sizeof(bootMsg), "Journey Mod ready (%s)", menuKeyPresetName(g_app.cfg.menuKeyPreset));
    jmToast(bootMsg, 0xFF66B2FFu, 2800);

    bool bootRecovered = false;

    for (;;) {
        Ped me = PLAYER::PLAYER_PED_ID();
        g_app.playerValid = me.valid();
        if (g_app.playerValid) {
            if (!bootRecovered) {
                bootRecovered = true;
                unstickPlayer(true);
            }
            g_app.playerPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
            g_app.playerHeading = ENTITY::GET_ENTITY_HEADING(me);
            g_app.playerOnFoot = PED::IS_PED_ON_FOOT(me) != 0;
        }

        pollPadCombo();
        menuBlockNavKeysThisFrame();

        if (g_reqUnstick.exchange(false)) unstickPlayer(false);
        if (g_reqCancelAutoDrive.exchange(false)) stopAutoDrive();
        if (g_reqToggleMenu.exchange(false)) menuToggle();
        if (g_reqToggleMaster.exchange(false)) {
            g_app.cfg.masterEnabled = !g_app.cfg.masterEnabled;
            g_app.blipsDirty = true;
            saveConfig();
            jmToast(g_app.cfg.masterEnabled ? "Map Icons: ON" : "Map Icons: OFF", 0x5DD5F0FFu);
        }
        if (g_reqTogglePause.exchange(false)) {
            if (g_guided.active) guidedPauseToggle();
            else togglePauseMission();
        }
        if (g_reqMarkDiscovery.exchange(false)) discoveryMarkCurrent();
        if (g_reqNextStep.exchange(false)) guidedNextStep();
        if (g_reqReload.exchange(false)) pluginsReload();

        menuProcessPending();
        storySyncTick(false);
        trackerTick();
        discoveryTick();
        guidedTick();
        missionTick();
        drawHudOverlays();
        menuDraw();

        WAIT(0);
    }
}

}  // namespace jm

extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    jm::registerNativeSettingsTab();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        jm::initPaths(module);
        jm::loadConfig();
        jm::logMsg("--- JourneyMod attach ---");
        unloadHandlerRegister(module, jm::onUnload);
        keyboardHandlerRegister(jm::onKeyEvent);
        scriptRegister(module, jm::scriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(module ? jm::onKeyEvent : nullptr);
        scriptUnregister(module);
    }
    return TRUE;
}
