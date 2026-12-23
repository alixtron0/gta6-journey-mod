#include "types_data.h"
#include "ui_menu.h"
#include "ui_hud.h"
#include "data_loader.h"
#include "story_sync.h"
#include "discovery.h"
#include "journey_guide.h"
#include "mission_ctrl.h"
#include "tracker.h"

#include <algorithm>
#include <cstdio>

#ifndef VK_GAMEPAD_A
#define VK_GAMEPAD_A 0xC3
#define VK_GAMEPAD_B 0xC4
#define VK_GAMEPAD_X 0xC5
#define VK_GAMEPAD_Y 0xC6
#define VK_GAMEPAD_RIGHT_SHOULDER 0xC7
#define VK_GAMEPAD_LEFT_SHOULDER  0xC8
#define VK_GAMEPAD_DPAD_UP    0xCB
#define VK_GAMEPAD_DPAD_DOWN  0xCC
#define VK_GAMEPAD_DPAD_LEFT  0xCD
#define VK_GAMEPAD_DPAD_RIGHT 0xCE
#endif

namespace jm {

MenuState g_menu;
static int g_forceArmIdx = -1;
static uint64_t g_forceArmUntil = 0;

static int currentRowCount() {
    switch (g_menu.tab) {
        case TAB_MAP:      return 6 + kCatCount;
        case TAB_MISSIONS:
            if (g_menu.missionFilter == MFILT_GUIDED) return 6 + kGuidedJourneyCount;
            if (g_menu.missionFilter == MFILT_LIVE_FLOW) return 6 + static_cast<int>(g_flow.flowMissions.size());
            return 6 + static_cast<int>(g_menu.listIndices.size());
        case TAB_SAFES:    return 1 + static_cast<int>(g_menu.listIndices.size());
        case TAB_NEARBY:   return 1 + static_cast<int>(g_menu.listIndices.size());
        case TAB_SETTINGS: return 13;
        default:           return 1;
    }
}

void menuRebuildList() {
    g_menu.listIndices.clear();
    g_menu.listDirty = false;
    const int n = static_cast<int>(g_app.pois.size());

    if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter != MFILT_GUIDED && g_menu.missionFilter != MFILT_LIVE_FLOW) {
        for (int i = 0; i < n; ++i) {
            if (g_app.pois[i].cat != CAT_SIDE_MISSIONS) continue;
            PoiEval ev = evaluatePoi(i);
            if (g_menu.missionFilter == MFILT_READY_NEAR && ev.status != PS_READY_NEAR) continue;
            if (g_menu.missionFilter == MFILT_NEEDS_PREP && ev.status != PS_NEEDS_PREP) continue;
            if (g_menu.missionFilter == MFILT_LOCKED && ev.status != PS_LOCKED) continue;
            if (g_menu.missionFilter == MFILT_DONE && ev.status != PS_DONE) continue;
            g_menu.listIndices.push_back(i);
        }
    } else if (g_menu.tab == TAB_SAFES) {
        for (int i = 0; i < n; ++i) {
            const Poi& p = g_app.pois[i];
            if (p.cat != CAT_SAFES_VAULTS && p.code.empty()) continue;
            if (g_app.cfg.safesWithCodeOnly && p.code.empty()) continue;
            g_menu.listIndices.push_back(i);
        }
    } else if (g_menu.tab == TAB_NEARBY) {
        for (int i = 0; i < n; ++i) {
            const Poi& p = g_app.pois[i];
            if (g_menu.nearbyFilter >= 0 && p.cat != g_menu.nearbyFilter) continue;
            if (!g_app.cfg.listShowDone) {
                PoiEval ev = evaluatePoi(i);
                const int sf = g_app.cfg.mapStatusFilter;
                if (sf == MSFILT_INCOMPLETE && (ev.status == PS_DONE || ev.status == PS_LOCKED)) continue;
                if (sf == MSFILT_READY_ONLY && ev.status != PS_READY_NEAR) continue;
                if (sf == MSFILT_PREP_ONLY && ev.status != PS_NEEDS_PREP) continue;
            }
            g_menu.listIndices.push_back(i);
        }
    }

    if (g_app.playerValid && !g_menu.listIndices.empty()) {
        std::sort(g_menu.listIndices.begin(), g_menu.listIndices.end(), [](int a, int b) {
            float da = dist2D(g_app.playerPos.x, g_app.playerPos.y, g_app.pois[a].x, g_app.pois[a].y);
            float db = dist2D(g_app.playerPos.x, g_app.playerPos.y, g_app.pois[b].x, g_app.pois[b].y);
            return da < db;
        });
    }
    if (g_menu.tab == TAB_NEARBY && g_menu.listIndices.size() > 60) g_menu.listIndices.resize(60);
    int total = currentRowCount();
    if (g_menu.sel >= total) g_menu.sel = total > 0 ? total - 1 : 0;
    if (g_menu.scroll > g_menu.sel) g_menu.scroll = g_menu.sel;
}

void menuOpen() {
    if (g_app.menuOpen) return;
    g_app.menuOpen = true;
    storySyncTick(true);
    g_menu.listDirty = true;
    menuRebuildList();
    // Only claim pad nav; WASD and mouse stay completely free while drawer is open
    g_app.inputOwner = inputOwnerPush(g_app.self, "JourneyMod Menu", VH_BLOCK_PAD_NAV);
}

void menuClose() {
    if (!g_app.menuOpen) return;
    g_app.menuOpen = false;
    if (g_app.inputOwner != 0) {
        inputOwnerPop(g_app.inputOwner);
        g_app.inputOwner = 0;
    }
    saveConfig();
}

void menuToggle() {
    if (g_app.menuOpen) menuClose();
    else menuOpen();
}

void menuBlockNavKeysThisFrame() {
    if (!g_app.menuOpen) return;
    static const int kNavKeys[] = {
        VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK, VK_TAB, VK_ESCAPE,
        VK_PRIOR, VK_NEXT, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, VK_NUMPAD8
    };
    for (int k : kNavKeys) blockGameKey(k);
}

static bool isSelectableItemRow() {
    if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter != MFILT_LIVE_FLOW && g_menu.sel >= 6) return true;
    if ((g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) && g_menu.sel >= 1) return true;
    return false;
}

bool menuSelectedRowTracked() {
    int idx = -1;
    bool guided = false;
    if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter == MFILT_GUIDED && g_menu.sel >= 6) { guided = true; idx = g_menu.sel - 6; }
    else if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter != MFILT_LIVE_FLOW && g_menu.sel >= 6) {
        int li = g_menu.sel - 6;
        if (li < static_cast<int>(g_menu.listIndices.size())) idx = g_menu.listIndices[li];
    } else if ((g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) && g_menu.sel >= 1) {
        int li = g_menu.sel - 1;
        if (li < static_cast<int>(g_menu.listIndices.size())) idx = g_menu.listIndices[li];
    }
    if (idx < 0) return false;
    if (guided) return g_guided.active && g_guided.defIndex == idx;
    return g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == idx;
}

static void triggerRowAction(int isGuided, int idx) {
    if (g_menu.rowAction == ACT_TRACK && menuSelectedRowTracked()) { g_menu.pending = {5, -1}; return; }
    if (!isGuided && g_menu.rowAction == ACT_FORCE) { g_menu.pending = {14, idx}; return; }
    if (!isGuided && g_menu.rowAction == ACT_MARKDONE) { g_menu.pending = {15, idx}; return; }
    if (isGuided && g_menu.rowAction == ACT_FORCE) { g_menu.pending = {16, idx}; return; }
    if (isGuided && g_menu.rowAction == ACT_MARKDONE) { g_menu.pending = {9, idx}; return; }
    if (isGuided) {
        if (g_menu.rowAction == ACT_TRACK) g_menu.pending = {9, idx};
        else if (g_menu.rowAction == ACT_TELEPORT) g_menu.pending = {11, idx};
        else if (g_menu.rowAction == ACT_AUTODRIVE) g_menu.pending = {12, idx};
        else if (g_menu.rowAction == ACT_PREPARE) g_menu.pending = {10, idx};
        return;
    }
    if (g_menu.rowAction == ACT_TRACK) g_menu.pending = {1, idx};
    else if (g_menu.rowAction == ACT_TELEPORT) g_menu.pending = {2, idx};
    else if (g_menu.rowAction == ACT_AUTODRIVE) g_menu.pending = {3, idx};
    else if (g_menu.rowAction == ACT_PREPARE) g_menu.pending = {8, idx};
}

static void adjustRow(int delta, bool enterPressed) {
    Config& c = g_app.cfg;
    if (g_menu.tab == TAB_MAP) {
        if (g_menu.sel == 0) { c.masterEnabled = !c.masterEnabled; g_app.blipsDirty = true; }
        else if (g_menu.sel == 1) {
            int s = (c.mapIconStyle + delta + 3) % 3;
            c.mapIconStyle = s; g_app.blipsRebuild = true;
        } else if (g_menu.sel == 2) {
            int sf = (c.mapStatusFilter + delta + 4) % 4;
            c.mapStatusFilter = sf; c.showCompleted = (sf == MSFILT_ALL); g_app.blipsDirty = true;
        } else if (g_menu.sel == 3) {
            c.scanRadius += delta * 150.0f;
            if (c.scanRadius < 150.0f) c.scanRadius = 3000.0f;
            if (c.scanRadius > 3000.0f) c.scanRadius = 150.0f;
            g_app.blipsDirty = true;
        } else if (g_menu.sel == 4) {
            c.maxBlips += delta * 10;
            if (c.maxBlips < 20) c.maxBlips = 140;
            if (c.maxBlips > 140) c.maxBlips = 20;
            g_app.blipsDirty = true;
        } else if (g_menu.sel == 5) { c.liveEntityRadar = !c.liveEntityRadar; g_app.blipsDirty = true; }
        else {
            int cat = g_menu.sel - 6;
            if (cat >= 0 && cat < kCatCount) {
                c.catMode[cat] = (c.catMode[cat] + delta + 4) % 4;
                g_app.blipsDirty = true;
            }
        }
        saveConfig();
    } else if (g_menu.tab == TAB_MISSIONS) {
        if (g_menu.sel == 0) {
            g_menu.missionFilter = (g_menu.missionFilter + delta + 7) % 7;
            g_menu.listDirty = true;
            return;
        }
        if (!enterPressed && isSelectableItemRow()) {
            g_menu.rowAction = (g_menu.rowAction + delta + ACT_COUNT) % ACT_COUNT;
            return;
        }
        if (!enterPressed) return;
        if (g_menu.sel == 1) g_menu.pending = {4, -1};
        else if (g_menu.sel == 2) g_menu.pending = {5, -1};
        else if (g_menu.sel == 3) g_menu.pending = {3, g_app.mission.poiIndex};
        else if (g_menu.sel == 4) g_menu.pending = {2, g_app.mission.poiIndex};
        else if (g_menu.sel == 5) g_menu.pending = {6, -1};
        else if (g_menu.missionFilter == MFILT_GUIDED) {
            int gi = g_menu.sel - 6;
            if (gi >= 0 && gi < kGuidedJourneyCount) triggerRowAction(1, gi);
        } else if (g_menu.missionFilter != MFILT_LIVE_FLOW) {
            int li = g_menu.sel - 6;
            if (li >= 0 && li < static_cast<int>(g_menu.listIndices.size())) triggerRowAction(0, g_menu.listIndices[li]);
        }
    } else if (g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) {
        if (g_menu.sel == 0) {
            if (g_menu.tab == TAB_SAFES) { c.safesWithCodeOnly = !c.safesWithCodeOnly; saveConfig(); }
            else {
                g_menu.nearbyFilter += delta;
                if (g_menu.nearbyFilter < -1) g_menu.nearbyFilter = kCatCount - 1;
                if (g_menu.nearbyFilter >= kCatCount) g_menu.nearbyFilter = -1;
            }
            g_menu.listDirty = true;
            return;
        }
        if (!enterPressed) {
            g_menu.rowAction = (g_menu.rowAction + delta + ACT_COUNT) % ACT_COUNT;
            return;
        }
        int li = g_menu.sel - 1;
        if (li >= 0 && li < static_cast<int>(g_menu.listIndices.size())) triggerRowAction(0, g_menu.listIndices[li]);
    } else if (g_menu.tab == TAB_SETTINGS) {
        if (g_menu.sel == 0) {
            c.menuKeyPreset = (c.menuKeyPreset + delta + MKEY_COUNT) % MKEY_COUNT;
            refreshInputClaims();
        } else if (g_menu.sel == 1) c.safePopupMode = (c.safePopupMode + delta + 4) % 4;
        else if (g_menu.sel == 2) c.showHud = !c.showHud;
        else if (g_menu.sel == 3) c.showToasts = !c.showToasts;
        else if (g_menu.sel == 4) c.discoveryMode = (c.discoveryMode + delta + 3) % 3;
        else if (g_menu.sel == 5) c.beaconMode = (c.beaconMode + delta + 3) % 3;
        else if (g_menu.sel == 6) {
            c.autoDriveSpeed += delta * 4.0f;
            if (c.autoDriveSpeed < 12.0f) c.autoDriveSpeed = 48.0f;
            if (c.autoDriveSpeed > 48.0f) c.autoDriveSpeed = 12.0f;
        } else if (g_menu.sel == 7) c.autoCompleteOnArrive = !c.autoCompleteOnArrive;
        else if (g_menu.sel == 12) { c.listShowDone = !c.listShowDone; g_menu.listDirty = true; }
        else if (g_menu.sel == 8 && enterPressed) g_menu.pending = {13, -1};
        else if (g_menu.sel == 9 && enterPressed) {
            g_app.cfg = Config{}; g_app.blipsRebuild = true; refreshInputClaims(); saveConfig();
            jmToast("Recommended defaults restored", 0xFFD95AFFu);
        } else if (g_menu.sel == 10 && enterPressed) {
            resetProgress(); jmToast("Completed progress cleared", 0xF87171FFu);
        } else if (g_menu.sel == 11 && enterPressed) g_menu.pending = {7, -1};
        saveConfig();
    }
}

void menuHandleKey(DWORD key, BOOL isUp) {
    if (!g_app.menuOpen || isUp) return;
    const int total = currentRowCount();
    if (key == VK_ESCAPE || key == VK_BACK || key == VK_GAMEPAD_B) { menuClose(); return; }
    if (key == VK_PRIOR || key == VK_GAMEPAD_LEFT_SHOULDER ||
        (key == VK_TAB && (GetAsyncKeyState(VK_SHIFT) & 0x8000))) {
        g_menu.tab = (g_menu.tab - 1 + kTabCount) % kTabCount;
        g_menu.sel = 0; g_menu.scroll = 0; g_menu.listDirty = true;
        return;
    }
    if (key == VK_TAB || key == VK_NEXT || key == VK_GAMEPAD_RIGHT_SHOULDER) {
        g_menu.tab = (g_menu.tab + 1) % kTabCount;
        g_menu.sel = 0; g_menu.scroll = 0; g_menu.listDirty = true;
        return;
    }
    if (key == VK_UP || key == VK_NUMPAD8 || key == VK_GAMEPAD_DPAD_UP) { g_menu.sel = (g_menu.sel - 1 + total) % total; return; }
    if (key == VK_DOWN || key == VK_NUMPAD2 || key == VK_GAMEPAD_DPAD_DOWN) { g_menu.sel = (g_menu.sel + 1) % total; return; }
    if (key == VK_LEFT || key == VK_NUMPAD4 || key == VK_GAMEPAD_DPAD_LEFT) { adjustRow(-1, false); return; }
    if (key == VK_RIGHT || key == VK_NUMPAD6 || key == VK_GAMEPAD_DPAD_RIGHT) { adjustRow(1, false); return; }
    if (key == VK_RETURN || key == VK_NUMPAD5 || key == VK_GAMEPAD_A) { adjustRow(1, true); return; }
}

void menuProcessPending() {
    if (g_menu.listDirty) menuRebuildList();
    if (g_menu.pending.type == 0) return;
    MenuActionReq req = g_menu.pending;
    g_menu.pending = {};
    switch (req.type) {
        case 1: guidedStop(); activateMission(req.poiIndex); menuClose(); break;
        case 2:
            if (g_guided.active && req.poiIndex < 0) { menuClose(); guidedTeleportStep(); }
            else if (req.poiIndex >= 0) {
                guidedStop();
                if (g_app.mission.poiIndex != req.poiIndex) activateMission(req.poiIndex);
                menuClose(); teleportToPoi(req.poiIndex);
            }
            break;
        case 3:
            if (g_guided.active && req.poiIndex < 0) { menuClose(); guidedAutoDriveStep(); }
            else if (req.poiIndex >= 0) {
                guidedStop();
                if (g_app.mission.poiIndex != req.poiIndex) activateMission(req.poiIndex);
                menuClose(); autoDriveToPoi(req.poiIndex);
            }
            break;
        case 4: if (g_guided.active) guidedPauseToggle(); else togglePauseMission(); break;
        case 5: if (g_guided.active) guidedStop(); else deactivateMission(); break;
        case 6: if (g_guided.active) guidedNextStep(); else { completeMission(); g_menu.listDirty = true; } break;
        case 7: menuClose(); pluginsReload(); break;
        case 8: guidedStop(); preparePoiCondition(req.poiIndex); g_menu.listDirty = true; menuClose(); break;
        case 9: guidedStart(req.poiIndex); menuClose(); break;
        case 10: guidedStart(req.poiIndex); guidedPrepareStep(); menuClose(); break;
        case 11: guidedStart(req.poiIndex); menuClose(); guidedTeleportStep(); break;
        case 12: guidedStart(req.poiIndex); menuClose(); guidedAutoDriveStep(); break;
        case 13: unstickPlayer(false); break;
        case 14:
            if (req.poiIndex >= 0 && req.poiIndex < static_cast<int>(g_app.pois.size())) {
                Poi& p = g_app.pois[req.poiIndex];
                p.completed = false;
                g_app.completedIds.erase(p.id);
                g_app.forcedIds.insert(p.id);
                saveProgress();
                guidedStop();
                activateMission(req.poiIndex);
                g_app.blipsDirty = true;
                const char* title = storyTitleOfPoi(req.poiIndex);
                const uint64_t now = GetTickCount64();
                if (title) {
                    if (g_forceArmIdx == req.poiIndex && now < g_forceArmUntil) {
                        g_forceArmIdx = -1;
                        menuClose();
                        storyForceStartTitle(title);
                    } else {
                        g_forceArmIdx = req.poiIndex;
                        g_forceArmUntil = now + 8000;
                        jmToast("Press Enter again to JUMP the story flow and re-open this mission", 0xFFD95AFFu, 5000);
                    }
                } else {
                    jmToast("Forced: tracking even though done/locked", 0xFFD95AFFu);
                    menuClose();
                }
            }
            break;
        case 16:
            if (req.poiIndex >= 0 && req.poiIndex < kGuidedJourneyCount) {
                const char* title = kGuidedJourneys[req.poiIndex].storyTitle;
                const bool linked = title && title[0] && storyTitleFlow(title).matched > 0;
                const uint64_t now = GetTickCount64();
                const int key = 1000 + req.poiIndex;
                if (linked && g_forceArmIdx == key && now < g_forceArmUntil) {
                    g_forceArmIdx = -1;
                    guidedStart(req.poiIndex);
                    menuClose();
                    storyForceStartTitle(title);
                } else {
                    guidedStart(req.poiIndex);
                    if (linked) {
                        g_forceArmIdx = key;
                        g_forceArmUntil = now + 8000;
                        jmToast("Route started. Press Enter again to JUMP the story flow and re-open it", 0xFFD95AFFu, 5000);
                    } else {
                        menuClose();
                    }
                }
            }
            break;
        case 15:
            if (req.poiIndex >= 0 && req.poiIndex < static_cast<int>(g_app.pois.size())) {
                Poi& p = g_app.pois[req.poiIndex];
                p.completed = !p.completed;
                if (p.completed) g_app.completedIds.insert(p.id); else g_app.completedIds.erase(p.id);
                saveProgress();
                g_app.blipsDirty = true;
                g_menu.listDirty = true;
                jmToast(p.completed ? "Marked as done" : "Marked as NOT done", 0x4ADE80FFu);
            }
            break;
    }
}

}  // namespace jm
