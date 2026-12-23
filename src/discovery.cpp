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
        case DISC_ALL_HIDDEN: return "ALL HIDDEN: Alerts when passing hidden cars, cards, safes, loot & missions ([M] to mark).";
        case DISC_HIGH_VALUE: return "HIGH VALUE: Alerts only for Side Missions, Safes, Hidden Cars, Cards & Unique Weapons.";
        case DISC_OFF:        return "OFF: No drive-by discovery toast alerts (minimap icons still remain active).";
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
        g_cooldownUntil[g_discovery.poiIndex] = GetTickCount64() + 180000ull;
    }
    g_discovery = DiscoveryAlert{};
}

void discoveryMarkCurrent() {
    if (!g_discovery.active) return;
    int idx = g_discovery.poiIndex;
    discoveryDismissCurrent();
    if (idx >= 0 && idx < static_cast<int>(g_app.pois.size())) {
        activateMission(idx);
        char msg[160];
        std::snprintf(msg, sizeof(msg), "Marked on Map: %s", g_app.pois[idx].name.c_str());
        showNotification(msg);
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
        g_discovery.expiresMs = now + 11500ull;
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

    // Positioned cleanly top-left so it never overlaps minimap (bottom-left) or active mission HUD (top-right)
    const float x = 0.020f, y = 0.032f, w = 0.285f, h = 0.132f;
    drawGradient(x, y, w, h, 0x0A0F1CEEu, 0x10182AE6u, 0, 0.010f, 0.0f);
    drawRect(x, y, 0.0045f, h, accent);

    // Remaining time bar along top
    uint64_t now = GetTickCount64();
    float frac = (g_discovery.expiresMs > now)
                 ? static_cast<float>(g_discovery.expiresMs - now) / 11500.0f
                 : 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    drawRect(x + 0.005f, y, (w - 0.005f) * frac, 0.003f, accent);

    char hdr[96];
    std::snprintf(hdr, sizeof(hdr), "NEARBY %s", kCategories[poi.cat].name);
    drawText(hdr, x + 0.013f, y + 0.010f, 0.014f, accent, 0);

    char distStr[32];
    std::snprintf(distStr, sizeof(distStr), "%.0f m %s", dist, dir);
    drawText(distStr, x + w - 0.010f, y + 0.010f, 0.015f, 0xFFFFFFFFu, 2);

    char title[72];
    std::snprintf(title, sizeof(title), "%.46s", poi.name.c_str());
    drawText(title, x + 0.013f, y + 0.033f, 0.0185f, 0xFFFFFFFFu, 0);

    char clue[110];
    if (!poi.desc.empty()) std::snprintf(clue, sizeof(clue), "%.74s", poi.desc.c_str());
    else std::snprintf(clue, sizeof(clue), "Type: %s — check nearby interior/street!", poi.subType.c_str());
    drawText(clue, x + 0.013f, y + 0.062f, 0.0132f, 0xCBD5E1FFu, 0);

    // Action button pill
    drawRect(x + 0.013f, y + h - 0.036f, 0.165f, 0.026f, 0x1D4ED8E0u);
    drawText("[M] MARK ON MAP", x + 0.095f, y + h - 0.032f, 0.0138f, 0xFFFFFFFFu, 1);
    drawRect(x + 0.186f, y + h - 0.036f, 0.088f, 0.026f, 0x1E293BE0u);
    drawText("[N] SKIP", x + 0.230f, y + h - 0.032f, 0.0135f, 0x94A3B8FFu, 1);
}

}  // namespace jm
