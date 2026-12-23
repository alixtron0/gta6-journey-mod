#include "types_data.h"
#include "discovery.h"
#include "story_sync.h"
#include "mission_ctrl.h"

#include <cstdio>
#include <unordered_map>

namespace jm {

DiscoveryAlert g_discovery;
static std::unordered_map<int, uint64_t> g_cooldownUntil;
static ULONGLONG g_lastScanMs = 0;

const char* discoveryModeName(int m) {
    switch (m) {
        case DISC_ALL_HIDDEN: return "ALL HIDDEN (NEVER MISS)";
        case DISC_HIGH_VALUE: return "HIGH VALUE ONLY";
        case DISC_OFF:        return "OFF";
        default:              return "ALL HIDDEN (NEVER MISS)";
    }
}

const char* discoveryModeDesc(int m) {
    switch (m) {
        case DISC_ALL_HIDDEN: return "ALL HIDDEN: Compact pill when passing hidden spots (']' Mark, '[' Skip).";
        case DISC_HIGH_VALUE: return "HIGH VALUE: Compact pill only for Missions, Safes, Cars & Cards (']' Mark, '[' Skip).";
        case DISC_OFF:        return "OFF (Recommended): Zero screen popups — hidden spots still show cleanly on minimap.";
        default:              return "";
    }
}

static bool isEligibleForDiscovery(const Poi& poi, int mode) {
    if (mode == DISC_OFF) return false;
    if (mode == DISC_HIGH_VALUE) {
        if (poi.cat == CAT_SIDE_MISSIONS || poi.cat == CAT_SAFES_VAULTS || poi.cat == CAT_HIDDEN_CARS) return true;
        if (poi.cat == CAT_COLLECTIBLES && poi.subType.find("card") != std::string::npos) return true;
        if (poi.cat == CAT_WEAPONS_GEAR && poi.subType == "Unique Weapon") return true;
        return false;
    }
    return poi.cat != CAT_ACTIVITIES;
}

void discoveryDismissCurrent() {
    if (!g_discovery.active) return;
    if (g_discovery.poiIndex >= 0) {
        g_cooldownUntil[g_discovery.poiIndex] = GetTickCount64() + 600000ull;
    }
    g_discovery = DiscoveryAlert{};
}

void discoveryMarkCurrent() {
    if (!g_discovery.active) return;
    int idx = g_discovery.poiIndex;
    discoveryDismissCurrent();
    if (idx >= 0 && idx < static_cast<int>(g_app.pois.size())) {
        activateMission(idx);
    }
}

void discoveryTick() {
    if (!g_app.playerValid || g_app.cfg.discoveryMode == DISC_OFF) {
        if (g_discovery.active) g_discovery = DiscoveryAlert{};
        return;
    }

    const uint64_t now = GetTickCount64();

    // Expire active alert if timeout reached or player drove far away (> 165m)
    if (g_discovery.active) {
        if (now >= g_discovery.expiresMs || g_discovery.poiIndex < 0 ||
            g_discovery.poiIndex >= static_cast<int>(g_app.pois.size())) {
            discoveryDismissCurrent();
        } else {
            const Poi& p = g_app.pois[g_discovery.poiIndex];
            if (dist2D(g_app.playerPos.x, g_app.playerPos.y, p.x, p.y) > 165.0f ||
                (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == g_discovery.poiIndex)) {
                discoveryDismissCurrent();
            }
        }
        return;
    }

    if (g_app.menuOpen || now - g_lastScanMs < 400) return;
    g_lastScanMs = now;

    int bestIdx = -1;
    float bestScore = 999999.0f;
    const float range = g_app.cfg.discoveryRange;

    for (int i = 0; i < static_cast<int>(g_app.pois.size()); ++i) {
        if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == i) continue;
        const Poi& poi = g_app.pois[i];
        if (!isEligibleForDiscovery(poi, g_app.cfg.discoveryMode)) continue;

        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d > range) continue;

        auto it = g_cooldownUntil.find(i);
        if (it != g_cooldownUntil.end() && now < it->second) continue;

        PoiEval ev = evaluatePoi(i);
        if (ev.status == PS_DONE || ev.status == PS_LOCKED) continue;

        // Prioritize Side Missions, Safes, Hidden Cars, and Cards when multiple are on the same street
        float bonus = 0.0f;
        if (poi.cat == CAT_SIDE_MISSIONS) bonus = -40.0f;
        else if (poi.cat == CAT_SAFES_VAULTS) bonus = -30.0f;
        else if (poi.cat == CAT_HIDDEN_CARS) bonus = -22.0f;
        else if (poi.cat == CAT_COLLECTIBLES) bonus = -18.0f;

        if (d + bonus < bestScore) {
            bestScore = d + bonus;
            bestIdx = i;
        }
    }

    if (bestIdx >= 0) {
        g_discovery.active = true;
        g_discovery.poiIndex = bestIdx;
        g_discovery.shownMs = now;
        g_discovery.expiresMs = now + 6000ull;
    }
}

void drawDiscoveryAlert() {
    if (!g_discovery.active || !g_app.playerValid || !gameInView() || g_app.menuOpen) return;
    int idx = g_discovery.poiIndex;
    if (idx < 0 || idx >= static_cast<int>(g_app.pois.size())) return;

    const Poi& poi = g_app.pois[idx];
    const float dx = poi.x - g_app.playerPos.x;
    const float dy = poi.y - g_app.playerPos.y;
    const float dist = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
    const char* dir = compassDir(dx, dy);
    const uint32_t accent = kCategories[poi.cat].uiColor;

    // Minimal non-intrusive top-left pill
    const float x = 0.018f, y = 0.024f, w = 0.240f, h = 0.056f;
    drawRect(x, y, w, h, 0x090D18C8u);
    drawRect(x, y, 0.0035f, h, accent);

    char line1[88];
    std::snprintf(line1, sizeof(line1), "%.36s  (%.0fm %s)", poi.name.c_str(), dist, dir);
    drawText(line1, x + 0.010f, y + 0.008f, 0.0145f, 0xFFFFFFFFu, 0);
    drawText("] Mark on Map   [ Dismiss", x + 0.010f, y + 0.031f, 0.0122f, accent, 0);
}

}  // namespace jm
