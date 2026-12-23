#include "types_data.h"
#include "ui_menu.h"
#include "story_sync.h"
#include "discovery.h"
#include "journey_guide.h"
#include "tracker.h"

#include <cstdio>

namespace jm {

static const char* kTabNames[kTabCount] = {
    "MAP & MINIMAP", "MISSIONS", "SAFES & CODES", "NEARBY RADAR", "SETTINGS"
};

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
    drawRect(x, y, w, h - 0.004f, sel ? 0x26344DF0u : 0x111726D4u);
    if (sel) drawRect(x, y, 0.004f, h - 0.004f, 0xFF66B2FFu);
    else if (tagCol != 0) drawRect(x, y, 0.003f, h - 0.004f, tagCol);
    drawText(left, x + 0.012f, y + 0.007f, 0.0165f, sel ? 0xFFFFFFFFu : 0xD4DCE8FFu, 0);
    if (right && right[0]) drawText(right, x + w - 0.012f, y + 0.007f, 0.0165f, rightCol, 2);
}

static void formatPoiRow(int idx, bool showStatusBadge, char* left, size_t lcap, char* right, size_t rcap, uint32_t* rcol) {
    const Poi& p = g_app.pois[idx];
    const PoiEval ev = evaluatePoi(idx);
    const char* actTag = (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == idx) ? "* " : "";
    std::snprintf(left, lcap, "%s%.46s", actTag, p.name.c_str());

    float d = g_app.playerValid ? dist2D(g_app.playerPos.x, g_app.playerPos.y, p.x, p.y) : 0.0f;
    char distStr[24];
    if (d >= 1000.0f) std::snprintf(distStr, sizeof(distStr), "%.1fkm", d / 1000.0f);
    else std::snprintf(distStr, sizeof(distStr), "%.0fm", d);

    if (!p.code.empty()) {
        std::snprintf(right, rcap, "CODE: %s  (%s)", p.code.c_str(), distStr);
        *rcol = 0xFFD95AFFu;
    } else if (showStatusBadge) {
        std::snprintf(right, rcap, "%s  %s", ev.badge, distStr);
        *rcol = statusColor(ev.status);
    } else {
        std::snprintf(right, rcap, "%s  %s", kCategories[p.cat].name, distStr);
        *rcol = kCategories[p.cat].uiColor;
    }
}

static void getRowHelp(char* line1, size_t cap1, char* line2, size_t cap2) {
    const Config& c = g_app.cfg;
    const int row = g_menu.sel;
    line1[0] = 0; line2[0] = 0;

    if (g_menu.tab == TAB_MAP) {
        if (row == 0) {
            std::snprintf(line1, cap1, "Master switch for all Journey Mod map and minimap markers.");
            std::snprintf(line2, cap2, c.masterEnabled ? "ON: Enabled categories appear live on map & minimap."
                                                       : "OFF: All category markers hidden (active journeys still work).");
        } else if (row == 1) {
            std::snprintf(line1, cap1, "Choose icon style rendered on pause map and minimap.");
            std::snprintf(line2, cap2, "%s", iconStyleDesc(c.mapIconStyle));
        } else if (row == 2) {
            std::snprintf(line1, cap1, "Filters map & minimap markers using your live Save Story Flow & Clock.");
            std::snprintf(line2, cap2, "%s", mapStatusFilterDesc(c.mapStatusFilter));
        } else if (row == 3) {
            std::snprintf(line1, cap1, "Radius around player for categories set to NEARBY mode.");
            std::snprintf(line2, cap2, "Current: %.0f m (150-3000m). Smaller = cleaner radar; larger = wider view.", c.scanRadius);
        } else if (row == 4) {
            std::snprintf(line1, cap1, "Maximum simultaneous map markers to keep radar clean & FPS smooth.");
            std::snprintf(line2, cap2, "Current: %d blips (20-140). Nearest side missions, safes & cars prioritized.", c.maxBlips);
        } else if (row == 5) {
            std::snprintf(line1, cap1, "Scans live world pickups via worldGetAll and pins them on minimap.");
            std::snprintf(line2, cap2, c.liveEntityRadar ? "ON: Shows green cash icons for live pickups within 220m."
                                                         : "OFF: Only shows curated map database POIs.");
        } else {
            int cat = row - 6;
            if (cat >= 0 && cat < kCatCount) {
                std::snprintf(line1, cap1, "%s: %s", kCategories[cat].name, kCategories[cat].desc);
                std::snprintf(line2, cap2, "%s", modeDesc(c.catMode[cat]));
            }
        }
    } else if (g_menu.tab == TAB_MISSIONS) {
        if (row == 0) {
            std::snprintf(line1, cap1, "Choose Guided Multi-Step Journeys, filtered side POIs, or live Save Story Flow.");
            std::snprintf(line2, cap2, "%s", missionFilterDesc(g_menu.missionFilter));
        } else if (row == 1) {
            std::snprintf(line1, cap1, "Hold/Pause or Resume your active Guided Journey or Mission target.");
            std::snprintf(line2, cap2, "PAUSED turns target grey & stops auto-drive; RESUME restores full path.");
        } else if (row == 2) {
            std::snprintf(line1, cap1, "Deactivate and clear the active Guided Journey or Mission waypoint.");
            std::snprintf(line2, cap2, "Removes all route markers, stops auto-drive and hides the tracker HUD.");
        } else if (row == 3) {
            std::snprintf(line1, cap1, "Engages AI Auto-Drive to your current journey step or active target.");
            std::snprintf(line2, cap2, "Requires being inside a vehicle; snaps to nearest road node & stops on arrival.");
        } else if (row == 4) {
            std::snprintf(line1, cap1, "Safely teleports you (and your vehicle) to the current step or target.");
            std::snprintf(line2, cap2, "Streams ground collision automatically and lands cleanly on the ground.");
        } else if (row == 5) {
            std::snprintf(line1, cap1, g_guided.active ? "Advances active Guided Journey to the next step on the route (PgDn)."
                                                       : "Marks active POI Completed and saves it to JourneyMod_progress.txt.");
            std::snprintf(line2, cap2, g_guided.active ? "Use if a dynamic spawn (like UFO car) wasn't at step #1 to jump to #2."
                                                       : "Completed POIs stay checked off across sessions and hide from radar.");
        } else if (g_menu.missionFilter == MFILT_GUIDED) {
            int gi = row - 6;
            if (gi >= 0 && gi < kGuidedJourneyCount) {
                GuidedEval gev = evaluateGuidedJourney(gi);
                std::snprintf(line1, cap1, "%s  %s", gev.badge, gev.reason);
                std::snprintf(line2, cap2, "[Enter/A]: Start Guided Path  [P]: Set Night & Start  [T/X]: Warp  [G/Y]: Auto-Drive");
            }
        } else if (g_menu.missionFilter == MFILT_LIVE_FLOW) {
            int fi = row - 6;
            if (fi >= 0 && fi < static_cast<int>(g_flow.flowMissions.size())) {
                const FlowEntry& fe = g_flow.flowMissions[fi];
                std::snprintf(line1, cap1, "Save Node 0x%08X | %s | Chapter %d | %s",
                              fe.node, fe.kind, fe.chapter,
                              fe.selfStart ? "Auto-starts when node activates" : "Starts at map marker / contact");
                std::snprintf(line2, cap2, fe.isActive ? "STATUS: ACTIVE / POSSIBLE NOW in your live save Story Flow."
                                                       : "STATUS: ALREADY FINISHED in your live save Story Flow.");
            }
        } else if (row - 6 >= 0 && row - 6 < static_cast<int>(g_menu.listIndices.size())) {
            int idx = g_menu.listIndices[row - 6];
            const PoiEval ev = evaluatePoi(idx);
            std::snprintf(line1, cap1, "%s  %s", ev.badge, ev.reason);
            std::snprintf(line2, cap2, "[Enter/A]: Track  [P]: Prepare Cond.  [T/X]: Teleport  [G/Y]: Auto-Drive | %.42s",
                          g_app.pois[idx].desc.c_str());
        }
    } else if (g_menu.tab == TAB_SAFES) {
        if (row == 0) {
            std::snprintf(line1, cap1, "Filter the Safes, Vaults & Keypads browser list below.");
            std::snprintf(line2, cap2, c.safesWithCodeOnly ? "KNOWN CODES ONLY: Lists safes/doors with fixed static passwords."
                                                           : "ALL SAFES & VAULTS: Includes dynamic banks & environmental clue safes.");
        } else if (row - 1 >= 0 && row - 1 < static_cast<int>(g_menu.listIndices.size())) {
            int idx = g_menu.listIndices[row - 1];
            const Poi& p = g_app.pois[idx];
            if (!p.code.empty()) std::snprintf(line1, cap1, "CODE: %s | %.96s", p.code.c_str(), p.desc.c_str());
            else std::snprintf(line1, cap1, "%s", evaluatePoi(idx).reason);
            std::snprintf(line2, cap2, "Coords (%.0f, %.0f) | [Enter/A]: Track  [T/X]: Teleport  [G/Y]: Auto-Drive", p.x, p.y);
        }
    } else if (g_menu.tab == TAB_NEARBY) {
        if (row == 0) {
            std::snprintf(line1, cap1, "Filter the live distance-sorted Nearby Radar list (closest 60 spots).");
            std::snprintf(line2, cap2, g_menu.nearbyFilter < 0 ? "ALL CATEGORIES: Respects Map Status Filter (hides Done/Locked by default)."
                                                               : kCategories[g_menu.nearbyFilter].desc);
        } else if (row - 1 >= 0 && row - 1 < static_cast<int>(g_menu.listIndices.size())) {
            int idx = g_menu.listIndices[row - 1];
            std::snprintf(line1, cap1, "%s | %s", kCategories[g_app.pois[idx].cat].name, evaluatePoi(idx).reason);
            std::snprintf(line2, cap2, "[Enter/A]: Track  [P]: Prepare Cond.  [T/X]: Teleport  [G/Y]: Auto-Drive");
        }
    } else if (g_menu.tab == TAB_SETTINGS) {
        if (row == 0) { std::snprintf(line1, cap1, "When to automatically display the Safe / Vault / Door password overlay."); std::snprintf(line2, cap2, "%s", safePopupModeDesc(c.safePopupMode)); }
        else if (row == 1) { std::snprintf(line1, cap1, "Drive-By Discovery Alert: pops up when passing hidden cars, cards, safes & loot."); std::snprintf(line2, cap2, "%s", discoveryModeDesc(c.discoveryMode)); }
        else if (row == 2) { std::snprintf(line1, cap1, "Distance radius for Drive-By Discovery Alerts while driving or walking."); std::snprintf(line2, cap2, "Current: %.0f m (45-160m). Press [M] when alert appears to mark on map!", c.discoveryRange); }
        else if (row == 3) { std::snprintf(line1, cap1, "Shows the compact Journey / Guided Step HUD card on top-right."); std::snprintf(line2, cap2, c.showHud ? "ON: Displays step path, distance, compass & instructions." : "OFF: Hides the top-right Journey HUD card."); }
        else if (row == 4) { std::snprintf(line1, cap1, "Floating 3D distance tags projected directly onto spots in the world."); std::snprintf(line2, cap2, "%s", beaconModeDesc(c.beaconMode)); }
        else if (row == 5) { std::snprintf(line1, cap1, "Target cruising speed for AI Auto-Drive (F10 / G in a vehicle)."); std::snprintf(line2, cap2, "Current: %.0f m/s (~%.0f km/h). 20-28 m/s gives cleanest traffic handling.", c.autoDriveSpeed, c.autoDriveSpeed * 3.6f); }
        else if (row == 6) { std::snprintf(line1, cap1, "Automatically marks your active target Completed when arriving (<16m)."); std::snprintf(line2, cap2, c.autoCompleteOnArrive ? "ON: Auto-completes & clears active target on arrival." : "OFF: Keeps target active until you complete or deactivate it."); }
        else if (row == 7) { std::snprintf(line1, cap1, "Resets all Journey Mod settings back to clean recommended defaults."); std::snprintf(line2, cap2, "Restores Never-Miss Discovery Alerts, Thematic Icons, Entry-Mode Codes & 450m radius."); }
        else if (row == 8) { std::snprintf(line1, cap1, "Clears every spot marked Completed in JourneyMod_progress.txt."); std::snprintf(line2, cap2, "Live Story Flow completions from your save remain detected automatically."); }
        else if (row == 9) { std::snprintf(line1, cap1, "Triggers ViceHook live hot-reload for all .asi plugins without restarting."); std::snprintf(line2, cap2, "Same as pressing Insert in-game; cleanly saves config & progress first."); }
        else if (row == 10) { std::snprintf(line1, cap1, "Writes all current preferences to JourneyMod\\JourneyMod.ini now."); std::snprintf(line2, cap2, "Changes also save automatically whenever you adjust an option or close menu."); }
    }
}

void menuDraw() {
    if (!g_app.menuOpen || !gameInView()) return;
    if (g_menu.listDirty) menuRebuildList();

    const float x = 0.15f, y = 0.06f, w = 0.70f, h = 0.87f;
    drawGradient(x, y, w, h, 0x090D18F4u, 0x0F1524F0u, 0, 0.012f, 0.0f);
    drawRect(x, y, w, 0.005f, 0xFF66B2FFu);

    drawText("JOURNEY MOD  |  NEVER MISS ANYTHING IN LEONIDA", x + 0.018f, y + 0.015f, 0.022f, 0xFFFFFFFFu, 0);
    char stat[128];
    if (g_flow.valid) {
        std::snprintf(stat, sizeof(stat), "Ch.%d | %02d:00 | %s | Flow:%d/%d | Blips:%d",
                      g_flow.currentChapter, g_flow.clockHour, g_flow.inMission ? "In Mission" : "Free Roam",
                      g_flow.activeCount, g_flow.finishedCount, trackerActiveBlipCount());
    } else {
        std::snprintf(stat, sizeof(stat), "POIs: %zu   Blips: %d/%d   Done: %zu",
                      g_app.pois.size(), trackerActiveBlipCount(), g_app.cfg.maxBlips, g_app.completedIds.size());
    }
    drawText(stat, x + w - 0.018f, y + 0.019f, 0.014f, 0x7DD3FCFFu, 2);

    const float tabY = y + 0.053f, tabH = 0.036f;
    const float tabW = (w - 0.024f) / static_cast<float>(kTabCount);
    for (int t = 0; t < kTabCount; ++t) {
        float tx = x + 0.012f + t * tabW;
        bool active = (t == g_menu.tab);
        drawRect(tx + 0.002f, tabY, tabW - 0.004f, tabH, active ? 0x3A1E3AF0u : 0x141C2ED0u);
        if (active) drawRect(tx + 0.002f, tabY + tabH - 0.003f, tabW - 0.004f, 0.003f, 0xFF66B2FFu);
        drawText(kTabNames[t], tx + tabW * 0.5f, tabY + 0.009f, 0.0145f, active ? 0xFFFFFFFFu : 0x94A3B8FFu, 1);
    }

    const float listY = tabY + tabH + 0.012f;
    const float rowH = 0.041f;
    const int maxVis = 14;
    int total = 0;
    if (g_menu.tab == TAB_MAP) total = 6 + kCatCount;
    else if (g_menu.tab == TAB_MISSIONS) {
        if (g_menu.missionFilter == MFILT_GUIDED) total = 6 + kGuidedJourneyCount;
        else if (g_menu.missionFilter == MFILT_LIVE_FLOW) total = 6 + static_cast<int>(g_flow.flowMissions.size());
        else total = 6 + static_cast<int>(g_menu.listIndices.size());
    } else if (g_menu.tab == TAB_SAFES || g_menu.tab == TAB_NEARBY) total = 1 + static_cast<int>(g_menu.listIndices.size());
    else if (g_menu.tab == TAB_SETTINGS) total = 11;

    if (g_menu.sel < g_menu.scroll) g_menu.scroll = g_menu.sel;
    if (g_menu.sel >= g_menu.scroll + maxVis) g_menu.scroll = g_menu.sel - maxVis + 1;
    if (g_menu.scroll < 0) g_menu.scroll = 0;

    const Config& c = g_app.cfg;
    const float rx = x + 0.014f, rw = w - 0.028f;
    char lbuf[128], rbuf[128];

    for (int vis = 0; vis < maxVis; ++vis) {
        int row = g_menu.scroll + vis;
        if (row >= total) break;
        float ry = listY + vis * rowH;
        bool sel = (row == g_menu.sel);
        uint32_t rcol = 0x93C5FDFFu, tcol = 0;
        lbuf[0] = 0; rbuf[0] = 0;

        if (g_menu.tab == TAB_MAP) {
            if (row == 0) { std::snprintf(lbuf, sizeof(lbuf), "Master Map & Minimap Tracker"); std::snprintf(rbuf, sizeof(rbuf), c.masterEnabled ? "ON" : "OFF"); rcol = c.masterEnabled ? 0x4ADE80FFu : 0xF87171FFu; }
            else if (row == 1) { std::snprintf(lbuf, sizeof(lbuf), "Map & Minimap Icon Style"); std::snprintf(rbuf, sizeof(rbuf), "< %s >", iconStyleName(c.mapIconStyle)); rcol = 0xFFD95AFFu; }
            else if (row == 2) { std::snprintf(lbuf, sizeof(lbuf), "Map Status Filter (Save & Clock)"); std::snprintf(rbuf, sizeof(rbuf), "< %s >", mapStatusFilterName(c.mapStatusFilter)); rcol = 0x4ADE80FFu; }
            else if (row == 3) { std::snprintf(lbuf, sizeof(lbuf), "Nearby Scan Radius"); std::snprintf(rbuf, sizeof(rbuf), "< %.0f m >", c.scanRadius); }
            else if (row == 4) { std::snprintf(lbuf, sizeof(lbuf), "Max Simultaneous Map Blips"); std::snprintf(rbuf, sizeof(rbuf), "< %d >", c.maxBlips); }
            else if (row == 5) { std::snprintf(lbuf, sizeof(lbuf), "Live Pickup Radar (worldGetAll)"); std::snprintf(rbuf, sizeof(rbuf), c.liveEntityRadar ? "ON" : "OFF"); }
            else {
                int cat = row - 6;
                std::snprintf(lbuf, sizeof(lbuf), "Track: %s", kCategories[cat].name);
                std::snprintf(rbuf, sizeof(rbuf), "< %s >", modeName(c.catMode[cat]));
                tcol = kCategories[cat].uiColor;
                rcol = (c.catMode[cat] == MODE_OFF) ? 0x94A3B8FFu : kCategories[cat].uiColor;
            }
        } else if (g_menu.tab == TAB_MISSIONS) {
            const bool hasAny = g_guided.active || (g_app.mission.state != MS_IDLE);
            const bool isPaused = g_guided.active ? g_guided.paused : (g_app.mission.state == MS_PAUSED);
            if (row == 0) {
                std::snprintf(lbuf, sizeof(lbuf), "Mission View / Filter");
                std::snprintf(rbuf, sizeof(rbuf), "< %s >", missionFilterName(g_menu.missionFilter));
                rcol = 0x7DD3FCFFu;
            } else if (row == 1) {
                std::snprintf(lbuf, sizeof(lbuf), isPaused ? "Resume Held Journey / Mission" : "Hold / Pause Active Journey");
                std::snprintf(rbuf, sizeof(rbuf), hasAny ? (isPaused ? "PAUSED -> RESUME" : "ACTIVE -> PAUSE") : "NONE");
                rcol = 0xFFD95AFFu;
            } else if (row == 2) { std::snprintf(lbuf, sizeof(lbuf), "Deactivate / Stop Active Journey"); std::snprintf(rbuf, sizeof(rbuf), hasAny ? "STOP" : "-"); rcol = 0xF87171FFu; }
            else if (row == 3) { std::snprintf(lbuf, sizeof(lbuf), "Auto-Drive to Current Step / Target"); std::snprintf(rbuf, sizeof(rbuf), hasAny ? "DRIVE" : "-"); rcol = 0x4ADE80FFu; }
            else if (row == 4) { std::snprintf(lbuf, sizeof(lbuf), "Teleport to Current Step / Target"); std::snprintf(rbuf, sizeof(rbuf), hasAny ? "GO NOW" : "-"); rcol = 0x5DD5F0FFu; }
            else if (row == 5) {
                std::snprintf(lbuf, sizeof(lbuf), g_guided.active ? "Next Step in Guided Journey (PgDn)" : "Mark Active Target Completed");
                std::snprintf(rbuf, sizeof(rbuf), hasAny ? (g_guided.active ? "NEXT STEP" : "COMPLETE") : "-");
                rcol = 0x4ADE80FFu;
            } else if (g_menu.missionFilter == MFILT_GUIDED) {
                int gi = row - 6;
                GuidedEval gev = evaluateGuidedJourney(gi);
                const char* act = (g_guided.active && g_guided.defIndex == gi) ? "* " : "";
                std::snprintf(lbuf, sizeof(lbuf), "%s%s", act, kGuidedJourneys[gi].name);
                std::snprintf(rbuf, sizeof(rbuf), "%s", gev.badge);
                rcol = statusColor(gev.status);
                tcol = 0xFF66B2FFu;
            } else if (g_menu.missionFilter == MFILT_LIVE_FLOW) {
                const FlowEntry& fe = g_flow.flowMissions[row - 6];
                std::snprintf(lbuf, sizeof(lbuf), "Ch.%d  %s  (%s)", fe.chapter, fe.title, fe.kind);
                std::snprintf(rbuf, sizeof(rbuf), fe.isActive ? (fe.selfStart ? "[ACTIVE:AUTO]" : "[ACTIVE:MARKER]") : "[DONE:SAVE]");
                rcol = fe.isActive ? 0x4ADE80FFu : 0x94A3B8FFu;
                tcol = fe.isActive ? 0x4ADE80FFu : 0x64748BFFu;
            } else {
                int idx = g_menu.listIndices[row - 6];
                formatPoiRow(idx, true, lbuf, sizeof(lbuf), rbuf, sizeof(rbuf), &rcol);
                tcol = statusColor(evaluatePoi(idx).status);
            }
        } else if (g_menu.tab == TAB_SAFES) {
            if (row == 0) {
                std::snprintf(lbuf, sizeof(lbuf), "Filter Safes & Vaults");
                std::snprintf(rbuf, sizeof(rbuf), c.safesWithCodeOnly ? "< KNOWN CODES ONLY >" : "< ALL SAFES & VAULTS >");
                rcol = 0xFFD95AFFu;
            } else {
                int idx = g_menu.listIndices[row - 1];
                formatPoiRow(idx, false, lbuf, sizeof(lbuf), rbuf, sizeof(rbuf), &rcol);
                tcol = 0xFFD147FFu;
            }
        } else if (g_menu.tab == TAB_NEARBY) {
            if (row == 0) {
                std::snprintf(lbuf, sizeof(lbuf), "Nearby Category Filter");
                std::snprintf(rbuf, sizeof(rbuf), "< %s >", g_menu.nearbyFilter < 0 ? "ALL CATEGORIES" : kCategories[g_menu.nearbyFilter].name);
                rcol = 0x5DD5F0FFu;
            } else {
                int idx = g_menu.listIndices[row - 1];
                formatPoiRow(idx, true, lbuf, sizeof(lbuf), rbuf, sizeof(rbuf), &rcol);
                tcol = kCategories[g_app.pois[idx].cat].uiColor;
            }
        } else if (g_menu.tab == TAB_SETTINGS) {
            if (row == 0) { std::snprintf(lbuf, sizeof(lbuf), "Safe / Vault Password Trigger"); std::snprintf(rbuf, sizeof(rbuf), "< %s >", safePopupModeName(c.safePopupMode)); rcol = 0xFFD95AFFu; }
            else if (row == 1) { std::snprintf(lbuf, sizeof(lbuf), "Drive-By Discovery Alert ([M] to Mark)"); std::snprintf(rbuf, sizeof(rbuf), "< %s >", discoveryModeName(c.discoveryMode)); rcol = 0x4ADE80FFu; }
            else if (row == 2) { std::snprintf(lbuf, sizeof(lbuf), "Discovery Alert Radius"); std::snprintf(rbuf, sizeof(rbuf), "< %.0f m >", c.discoveryRange); }
            else if (row == 3) { std::snprintf(lbuf, sizeof(lbuf), "Active Journey / Mission HUD"); std::snprintf(rbuf, sizeof(rbuf), c.showHud ? "ON" : "OFF"); }
            else if (row == 4) { std::snprintf(lbuf, sizeof(lbuf), "3D World Beacons"); std::snprintf(rbuf, sizeof(rbuf), "< %s >", beaconModeName(c.beaconMode)); rcol = 0x5DD5F0FFu; }
            else if (row == 5) { std::snprintf(lbuf, sizeof(lbuf), "Auto-Drive Cruise Speed"); std::snprintf(rbuf, sizeof(rbuf), "< %.0f m/s >", c.autoDriveSpeed); }
            else if (row == 6) { std::snprintf(lbuf, sizeof(lbuf), "Auto-Complete on Arrival (<16m)"); std::snprintf(rbuf, sizeof(rbuf), c.autoCompleteOnArrive ? "ON" : "OFF"); }
            else if (row == 7) { std::snprintf(lbuf, sizeof(lbuf), "Restore Recommended Defaults"); std::snprintf(rbuf, sizeof(rbuf), "RESET"); rcol = 0xFFD95AFFu; }
            else if (row == 8) { std::snprintf(lbuf, sizeof(lbuf), "Reset All Completed Progress"); std::snprintf(rbuf, sizeof(rbuf), "CLEAR"); rcol = 0xF87171FFu; }
            else if (row == 9) { std::snprintf(lbuf, sizeof(lbuf), "Hot-Reload All ViceHook Plugins"); std::snprintf(rbuf, sizeof(rbuf), "RELOAD"); rcol = 0xFFD95AFFu; }
            else if (row == 10) { std::snprintf(lbuf, sizeof(lbuf), "Save Settings to JourneyMod.ini"); std::snprintf(rbuf, sizeof(rbuf), "SAVE"); rcol = 0x4ADE80FFu; }
        }
        drawRowItem(rx, ry, rw, rowH, sel, lbuf, rbuf, rcol, tcol);
    }

    char d1[200], d2[200];
    getRowHelp(d1, sizeof(d1), d2, sizeof(d2));
    const float footY = y + h - 0.098f;
    drawRect(rx, footY, rw, 0.062f, 0x0C1220EEu);
    drawRect(rx, footY, 0.0035f, 0.062f, 0x5DD5F0FFu);
    drawText(d1, rx + 0.012f, footY + 0.007f, 0.0145f, 0xF8FAFCFFu, 0);
    drawText(d2, rx + 0.012f, footY + 0.032f, 0.0138f, 0x7DD3FCFFu, 0);

    drawText("Q/E:Tabs | Enter:Start | P:Prep | T:Warp | G:Drive | M:Mark Discovery | PgDn:Next Step | F8:Close",
             x + 0.018f, y + h - 0.027f, 0.0125f, 0x94A3B8FFu, 0);
}

}  // namespace jm
