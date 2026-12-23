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
static std::atomic<bool> g_reqGoTarget{false};
static std::atomic<bool> g_reqToggleMaster{false};
static std::atomic<bool> g_reqReload{false};
static std::atomic<bool> g_reqMarkDiscovery{false};
static std::atomic<bool> g_reqDismissDiscovery{false};
static std::atomic<bool> g_reqNextStep{false};
static std::atomic<bool> g_reqPrevStep{false};
static std::atomic<bool> g_reqCancelAutoDrive{false};
static std::atomic<bool> g_reqUnstick{false};

static void onKeyEvent(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if (g_app.menuOpen) {
        if (key == static_cast<DWORD>(g_app.cfg.menuKey) && !isUp && !wasDown) {
            g_reqToggleMenu = true;
            return;
        }
        menuHandleKey(key, isUp);
        return;
    }
    if (isUp || wasDown) return;

    // Immediately yield manual control if player presses any driving/movement key during Auto-Drive
    if ((g_app.mission.autoDriving || g_guided.autoDriving) &&
        (key == 'W' || key == 'A' || key == 'S' || key == 'D' || key == 'F' || key == VK_SPACE || key == VK_ESCAPE)) {
        g_reqCancelAutoDrive = true;
        return;
    }

    if (key == static_cast<DWORD>(g_app.cfg.menuKey)) g_reqToggleMenu = true;
    else if (key == static_cast<DWORD>(g_app.cfg.pauseKey)) g_reqTogglePause = true;
    else if (key == static_cast<DWORD>(g_app.cfg.goKey)) g_reqGoTarget = true;
    else if (key == VK_F11) g_reqUnstick = true;
    else if (g_discovery.active && key == VK_OEM_6) g_reqMarkDiscovery = true;     // ']'
    else if (g_discovery.active && key == VK_OEM_4) g_reqDismissDiscovery = true;  // '['
    else if (g_guided.active && key == VK_NEXT) g_reqNextStep = true;
    else if (g_guided.active && key == VK_PRIOR) g_reqPrevStep = true;
    else if (g_app.playerOnFoot && g_app.nearestSafeIdx >= 0 && g_app.nearestSafeDist <= 14.0f) {
        if (key == 'E' || key == 'F' || key == VK_RETURN || key == VK_GAMEPAD_A || key == VK_GAMEPAD_X || key == VK_GAMEPAD_Y) {
            g_app.passwordLatchedIdx = g_app.nearestSafeIdx;
            g_app.passwordLatchUntilMs = GetTickCount64() + 30000ull;
        } else if (key == VK_ESCAPE || key == VK_BACK || key == VK_GAMEPAD_B) {
            g_app.passwordLatchUntilMs = 0;
            g_app.passwordLatchedIdx = -1;
        }
    }
}

static void onPauseRowOpenMenu(int, void*) { g_reqToggleMenu = true; }
static void onPauseRowToggleMaster(int, void*) { g_reqToggleMaster = true; }
static void onPauseRowPauseMission(int, void*) { g_reqTogglePause = true; }
static void onPauseRowReload(int, void*) { g_reqReload = true; }

static void registerNativeSettingsTab() {
    if (getHookFeature("settingsSectionAdd") != 1) return;
    int sec = settingsSectionAdd("Journey Mod");
    if (sec <= 0) return;
    settingsRowAdd(sec, "Open Journey Menu (F8)", onPauseRowOpenMenu, nullptr);
    settingsRowAdd(sec, "Toggle Map & Minimap Tracker", onPauseRowToggleMaster, nullptr);
    settingsRowAdd(sec, "Pause / Resume Active Journey (F9)", onPauseRowPauseMission, nullptr);
    settingsRowAdd(sec, "Hot-Reload Plugins", onPauseRowReload, nullptr);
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

static void handleQuickGo() {
    if (g_app.mission.autoDriving || g_guided.autoDriving) {
        stopAutoDrive();
        return;
    }
    if (g_guided.active) {
        guidedAutoDriveStep();
        return;
    }
    if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex >= 0) {
        Ped me = PLAYER::PLAYER_PED_ID();
        Vehicle veh = me.valid() ? PED::GET_VEHICLE_PED_IS_USING(me, FALSE) : Vehicle{};
        if (veh.valid()) autoDriveToPoi(g_app.mission.poiIndex);
        else teleportToPoi(g_app.mission.poiIndex);
    }
}

static void scriptMain() {
    logMsg("scriptMain started (game build %u, ViceHook 0x%06X)", getGameVersion(), getHookVersion());

    const int kMenu[] = {g_app.cfg.menuKey};
    const int kPause[] = {g_app.cfg.pauseKey};
    const int kGo[] = {g_app.cfg.goKey};
    inputClaim(g_app.self, "JourneyMod", kMenu, 1, "Open Journey Mod Menu");
    inputClaim(g_app.self, "JourneyMod", kPause, 1, "Pause / Resume Journey Mission");
    inputClaim(g_app.self, "JourneyMod", kGo, 1, "Auto-Drive / Teleport to Journey Target");

    loadPoiDatabase();
    loadProgress();

    char bootMsg[140];
    std::snprintf(bootMsg, sizeof(bootMsg), "Journey Mod v1.3.1 ready (%zu POIs) | F8 Menu | F11 Unstick", g_app.pois.size());
    showNotification(bootMsg);

    // Ensure player is unfrozen / not left in a stale AI driving task after a reload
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

        if (g_reqUnstick.exchange(false)) unstickPlayer(false);
        if (g_reqCancelAutoDrive.exchange(false)) stopAutoDrive();
        if (g_reqToggleMenu.exchange(false)) menuToggle();
        if (g_reqToggleMaster.exchange(false)) {
            g_app.cfg.masterEnabled = !g_app.cfg.masterEnabled;
            g_app.blipsDirty = true;
            saveConfig();
            showNotification(g_app.cfg.masterEnabled ? "Journey Tracker: ON" : "Journey Tracker: OFF");
        }
        if (g_reqTogglePause.exchange(false)) {
            if (g_guided.active) guidedPauseToggle();
            else togglePauseMission();
        }
        if (g_reqGoTarget.exchange(false)) handleQuickGo();
        if (g_reqMarkDiscovery.exchange(false)) discoveryMarkCurrent();
        if (g_reqDismissDiscovery.exchange(false)) discoveryDismissCurrent();
        if (g_reqNextStep.exchange(false)) guidedNextStep();
        if (g_reqPrevStep.exchange(false)) guidedPrevStep();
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
