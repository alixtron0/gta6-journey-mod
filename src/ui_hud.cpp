#include "types_data.h"
#include "ui_hud.h"
#include "discovery.h"
#include "journey_guide.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace jm {

static std::string g_toastText;
static uint32_t g_toastAccent = 0x5DD5F0FFu;
static uint64_t g_toastUntilMs = 0;

void jmToast(const char* text, uint32_t accent, uint64_t durationMs) {
    if (!text || !text[0] || !g_app.cfg.showToasts) return;
    g_toastText = text;
    g_toastAccent = accent;
    g_toastUntilMs = GetTickCount64() + durationMs;
}

static void drawInlineToast() {
    if (g_toastText.empty() || !g_app.cfg.showToasts) return;
    const uint64_t now = GetTickCount64();
    if (now >= g_toastUntilMs) { g_toastText.clear(); return; }

    float tw = getTextWidth(g_toastText.c_str(), 0.014f);
    if (tw < 0.12f) tw = 0.12f;
    if (tw > 0.34f) tw = 0.34f;
    const float w = tw + 0.024f, h = 0.034f;
    const float x = 0.982f - w, y = 0.926f;
    drawRect(x, y, w, h, 0x090D18D4u);
    drawRect(x, y, 0.0035f, h, g_toastAccent);
    drawText(g_toastText.c_str(), x + 0.011f, y + 0.008f, 0.014f, 0xF1F5F9FFu, 0);
}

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

    const float x = 0.760f, y = 0.024f, w = 0.222f;
    const bool showInlineCode = !poi.code.empty() && (g_app.cfg.safePopupMode != SAFE_POPUP_ENTRY || dist <= 14.0f);
    const float h = showInlineCode ? 0.082f : 0.056f;
    const uint32_t accent = paused ? 0x94A3B8FFu : kCategories[poi.cat].uiColor;

    drawRect(x, y, w, h, 0x090D18C8u);
    drawRect(x, y, 0.0035f, h, accent);

    char hdr[64];
    const char* status = paused ? "PAUSED" : (g_app.mission.autoDriving ? "AUTO-DRIVE" : kCategories[poi.cat].name);
    std::snprintf(hdr, sizeof(hdr), "%s", status);
    drawText(hdr, x + 0.010f, y + 0.006f, 0.0125f, accent, 0);

    char distTxt[32];
    if (dist >= 1000.0f) std::snprintf(distTxt, sizeof(distTxt), "%.1f km %s", dist / 1000.0f, dir);
    else std::snprintf(distTxt, sizeof(distTxt), "%.0f m %s", dist, dir);
    drawText(distTxt, x + w - 0.009f, y + 0.006f, 0.0135f, 0xFFFFFFFFu, 2);

    char title[64];
    std::snprintf(title, sizeof(title), "%.36s", poi.name.c_str());
    drawText(title, x + 0.010f, y + 0.026f, 0.016f, 0xFFFFFFFFu, 0);

    if (showInlineCode) {
        char codeLine[64];
        std::snprintf(codeLine, sizeof(codeLine), "CODE: %s", poi.code.c_str());
        drawText(codeLine, x + 0.010f, y + 0.052f, 0.0155f, 0xFFD95AFFu, 0);
    }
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

    // Compact gold code pill at top-center (Esc dismisses)
    const float w = 0.25f, h = 0.082f;
    const float x = 0.5f - w * 0.5f, y = 0.024f;

    drawRect(x, y, w, h, 0x101218DCu);
    drawRect(x, y, w, 0.003f, 0xFFD147FFu);

    char codeBuf[96];
    if (!poi.code.empty()) formatSpacedCode(poi.code, codeBuf, sizeof(codeBuf));
    else std::snprintf(codeBuf, sizeof(codeBuf), "DYNAMIC / CHECK CLUE");
    drawText(codeBuf, 0.5f, y + 0.012f, 0.028f, 0xFFD95AFFu, 1);

    char sub[96];
    std::snprintf(sub, sizeof(sub), "%.44s  (Esc: Hide)", poi.name.c_str());
    drawText(sub, 0.5f, y + 0.052f, 0.013f, 0xE2E8F0FFu, 1);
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
    drawInlineToast();
}

}  // namespace jm
