#include "types_data.h"
#include "ui_menu.h"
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

static int currentRowCount() {
    switch (g_menu.tab) {
        case TAB_MAP:      return 6 + kCatCount;
        case TAB_MISSIONS:
            if (g_menu.missionFilter == MFILT_GUIDED) return 6 + kGuidedJourneyCount;
            if (g_menu.missionFilter == MFILT_LIVE_FLOW) return 6 + static_cast<int>(g_flow.flowMissions.size());
            return 6 + static_cast<int>(g_menu.listIndices.size());
        case TAB_SAFES:    return 1 + static_cast<int>(g_menu.listIndices.size());
        case TAB_NEARBY:   return 1 + static_cast<int>(g_menu.listIndices.size());
        case TAB_SETTINGS: return 11;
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
            PoiEval ev = evaluatePoi(i);
            const int sf = g_app.cfg.mapStatusFilter;
            if (sf == MSFILT_INCOMPLETE && (ev.status == PS_DONE || ev.status == PS_LOCKED)) continue;
            if (sf == MSFILT_READY_ONLY && ev.status != PS_READY_NEAR) continue;
            if (sf == MSFILT_PREP_ONLY && ev.status != PS_NEEDS_PREP) continue;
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
    g_app.inputOwner = inputOwnerPush(g_app.self, "JourneyMod Menu", VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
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

static void adjustRow(int delta, bool enterPressed) {
    Config& c = g_app.cfg;
    if (g_menu.tab == TAB_MAP) {
        if (g_menu.sel == 0) { c.masterEnabled = !c.masterEnabled; g_app.blipsDirty = true; }
        else if (g_menu.sel == 1) {
            int s = (c.mapIconStyle + delta) % 3; if (s < 0) s += 3;
            c.mapIconStyle = s; g_app.blipsRebuild = true;
        } else if (g_menu.sel == 2) {
            int sf = (c.mapStatusFilter + delta) % 4; if (sf < 0) sf += 4;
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
                int m = (c.catMode[cat] + delta) % 4; if (m < 0) m += 4;
                c.catMode[cat] = m; g_app.blipsDirty = true;
            }
        }
        saveConfig();
    } else if (g_menu.tab == TAB_MISSIONS) {
        if (g_menu.sel == 0) {
            int f = (g_menu.missionFilter + delta) % 7; if (f < 0) f += 7;
            g_menu.missionFilter = f; g_menu.listDirty = true;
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
            if (gi >= 0 && gi < kGuidedJourneyCount) g_menu.pending = {9, gi};
        } else if (g_menu.missionFilter != MFILT_LIVE_FLOW) {
            int li = g_menu.sel - 6;
            if (li >= 0 && li < static_cast<int>(g_menu.listIndices.size())) g_menu.pending = {1, g_menu.listIndices[li]};
        }
    } else if (g_menu.tab == TAB_SAFES) {
        if (g_menu.sel == 0) { c.safesWithCodeOnly = !c.safesWithCodeOnly; g_menu.listDirty = true; saveConfig(); }
        else if (enterPressed) {
            int li = g_menu.sel - 1;
            if (li >= 0 && li < static_cast<int>(g_menu.listIndices.size())) g_menu.pending = {1, g_menu.listIndices[li]};
        }
    } else if (g_menu.tab == TAB_NEARBY) {
        if (g_menu.sel == 0) {
            g_menu.nearbyFilter += delta;
            if (g_menu.nearbyFilter < -1) g_menu.nearbyFilter = kCatCount - 1;
            if (g_menu.nearbyFilter >= kCatCount) g_menu.nearbyFilter = -1;
            g_menu.listDirty = true;
        } else if (enterPressed) {
            int li = g_menu.sel - 1;
            if (li >= 0 && li < static_cast<int>(g_menu.listIndices.size())) g_menu.pending = {1, g_menu.listIndices[li]};
        }
    } else if (g_menu.tab == TAB_SETTINGS) {
        if (g_menu.sel == 0) { int m = (c.safePopupMode + delta) % 4; if (m < 0) m += 4; c.safePopupMode = m; }
        else if (g_menu.sel == 1) { int d = (c.discoveryMode + delta) % 3; if (d < 0) d += 3; c.discoveryMode = d; }
        else if (g_menu.sel == 2) {
            c.discoveryRange += delta * 15.0f;
            if (c.discoveryRange < 45.0f) c.discoveryRange = 160.0f;
            if (c.discoveryRange > 160.0f) c.discoveryRange = 45.0f;
        } else if (g_menu.sel == 3) c.showHud = !c.showHud;
        else if (g_menu.sel == 4) { int b = (c.beaconMode + delta) % 3; if (b < 0) b += 3; c.beaconMode = b; }
        else if (g_menu.sel == 5) {
            c.autoDriveSpeed += delta * 4.0f;
            if (c.autoDriveSpeed < 12.0f) c.autoDriveSpeed = 48.0f;
            if (c.autoDriveSpeed > 48.0f) c.autoDriveSpeed = 12.0f;
        } else if (g_menu.sel == 6) c.autoCompleteOnArrive = !c.autoCompleteOnArrive;
        else if (g_menu.sel == 7 && enterPressed) {
            g_app.cfg = Config{}; g_app.blipsRebuild = true; saveConfig();
            showNotification("Journey Mod: Recommended defaults restored");
        } else if (g_menu.sel == 8 && enterPressed) {
            resetProgress(); showNotification("Journey Mod: Completed progress reset");
        } else if (g_menu.sel == 9 && enterPressed) g_menu.pending = {7, -1};
        else if (g_menu.sel == 10 && enterPressed) { saveConfig(); showNotification("Journey Mod: Settings saved"); }
        saveConfig();
    }
}

void menuHandleKey(DWORD key, BOOL isUp) {
    if (!g_app.menuOpen || isUp) return;
    const int total = currentRowCount();
    if (key == VK_ESCAPE || key == VK_BACK || key == VK_GAMEPAD_B) { menuClose(); return; }
    if (key == 'Q' || key == VK_GAMEPAD_LEFT_SHOULDER) {
        g_menu.tab = (g_menu.tab - 1 + kTabCount) % kTabCount; g_menu.sel = 0; g_menu.scroll = 0; g_menu.listDirty = true; return;
    }
    if (key == 'E' || key == VK_TAB || key == VK_GAMEPAD_RIGHT_SHOULDER) {
        g_menu.tab = (g_menu.tab + 1) % kTabCount; g_menu.sel = 0; g_menu.scroll = 0; g_menu.listDirty = true; return;
    }
    if (key == VK_UP || key == 'W' || key == VK_NUMPAD8 || key == VK_GAMEPAD_DPAD_UP) { g_menu.sel = (g_menu.sel - 1 + total) % total; return; }
    if (key == VK_DOWN || key == 'S' || key == VK_NUMPAD2 || key == VK_GAMEPAD_DPAD_DOWN) { g_menu.sel = (g_menu.sel + 1) % total; return; }
    if (key == VK_LEFT || key == 'A' || key == VK_NUMPAD4 || key == VK_GAMEPAD_DPAD_LEFT) { adjustRow(-1, false); return; }
    if (key == VK_RIGHT || key == 'D' || key == VK_NUMPAD6 || key == VK_GAMEPAD_DPAD_RIGHT) { adjustRow(1, false); return; }
    if (key == VK_RETURN || key == VK_SPACE || key == VK_NUMPAD5 || key == VK_GAMEPAD_A) { adjustRow(1, true); return; }

    if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter == MFILT_GUIDED && g_menu.sel >= 6) {
        int gi = g_menu.sel - 6;
        if (gi >= 0 && gi < kGuidedJourneyCount) {
            if (key == 'P') { g_menu.pending = {10, gi}; return; }
            if (key == 'T' || key == VK_GAMEPAD_X) { g_menu.pending = {11, gi}; return; }
            if (key == 'G' || key == VK_GAMEPAD_Y) { g_menu.pending = {12, gi}; return; }
        }
        return;
    }

    int poiIdx = -1;
    if (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter != MFILT_LIVE_FLOW && g_menu.sel >= 6) poiIdx = g_menu.listIndices[g_menu.sel - 6];
    else if ((g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) && g_menu.sel >= 1) poiIdx = g_menu.listIndices[g_menu.sel - 1];
    if (poiIdx >= 0) {
        if (key == 'T' || key == VK_GAMEPAD_X) { g_menu.pending = {2, poiIdx}; return; }
        if (key == 'G' || key == VK_GAMEPAD_Y) { g_menu.pending = {3, poiIdx}; return; }
        if (key == 'P') { g_menu.pending = {8, poiIdx}; return; }
    }
}

void menuProcessPending() {
    if (g_menu.listDirty) menuRebuildList();
    if (g_menu.pending.type == 0) return;
    MenuActionReq req = g_menu.pending;
    g_menu.pending = {};
    switch (req.type) {
        case 1: guidedStop(); activateMission(req.poiIndex); break;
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
        case 8: guidedStop(); preparePoiCondition(req.poiIndex); g_menu.listDirty = true; break;
        case 9: guidedStart(req.poiIndex); break;
        case 10: guidedStart(req.poiIndex); guidedPrepareStep(); break;
        case 11: guidedStart(req.poiIndex); menuClose(); guidedTeleportStep(); break;
        case 12: guidedStart(req.poiIndex); menuClose(); guidedAutoDriveStep(); break;
    }
}

}  // namespace jm
