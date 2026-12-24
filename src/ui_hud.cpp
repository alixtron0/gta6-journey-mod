#include "types_data.h"
#include "ui_hud.h"
#include "discovery.h"
#include "journey_guide.h"
#include "esp.h"
#include "live_code.h"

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

    // Priority 1: Real live code captured directly from GTA VI engine native 0x0D3B02C0A1B2C9A8
    LiveSafeCode live{};
    if (liveCodeGet(&live)) {
        const float w = 0.27f, h = 0.088f;
        const float x = 0.5f - w * 0.5f, y = 0.024f;
        drawRect(x, y, w, h, 0x0A1412E6u);
        drawRect(x, y, w, 0.0035f, 0x4ADE80FFu);
        drawText("LIVE GAME CODE (ENGINE)", 0.5f, y + 0.008f, 0.0125f, 0x4ADE80FFu, 1);
        drawText(live.formatted, 0.5f, y + 0.025f, 0.030f, 0xFFFFFFFFu, 1);
        drawText("Direct from GTA VI keypad  (Esc: Hide)", 0.5f, y + 0.064f, 0.012f, 0x94A3B8FFu, 1);
        return;
    }

    // Priority 2: Database hint only when directly at a known static safe (<9m)
    int idx = g_app.nearestSafeIdx;
    if (idx < 0 || idx >= static_cast<int>(g_app.pois.size())) return;
    const Poi& poi = g_app.pois[idx];
    if (poi.code.empty()) return;

    bool shouldShow = false;
    if (mode == SAFE_POPUP_ENTRY) shouldShow = g_app.passwordEntryActive && g_app.nearestSafeDist <= 9.0f;
    else if (mode == SAFE_POPUP_DOOR) shouldShow = g_app.playerOnFoot && g_app.nearestSafeDist <= 9.0f;
    else if (mode == SAFE_POPUP_NEARBY) shouldShow = g_app.nearestSafeDist <= 45.0f;
    if (!shouldShow) return;

    const float w = 0.26f, h = 0.084f;
    const float x = 0.5f - w * 0.5f, y = 0.024f;
    drawRect(x, y, w, h, 0x101218DCu);
    drawRect(x, y, w, 0.003f, 0xFFD147FFu);
    char codeBuf[96];
    formatSpacedCode(poi.code, codeBuf, sizeof(codeBuf));
    drawText("DB SAFE HINT", 0.5f, y + 0.007f, 0.0115f, 0xFBBF24FFu, 1);
    drawText(codeBuf, 0.5f, y + 0.023f, 0.028f, 0xFFD95AFFu, 1);
    char sub[96];
    std::snprintf(sub, sizeof(sub), "%.40s  (Esc: Hide)", poi.name.c_str());
    drawText(sub, 0.5f, y + 0.059f, 0.012f, 0xE2E8F0FFu, 1);
}

void drawHudOverlays() {
    if (!g_app.playerValid || !gameInView()) return;
    espDrawAll();
    drawDiscoveryAlert();
    drawSafePasswordPopup();
    if (g_guided.active) drawGuidedJourneyHud();
    else drawActiveMissionHud();
    drawInlineToast();
}

}  // namespace jm
