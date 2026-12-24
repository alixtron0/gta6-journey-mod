#include "types_data.h"
#include "ui_menu.h"
#include "story_sync.h"
#include "discovery.h"
#include "journey_guide.h"
#include "tracker.h"
#include "esp.h"

#include <cstdio>

namespace jm {

static const char* kTabNames[kTabCount] = { "MAP", "JOURNEYS", "SAFES", "NEARBY", "SETTINGS" };

static const char* actionModeName(int a) {
    switch (a) {
        case ACT_TRACK:     return "TRACK ON MAP";
        case ACT_TELEPORT:  return "TELEPORT";
        case ACT_AUTODRIVE: return "AUTO-DRIVE";
        case ACT_PREPARE:   return "SET NIGHT / PREP";
        case ACT_FORCE:     return "FORCE (IGNORE DONE)";
        case ACT_MARKDONE:  return "MARK DONE / UNDONE";
        default:            return "TRACK ON MAP";
    }
}

static uint32_t statusColor(int st) {
    switch (st) {
        case PS_READY_NEAR: return 0x4ADE80FFu;
        case PS_NEEDS_PREP: return 0xFBBF24FFu;
        case PS_LOCKED:     return 0xF87171FFu;
        case PS_DONE:       return 0x94A3B8FFu;
        default:            return 0xCBD5E1FFu;
    }
}

static void drawRowItem(float x, float y, float w, float h, bool sel, const char* left, const char* right,
                        uint32_t rightCol, uint32_t tagCol = 0) {
    drawRect(x, y, w, h - 0.003f, sel ? 0x24344FE8u : 0x101624B8u);
    if (sel) drawRect(x, y, 0.0035f, h - 0.003f, 0xFF66B2FFu);
    else if (tagCol != 0) drawRect(x, y, 0.0025f, h - 0.003f, tagCol);
    drawText(left, x + 0.009f, y + 0.006f, 0.0145f, sel ? 0xFFFFFFFFu : 0xD4DCE8FFu, 0);
    if (right && right[0]) drawText(right, x + w - 0.009f, y + 0.006f, 0.0138f, rightCol, 2);
}

static void formatPoiRow(int idx, bool showBadge, char* left, size_t lcap, char* right, size_t rcap, uint32_t* rcol) {
    const Poi& p = g_app.pois[idx];
    const PoiEval ev = evaluatePoi(idx);
    const char* act = (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == idx) ? "* " : "";
    std::snprintf(left, lcap, "%s%.30s", act, p.name.c_str());

    float d = g_app.playerValid ? dist2D(g_app.playerPos.x, g_app.playerPos.y, p.x, p.y) : 0.0f;
    char ds[20];
    if (d >= 1000.0f) std::snprintf(ds, sizeof(ds), "%.1fkm", d / 1000.0f);
    else std::snprintf(ds, sizeof(ds), "%.0fm", d);

    if (!p.code.empty()) { std::snprintf(right, rcap, "%s (%s)", p.code.c_str(), ds); *rcol = 0xFFD95AFFu; }
    else if (showBadge) { std::snprintf(right, rcap, "%s %s", ev.badge, ds); *rcol = statusColor(ev.status); }
    else { std::snprintf(right, rcap, "%s", ds); *rcol = kCategories[p.cat].uiColor; }
}

static void getRowHelp(char* l1, size_t c1, char* l2, size_t c2) {
    const Config& c = g_app.cfg;
    const int r = g_menu.sel;
    l1[0] = 0; l2[0] = 0;
    if (g_menu.tab == TAB_MAP) {
        if (r == 0) { std::snprintf(l1, c1, "Master switch for all Journey Mod map & minimap markers."); std::snprintf(l2, c2, c.masterEnabled ? "ON: Active categories show on map & minimap." : "OFF: All category markers hidden."); }
        else if (r == 1) { std::snprintf(l1, c1, "Icon set rendered on both pause map and minimap."); std::snprintf(l2, c2, "%s", iconStyleDesc(c.mapIconStyle)); }
        else if (r == 2) { std::snprintf(l1, c1, "Filters map icons using your live Save Story Flow & Clock."); std::snprintf(l2, c2, "%s", mapStatusFilterDesc(c.mapStatusFilter)); }
        else if (r == 3) { std::snprintf(l1, c1, "Radius around you for NEARBY categories (150-3000m)."); std::snprintf(l2, c2, "Current: %.0f m.", c.scanRadius); }
        else if (r == 4) { std::snprintf(l1, c1, "Max simultaneous map markers (20-140)."); std::snprintf(l2, c2, "Prioritizes closest missions, safes, loot & hidden cars."); }
        else if (r == 5) { std::snprintf(l1, c1, "Live pickup scanner via worldGetAll (<220m)."); std::snprintf(l2, c2, c.liveEntityRadar ? "ON: Pins spawned world pickups." : "OFF: Curated database POIs only."); }
        else if (r - 6 >= 0 && r - 6 < kCatCount) {
            std::snprintf(l1, c1, "%s", kCategories[r - 6].desc);
            std::snprintf(l2, c2, "%s", modeDesc(c.catMode[r - 6]));
        }
    } else if (g_menu.tab == TAB_MISSIONS) {
        if (r == 0) { std::snprintf(l1, c1, "Switch between Guided Paths, filtered POIs & live Story Flow."); std::snprintf(l2, c2, "%s", missionFilterDesc(g_menu.missionFilter)); }
        else if (r <= 5) { std::snprintf(l1, c1, "Control your active Guided Journey or tracked target."); std::snprintf(l2, c2, "Alt+K pauses/resumes anytime; WASD always cancels Auto-Drive."); }
        else if (g_menu.missionFilter == MFILT_GUIDED && r - 6 < kGuidedJourneyCount) {
            GuidedEval g = evaluateGuidedJourney(r - 6);
            std::snprintf(l1, c1, "%.76s", g.reason);
            std::snprintf(l2, c2, "Left/Right: Pick Action (%s)  |  Enter: Run", actionModeName(g_menu.rowAction));
        } else if (g_menu.missionFilter == MFILT_LIVE_FLOW && r - 6 < static_cast<int>(g_flow.flowMissions.size())) {
            const FlowEntry& fe = g_flow.flowMissions[r - 6];
            std::snprintf(l1, c1, "Save Node 0x%08X | Ch.%d %s", fe.node, fe.chapter, fe.kind);
            std::snprintf(l2, c2, fe.isActive ? "ACTIVE NOW in your live save Story Flow." : "ALREADY FINISHED in your save.");
        } else if (r - 6 >= 0 && r - 6 < static_cast<int>(g_menu.listIndices.size())) {
            const PoiEval ev = evaluatePoi(g_menu.listIndices[r - 6]);
            std::snprintf(l1, c1, "%.76s", ev.reason);
            std::snprintf(l2, c2, "Left/Right: Pick Action (%s)  |  Enter: Run", actionModeName(g_menu.rowAction));
        }
    } else if (g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) {
        if (r == 0) {
            std::snprintf(l1, c1, g_menu.tab == TAB_SAFES ? "Toggle known static passwords vs all safes & vaults." : "Filter nearby 60 closest spots by category.");
            std::snprintf(l2, c2, "Use Left/Right to change filter.");
        } else if (r - 1 >= 0 && r - 1 < static_cast<int>(g_menu.listIndices.size())) {
            const Poi& p = g_app.pois[g_menu.listIndices[r - 1]];
            std::snprintf(l1, c1, !p.code.empty() ? "CODE: %s | %.52s" : "%.74s", !p.code.empty() ? p.code.c_str() : p.desc.c_str(), p.desc.c_str());
            std::snprintf(l2, c2, "Left/Right: Pick Action (%s)  |  Enter: Run", actionModeName(g_menu.rowAction));
        }
    } else if (g_menu.tab == TAB_SETTINGS) {
        if (r == 0) { std::snprintf(l1, c1, "Choose your zero-conflict Menu Hotkey (applied live)."); std::snprintf(l2, c2, "%s", menuKeyPresetDesc(c.menuKeyPreset)); }
        else if (r == 1) { std::snprintf(l1, c1, "When to show Safe / Vault / Keypad password pill."); std::snprintf(l2, c2, "%s", safePopupModeDesc(c.safePopupMode)); }
        else if (r == 2) { std::snprintf(l1, c1, "Minimal top-right pill when tracking a Journey or target."); std::snprintf(l2, c2, c.showHud ? "ON: Shows compact target name & distance." : "OFF: Hidden."); }
        else if (r == 3) { std::snprintf(l1, c1, "Brief 2-second inline status pills at bottom-right."); std::snprintf(l2, c2, c.showToasts ? "ON: Subtle non-blocking feedback." : "OFF: Completely silent."); }
        else if (r == 4) { std::snprintf(l1, c1, "Optional bottom pill when passing hidden cars/cards/safes."); std::snprintf(l2, c2, "%s", discoveryModeDesc(c.discoveryMode)); }
        else if (r == 5) { std::snprintf(l1, c1, "3D World ESP: wireframe boxes on nearby cars/loot/safes & pillars."); std::snprintf(l2, c2, "%s", espModeDesc(c.beaconMode)); }
        else if (r == 6) { std::snprintf(l1, c1, "Auto-Drive cruise speed (WASD always cancels immediately)."); std::snprintf(l2, c2, "Current: %.0f m/s (~%.0f km/h).", c.autoDriveSpeed, c.autoDriveSpeed * 3.6f); }
        else if (r == 7) { std::snprintf(l1, c1, "Auto-mark tracked POI completed when arriving (<16m)."); std::snprintf(l2, c2, c.autoCompleteOnArrive ? "ON: Auto-completes on arrival." : "OFF: Manual completion."); }
        else if (r == 8) { std::snprintf(l1, c1, "Immediately unfreezes player/vehicle & clears stuck AI tasks."); std::snprintf(l2, c2, "Also works anytime via Alt+U."); }
        else if (r == 9) { std::snprintf(l1, c1, "Restores clean zero-clutter recommended defaults."); std::snprintf(l2, c2, "Quiet HUD, Alt+J hotkey, Entry-Mode codes, Custom Icons."); }
        else if (r == 10) { std::snprintf(l1, c1, "Clears manually completed POIs in JourneyMod_progress.txt."); std::snprintf(l2, c2, "Live save Story Flow detections remain automatic."); }
        else if (r == 12) { std::snprintf(l1, c1, "Lists show finished/locked items too, so you can force-track them."); std::snprintf(l2, c2, c.listShowDone ? "ON: Done items are listed with a [DONE] badge." : "OFF: Lists follow the Map Status Filter."); }
        else if (r == 11) { std::snprintf(l1, c1, "Hot-reloads ViceHook plugins without closing GTA VI."); std::snprintf(l2, c2, "Saves JourneyMod.ini & progress cleanly first."); }
    }
}

void menuDraw() {
    if (!g_app.menuOpen || !gameInView()) return;
    if (g_menu.listDirty) menuRebuildList();

    // Sleek left-side drawer: keeps >60% of live game viewport open & WASD usable
    const float x = 0.018f, y = 0.036f, w = 0.365f, h = 0.870f;
    drawGradient(x, y, w, h, 0x080C16EBu, 0x0E1525E4u, 0, 0.010f, 0.0f);
    drawRect(x, y, w, 0.004f, 0xFF66B2FFu);

    drawText("JOURNEY MOD", x + 0.012f, y + 0.012f, 0.020f, 0xFFFFFFFFu, 0);
    char stat[72];
    if (g_flow.valid) std::snprintf(stat, sizeof(stat), "Ch.%d | %02d:00 | Blips:%d", g_flow.currentChapter, g_flow.clockHour, trackerActiveBlipCount());
    else std::snprintf(stat, sizeof(stat), "%zu POIs | Blips:%d", g_app.pois.size(), trackerActiveBlipCount());
    drawText(stat, x + w - 0.012f, y + 0.016f, 0.0125f, 0x7DD3FCFFu, 2);

    const float tabY = y + 0.044f, tabH = 0.030f;
    const float tabW = (w - 0.016f) / static_cast<float>(kTabCount);
    for (int t = 0; t < kTabCount; ++t) {
        float tx = x + 0.008f + t * tabW;
        bool active = (t == g_menu.tab);
        drawRect(tx + 0.0015f, tabY, tabW - 0.003f, tabH, active ? 0x3A1E3AE8u : 0x131B2CC8u);
        if (active) drawRect(tx + 0.0015f, tabY + tabH - 0.0025f, tabW - 0.003f, 0.0025f, 0xFF66B2FFu);
        drawText(kTabNames[t], tx + tabW * 0.5f, tabY + 0.007f, 0.0122f, active ? 0xFFFFFFFFu : 0x94A3B8FFu, 1);
    }

    const bool showActionStrip = (g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY ||
                                  (g_menu.tab == TAB_MISSIONS && g_menu.missionFilter != MFILT_LIVE_FLOW));
    float listY = tabY + tabH + 0.008f;
    if (showActionStrip) {
        drawRect(x + 0.009f, listY, w - 0.018f, 0.026f, 0x151E33DCu);
        drawText("Enter Action (Left/Right):", x + 0.016f, listY + 0.005f, 0.0122f, 0x94A3B8FFu, 0);
        char actBuf[48];
        std::snprintf(actBuf, sizeof(actBuf), "< %s >", (g_menu.rowAction == ACT_TRACK && menuSelectedRowTracked()) ? "STOP TRACKING" : actionModeName(g_menu.rowAction));
        drawText(actBuf, x + w - 0.016f, listY + 0.005f, 0.0128f, 0xFFD95AFFu, 2);
        listY += 0.031f;
    }

    const float rowH = 0.037f;
    const int maxVis = showActionStrip ? 16 : 17;
    int total = 0;
    if (g_menu.tab == TAB_MAP) total = 6 + kCatCount;
    else if (g_menu.tab == TAB_MISSIONS) {
        if (g_menu.missionFilter == MFILT_GUIDED) total = 6 + kGuidedJourneyCount;
        else if (g_menu.missionFilter == MFILT_LIVE_FLOW) total = 6 + static_cast<int>(g_flow.flowMissions.size());
        else total = 6 + static_cast<int>(g_menu.listIndices.size());
    } else if (g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) total = 1 + static_cast<int>(g_menu.listIndices.size());
    else if (g_menu.tab == TAB_SETTINGS) total = 13;

    if (g_menu.sel < g_menu.scroll) g_menu.scroll = g_menu.sel;
    if (g_menu.sel >= g_menu.scroll + maxVis) g_menu.scroll = g_menu.sel - maxVis + 1;
    if (g_menu.scroll < 0) g_menu.scroll = 0;

    const Config& c = g_app.cfg;
    const float rx = x + 0.009f, rw = w - 0.024f;
    char lb[96], rb[96];

    for (int vis = 0; vis < maxVis; ++vis) {
        int row = g_menu.scroll + vis;
        if (row >= total) break;
        float ry = listY + vis * rowH;
        bool sel = (row == g_menu.sel);
        uint32_t rcol = 0x93C5FDFFu, tcol = 0;
        lb[0] = 0; rb[0] = 0;

        if (g_menu.tab == TAB_MAP) {
            if (row == 0) { std::snprintf(lb, sizeof(lb), "Master Map Tracker"); std::snprintf(rb, sizeof(rb), c.masterEnabled ? "ON" : "OFF"); rcol = c.masterEnabled ? 0x4ADE80FFu : 0xF87171FFu; }
            else if (row == 1) { std::snprintf(lb, sizeof(lb), "Map Icon Style"); std::snprintf(rb, sizeof(rb), "< %s >", iconStyleName(c.mapIconStyle)); rcol = 0xFFD95AFFu; }
            else if (row == 2) { std::snprintf(lb, sizeof(lb), "Status Filter"); std::snprintf(rb, sizeof(rb), "< %s >", mapStatusFilterName(c.mapStatusFilter)); rcol = 0x4ADE80FFu; }
            else if (row == 3) { std::snprintf(lb, sizeof(lb), "Nearby Scan Radius"); std::snprintf(rb, sizeof(rb), "< %.0f m >", c.scanRadius); }
            else if (row == 4) { std::snprintf(lb, sizeof(lb), "Max Map Blips"); std::snprintf(rb, sizeof(rb), "< %d >", c.maxBlips); }
            else if (row == 5) { std::snprintf(lb, sizeof(lb), "Live Pickup Radar"); std::snprintf(rb, sizeof(rb), c.liveEntityRadar ? "ON" : "OFF"); }
            else {
                int cat = row - 6;
                std::snprintf(lb, sizeof(lb), "%s", kCategories[cat].name);
                std::snprintf(rb, sizeof(rb), "< %s >", modeName(c.catMode[cat]));
                tcol = kCategories[cat].uiColor;
                rcol = (c.catMode[cat] == MODE_OFF) ? 0x94A3B8FFu : kCategories[cat].uiColor;
            }
        } else if (g_menu.tab == TAB_MISSIONS) {
            const bool hasAny = g_guided.active || (g_app.mission.state != MS_IDLE);
            const bool isPaused = g_guided.active ? g_guided.paused : (g_app.mission.state == MS_PAUSED);
            if (row == 0) { std::snprintf(lb, sizeof(lb), "Filter View"); std::snprintf(rb, sizeof(rb), "< %s >", missionFilterName(g_menu.missionFilter)); rcol = 0x7DD3FCFFu; }
            else if (row == 1) { std::snprintf(lb, sizeof(lb), isPaused ? "Resume Active Journey" : "Pause Active Journey"); std::snprintf(rb, sizeof(rb), hasAny ? "ENTER" : "-"); rcol = 0xFFD95AFFu; }
            else if (row == 2) { std::snprintf(lb, sizeof(lb), "Stop Active Journey"); std::snprintf(rb, sizeof(rb), hasAny ? "STOP" : "-"); rcol = 0xF87171FFu; }
            else if (row == 3) { std::snprintf(lb, sizeof(lb), "Auto-Drive to Active"); std::snprintf(rb, sizeof(rb), hasAny ? "DRIVE" : "-"); rcol = 0x4ADE80FFu; }
            else if (row == 4) { std::snprintf(lb, sizeof(lb), "Teleport to Active"); std::snprintf(rb, sizeof(rb), hasAny ? "WARP" : "-"); rcol = 0x5DD5F0FFu; }
            else if (row == 5) { std::snprintf(lb, sizeof(lb), g_guided.active ? "Next Guided Step" : "Mark Active Completed"); std::snprintf(rb, sizeof(rb), hasAny ? "DONE" : "-"); rcol = 0x4ADE80FFu; }
            else if (g_menu.missionFilter == MFILT_GUIDED) {
                int gi = row - 6; GuidedEval gev = evaluateGuidedJourney(gi);
                std::snprintf(lb, sizeof(lb), "%s%.28s", (g_guided.active && g_guided.defIndex == gi) ? "* " : "", kGuidedJourneys[gi].name);
                std::snprintf(rb, sizeof(rb), "%s", gev.badge); rcol = statusColor(gev.status); tcol = 0xFF66B2FFu;
            } else if (g_menu.missionFilter == MFILT_LIVE_FLOW) {
                const FlowEntry& fe = g_flow.flowMissions[row - 6];
                std::snprintf(lb, sizeof(lb), "Ch.%d %.26s", fe.chapter, fe.title);
                std::snprintf(rb, sizeof(rb), fe.isActive ? "[ACTIVE]" : "[DONE]");
                rcol = fe.isActive ? 0x4ADE80FFu : 0x94A3B8FFu; tcol = rcol;
            } else {
                int idx = g_menu.listIndices[row - 6];
                formatPoiRow(idx, true, lb, sizeof(lb), rb, sizeof(rb), &rcol);
                tcol = statusColor(evaluatePoi(idx).status);
            }
        } else if (g_menu.tab == TAB_SAFES) {
            if (row == 0) { std::snprintf(lb, sizeof(lb), "Filter"); std::snprintf(rb, sizeof(rb), c.safesWithCodeOnly ? "< KNOWN CODES >" : "< ALL SAFES >"); rcol = 0xFFD95AFFu; }
            else { formatPoiRow(g_menu.listIndices[row - 1], false, lb, sizeof(lb), rb, sizeof(rb), &rcol); tcol = 0xFFD147FFu; }
        } else if (g_menu.tab == TAB_NEARBY) {
            if (row == 0) { std::snprintf(lb, sizeof(lb), "Category"); std::snprintf(rb, sizeof(rb), "< %s >", g_menu.nearbyFilter < 0 ? "ALL" : kCategories[g_menu.nearbyFilter].name); rcol = 0x5DD5F0FFu; }
            else { int idx = g_menu.listIndices[row - 1]; formatPoiRow(idx, true, lb, sizeof(lb), rb, sizeof(rb), &rcol); tcol = kCategories[g_app.pois[idx].cat].uiColor; }
        } else if (g_menu.tab == TAB_SETTINGS) {
            if (row == 0) { std::snprintf(lb, sizeof(lb), "Menu Hotkey"); std::snprintf(rb, sizeof(rb), "< %s >", menuKeyPresetName(c.menuKeyPreset)); rcol = 0xFF66B2FFu; }
            else if (row == 1) { std::snprintf(lb, sizeof(lb), "Safe / Vault Password"); std::snprintf(rb, sizeof(rb), "< %s >", safePopupModeName(c.safePopupMode)); rcol = 0xFFD95AFFu; }
            else if (row == 2) { std::snprintf(lb, sizeof(lb), "Active Target HUD Pill"); std::snprintf(rb, sizeof(rb), c.showHud ? "ON" : "OFF"); }
            else if (row == 3) { std::snprintf(lb, sizeof(lb), "Inline Status Toasts"); std::snprintf(rb, sizeof(rb), c.showToasts ? "ON" : "OFF"); }
            else if (row == 4) { std::snprintf(lb, sizeof(lb), "Optional Discovery Pill"); std::snprintf(rb, sizeof(rb), "< %s >", discoveryModeName(c.discoveryMode)); }
            else if (row == 5) { std::snprintf(lb, sizeof(lb), "3D World ESP"); std::snprintf(rb, sizeof(rb), "< %s >", espModeName(c.beaconMode)); rcol = 0x5DD5F0FFu; }
            else if (row == 6) { std::snprintf(lb, sizeof(lb), "Auto-Drive Speed"); std::snprintf(rb, sizeof(rb), "< %.0f m/s >", c.autoDriveSpeed); }
            else if (row == 7) { std::snprintf(lb, sizeof(lb), "Auto-Complete on Arrival"); std::snprintf(rb, sizeof(rb), c.autoCompleteOnArrive ? "ON" : "OFF"); }
            else if (row == 8) { std::snprintf(lb, sizeof(lb), "Unstick Player (Alt+U)"); std::snprintf(rb, sizeof(rb), "RUN"); rcol = 0x4ADE80FFu; }
            else if (row == 9) { std::snprintf(lb, sizeof(lb), "Restore Clean Defaults"); std::snprintf(rb, sizeof(rb), "RESET"); rcol = 0xFFD95AFFu; }
            else if (row == 10) { std::snprintf(lb, sizeof(lb), "Reset Completed Progress"); std::snprintf(rb, sizeof(rb), "CLEAR"); rcol = 0xF87171FFu; }
            else if (row == 11) { std::snprintf(lb, sizeof(lb), "Hot-Reload Plugins"); std::snprintf(rb, sizeof(rb), "RELOAD"); rcol = 0x5DD5F0FFu; }
            else if (row == 12) { std::snprintf(lb, sizeof(lb), "Show Done/Locked in Lists"); std::snprintf(rb, sizeof(rb), c.listShowDone ? "ON" : "OFF"); }
        }
        drawRowItem(rx, ry, rw, rowH, sel, lb, rb, rcol, tcol);
    }

    // Subtle visual scrollbar on right edge
    if (total > maxVis) {
        const float trackH = maxVis * rowH - 0.004f;
        const float thumbH = trackH * (static_cast<float>(maxVis) / static_cast<float>(total));
        const float thumbY = listY + (trackH - thumbH) * (static_cast<float>(g_menu.scroll) / static_cast<float>(total - maxVis));
        drawRect(x + w - 0.011f, listY, 0.003f, trackH, 0x1E293BA0u);
        drawRect(x + w - 0.011f, thumbY, 0.003f, thumbH < 0.02f ? 0.02f : thumbH, 0xFF66B2D0u);
    }

    char d1[160], d2[160];
    getRowHelp(d1, sizeof(d1), d2, sizeof(d2));
    const float footY = y + h - 0.088f;
    drawRect(rx, footY, w - 0.018f, 0.056f, 0x0B1120E6u);
    drawRect(rx, footY, 0.003f, 0.056f, 0x5DD5F0FFu);
    drawText(d1, rx + 0.009f, footY + 0.007f, 0.0124f, 0xF1F5F9FFu, 0);
    drawText(d2, rx + 0.009f, footY + 0.029f, 0.0118f, 0x7DD3FCFFu, 0);

    char nav[96];
    std::snprintf(nav, sizeof(nav), "Arrows:Nav  Tab:Tabs  Enter:Go  Esc:Close  (%d/%d)", g_menu.sel + 1, total > 0 ? total : 1);
    drawText(nav, rx + 0.002f, y + h - 0.025f, 0.0116f, 0x94A3B8FFu, 0);
}

}  // namespace jm
