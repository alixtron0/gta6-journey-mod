#include "types_data.h"
#include "ui_hud.h"
#include "discovery.h"
#include "journey_guide.h"

#include <cmath>
#include <cstdio>

namespace jm {

static bool projectWorldToScreen(float wx, float wy, float wz, float* sx, float* sy) {
    alignas(16) float outX[4] = {};
    alignas(16) float outY[4] = {};
    Vector3 w{wx, wy, wz, 0.0f};
    if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(w, reinterpret_cast<Any>(outX), reinterpret_cast<Any>(outY))) {
        return false;
    }
    if (outX[0] < 0.02f || outX[0] > 0.98f || outY[0] < 0.02f || outY[0] > 0.95f) return false;
    *sx = outX[0];
    *sy = outY[0];
    return true;
}

static void formatSpacedCode(const std::string& raw, char* out, size_t cap) {
    size_t j = 0;
    bool digitsOnly = !raw.empty();
    for (char ch : raw) {
        if (ch < '0' || ch > '9') { digitsOnly = false; break; }
    }
    if (digitsOnly && raw.size() <= 8) {
        for (size_t i = 0; i < raw.size() && j + 3 < cap; ++i) {
            if (i > 0) { out[j++] = ' '; out[j++] = ' '; }
            out[j++] = raw[i];
        }
        out[j] = '\0';
        return;
    }
    std::snprintf(out, cap, "%s", raw.c_str());
}

static void drawActiveMissionHud() {
    if (!g_app.cfg.showHud || g_app.mission.state == MS_IDLE) return;
    int idx = g_app.mission.poiIndex;
    if (idx < 0 || idx >= static_cast<int>(g_app.pois.size())) return;
    const Poi& poi = g_app.pois[idx];

    const bool paused = (g_app.mission.state == MS_PAUSED);
    const float dx = poi.x - g_app.playerPos.x;
    const float dy = poi.y - g_app.playerPos.y;
    const float dist = std::sqrt(dx * dx + dy * dy);
    const char* dir = compassDir(dx, dy);

    const float x = 0.725f, y = 0.032f, w = 0.255f;
    const bool showInlineCode = !poi.code.empty() && (g_app.cfg.safePopupMode != SAFE_POPUP_ENTRY || dist <= 14.0f);
    const float h = showInlineCode ? 0.162f : 0.132f;
    const uint32_t accent = paused ? 0x94A3B8FFu : kCategories[poi.cat].uiColor;

    drawGradient(x, y, w, h, 0x0B101CE8u, 0x111827E0u, 0, 0.008f, 0.0f);
    drawRect(x, y, 0.0045f, h, accent);

    char hdr[96];
    const char* status = paused ? "PAUSED" : (g_app.mission.autoDriving ? "AUTO-DRIVE" : "ACTIVE");
    std::snprintf(hdr, sizeof(hdr), "JOURNEY [%s]  %s", status, kCategories[poi.cat].name);
    drawText(hdr, x + 0.012f, y + 0.009f, 0.0145f, accent, 0);

    char distTxt[32];
    if (dist >= 1000.0f) std::snprintf(distTxt, sizeof(distTxt), "%.2f km %s", dist / 1000.0f, dir);
    else std::snprintf(distTxt, sizeof(distTxt), "%.0f m %s", dist, dir);
    drawText(distTxt, x + w - 0.010f, y + 0.009f, 0.0155f, 0xFFFFFFFFu, 2);

    char title[72];
    std::snprintf(title, sizeof(title), "%.52s", poi.name.c_str());
    drawText(title, x + 0.012f, y + 0.033f, 0.0195f, 0xFFFFFFFFu, 0);

    float nextY = y + 0.062f;
    if (showInlineCode) {
        drawRect(x + 0.012f, nextY, w - 0.024f, 0.028f, 0x3A2A08E0u);
        char codeLine[96];
        std::snprintf(codeLine, sizeof(codeLine), "SAFE / VAULT CODE:  %s", poi.code.c_str());
        drawText(codeLine, x + 0.020f, nextY + 0.005f, 0.0175f, 0xFFD95AFFu, 0);
        nextY += 0.034f;
    }

    char desc[100];
    if (!poi.desc.empty()) std::snprintf(desc, sizeof(desc), "%.78s", poi.desc.c_str());
    else std::snprintf(desc, sizeof(desc), "Category: %s", poi.subType.c_str());
    drawText(desc, x + 0.012f, nextY, 0.0135f, 0xCBD5E1FFu, 0);

    drawText("F8: Menu   F9: Pause/Resume   F10: Go", x + 0.012f, y + h - 0.023f, 0.0125f, 0x94A3B8FFu, 0);
}

static void drawSafePasswordPopup() {
    const int mode = g_app.cfg.safePopupMode;
    if (mode == SAFE_POPUP_OFF) return;
    int idx = g_app.nearestSafeIdx;
    if (idx < 0 || idx >= static_cast<int>(g_app.pois.size())) return;

    bool shouldShow = false;
    if (mode == SAFE_POPUP_ENTRY) {
        shouldShow = g_app.passwordEntryActive;
    } else if (mode == SAFE_POPUP_DOOR) {
        shouldShow = g_app.playerOnFoot && g_app.nearestSafeDist <= 12.0f;
    } else if (mode == SAFE_POPUP_NEARBY) {
        shouldShow = g_app.nearestSafeDist <= 65.0f;
    }
    if (!shouldShow) return;

    const Poi& poi = g_app.pois[idx];
    if (poi.code.empty() && mode == SAFE_POPUP_NEARBY) return;

    // Sleek keypad-companion card at top-center (keeps center keypad clear!)
    const float w = 0.34f, h = 0.118f;
    const float x = 0.5f - w * 0.5f, y = 0.030f;

    drawGradient(x, y, w, h, 0x181205F2u, 0x0B0F1AEAu, 0, 0.012f, 0.0f);
    drawGradient(x, y, w, h, 0xFFD147E0u, 0xFF8C38E0u, 1, 0.012f, 0.0022f);

    drawText(mode == SAFE_POPUP_ENTRY ? "KEYPAD / VAULT ENTRY DETECTED" : "SAFE / VAULT PASSWORD",
             0.5f, y + 0.009f, 0.0135f, 0xFBBF24FFu, 1);

    char codeBuf[96];
    if (!poi.code.empty()) formatSpacedCode(poi.code, codeBuf, sizeof(codeBuf));
    else std::snprintf(codeBuf, sizeof(codeBuf), "DYNAMIC / CHECK CLUE");
    drawText(codeBuf, 0.5f, y + 0.030f, 0.031f, 0xFFFFFFFFu, 1);

    char sub[128];
    std::snprintf(sub, sizeof(sub), "%.52s", poi.name.c_str());
    drawText(sub, 0.5f, y + 0.072f, 0.015f, 0xFDE68AFFu, 1);

    if (!poi.desc.empty()) {
        char clue[120];
        std::snprintf(clue, sizeof(clue), "%.86s", poi.desc.c_str());
        drawText(clue, 0.5f, y + 0.094f, 0.0128f, 0xCBD5E1FFu, 1);
    }
}

static void draw3dWorldBeacons() {
    if (g_app.cfg.beaconMode == BEACON_OFF) return;
    int drawn = 0;

    auto drawBeacon = [&](const Poi& poi, float dist, bool isActive) {
        float sx = 0.0f, sy = 0.0f;
        if (!projectWorldToScreen(poi.x, poi.y, g_app.playerPos.z + 1.5f, &sx, &sy)) return;
        const uint32_t col = isActive ? 0xFFD95AFFu : kCategories[poi.cat].uiColor;
        char tag[112];
        if (!poi.code.empty() && g_app.cfg.safePopupMode != SAFE_POPUP_ENTRY) {
            std::snprintf(tag, sizeof(tag), "%.28s [%s] %.0fm", poi.name.c_str(), poi.code.c_str(), dist);
        } else {
            std::snprintf(tag, sizeof(tag), "%.30s  %.0fm", poi.name.c_str(), dist);
        }
        float tw = getTextWidth(tag, 0.014f);
        if (tw < 0.06f) tw = 0.06f;
        float bw = tw + 0.016f, bh = 0.025f;
        drawRect(sx - bw * 0.5f, sy - bh * 0.5f, bw, bh, 0x0A0E18D8u);
        drawRect(sx - bw * 0.5f, sy - bh * 0.5f, 0.003f, bh, col);
        drawText(tag, sx, sy - 0.008f, 0.014f, isActive ? 0xFFD95AFFu : 0xFFFFFFFFu, 1);
        ++drawn;
    };

    if (g_app.mission.state == MS_ACTIVE && g_app.mission.poiIndex >= 0 &&
        g_app.mission.poiIndex < static_cast<int>(g_app.pois.size())) {
        const Poi& poi = g_app.pois[g_app.mission.poiIndex];
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d <= 450.0f) drawBeacon(poi, d, true);
    }

    if (g_app.cfg.beaconMode != BEACON_ALL_NEARBY || !g_app.cfg.masterEnabled) return;
    for (int i = 0; i < static_cast<int>(g_app.pois.size()) && drawn < 10; ++i) {
        if (g_app.mission.poiIndex == i && g_app.mission.state != MS_IDLE) continue;
        const Poi& poi = g_app.pois[i];
        if (poi.completed && !g_app.cfg.showCompleted) continue;
        if (g_app.cfg.catMode[poi.cat] == MODE_OFF) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d <= 120.0f) drawBeacon(poi, d, false);
    }
}

void drawHudOverlays() {
    if (!g_app.playerValid || !gameInView()) return;
    draw3dWorldBeacons();
    drawDiscoveryAlert();
    drawSafePasswordPopup();
    if (g_guided.active) drawGuidedJourneyHud();
    else drawActiveMissionHud();
}

}  // namespace jm
