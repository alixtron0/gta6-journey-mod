#include "types_data.h"
#include "esp.h"
#include "journey_guide.h"
#include "story_sync.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <vector>

namespace jm {

struct CachedEnt {
    Entity ent;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int kind = 0;  // 0 vehicle, 1 pickup, 2 object
};

static std::vector<CachedEnt> g_ents;
static ULONGLONG g_lastEntScanMs = 0;
static std::unordered_map<int, float> g_groundZCache;

const char* espModeName(int m) {
    switch (m) {
        case ESP_NEARBY:      return "3D ESP NEARBY (<65m)";
        case ESP_ACTIVE_ONLY: return "3D ESP ACTIVE ONLY";
        case ESP_WIDE:        return "3D ESP WIDE (<120m)";
        case ESP_OFF:         return "OFF";
        default:              return "3D ESP NEARBY (<65m)";
    }
}

const char* espModeDesc(int m) {
    switch (m) {
        case ESP_NEARBY:      return "3D ESP (<65m): Draws 3D wireframe boxes on nearby cars/loot/safes & pillars through walls.";
        case ESP_ACTIVE_ONLY: return "ACTIVE ONLY: Draws 3D wireframe box & vertical pillar only on your tracked destination.";
        case ESP_WIDE:        return "WIDE (<120m): Draws 3D ESP boxes & pillars up to 120m around you.";
        case ESP_OFF:         return "OFF: No 3D boxes or pillars drawn in the world.";
        default:              return "";
    }
}

static bool worldToScreen(float wx, float wy, float wz, float* sx, float* sy) {
    alignas(16) float ox[4] = {}, oy[4] = {};
    if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(Vector3{wx, wy, wz, 0.0f},
            reinterpret_cast<Any>(ox), reinterpret_cast<Any>(oy))) {
        return false;
    }
    if (ox[0] < -0.15f || ox[0] > 1.15f || oy[0] < -0.15f || oy[0] > 1.15f) return false;
    *sx = ox[0];
    *sy = oy[0];
    return true;
}

static void drawEdge(const float a[2], const float b[2], bool okA, bool okB, float width, uint32_t col) {
    if (!okA || !okB) return;
    drawLine(a[0], a[1], b[0], b[1], width, col);
}

static void drawLabelTag(float sx, float sy, const char* title, float dist, float dz, uint32_t col, bool isActive) {
    if (sx < 0.02f || sx > 0.98f || sy < 0.02f || sy > 0.94f) return;
    char buf[96];
    if (dz >= 2.3f) std::snprintf(buf, sizeof(buf), "%.26s  %.0fm  ^ +%.0fm", title, dist, dz);
    else if (dz <= -2.3f) std::snprintf(buf, sizeof(buf), "%.26s  %.0fm  v %.0fm", title, dist, dz);
    else std::snprintf(buf, sizeof(buf), "%.28s  %.0fm", title, dist);

    float tw = getTextWidth(buf, 0.0132f);
    if (tw < 0.055f) tw = 0.055f;
    const float bw = tw + 0.014f, bh = 0.022f;
    drawRect(sx - bw * 0.5f, sy - bh - 0.004f, bw, bh, isActive ? 0x101626E8u : 0x090D18CCu);
    drawRect(sx - bw * 0.5f, sy - bh - 0.004f, 0.003f, bh, col);
    drawText(buf, sx, sy - bh + 0.0005f, 0.0132f, isActive ? 0xFFD95AFFu : 0xF8FAFCFFu, 1);
}

static bool drawEntity3DBox(Entity ent, const char* title, float dist, uint32_t col, bool isActive) {
    if (!ent.valid()) return false;
    Hash model = ENTITY::GET_ENTITY_MODEL(ent);
    alignas(16) Vector3 mn{}, mx{};
    MISC::GET_MODEL_DIMENSIONS(model, reinterpret_cast<Any>(&mn), reinterpret_cast<Any>(&mx));
    if ((mx.x - mn.x) < 0.12f || (mx.x - mn.x) > 18.0f) {
        mn = Vector3{-0.55f, -0.55f, -0.1f, 0.0f};
        mx = Vector3{0.55f, 0.55f, 1.1f, 0.0f};
    }

    const Vector3 localCorners[8] = {
        {mn.x, mn.y, mn.z, 0.0f}, {mx.x, mn.y, mn.z, 0.0f},
        {mx.x, mx.y, mn.z, 0.0f}, {mn.x, mx.y, mn.z, 0.0f},
        {mn.x, mn.y, mx.z, 0.0f}, {mx.x, mn.y, mx.z, 0.0f},
        {mx.x, mx.y, mx.z, 0.0f}, {mn.x, mx.y, mx.z, 0.0f}
    };

    float p[8][2] = {};
    bool ok[8] = {};
    int visCount = 0;
    float topX = 0.0f, topY = 1.0f;
    for (int i = 0; i < 8; ++i) {
        Vector3 w = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ent, localCorners[i]);
        ok[i] = worldToScreen(w.x, w.y, w.z, &p[i][0], &p[i][1]);
        if (ok[i]) {
            ++visCount;
            if (p[i][1] < topY) { topY = p[i][1]; topX = p[i][0]; }
        }
    }
    if (visCount < 3) return false;

    const float lw = isActive ? 0.0022f : 0.0016f;
    const uint32_t lineCol = (col & 0xFFFFFF00u) | (isActive ? 0xF0u : 0xCCu);
    static const int kEdges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4}, {0,4},{1,5},{2,6},{3,7}
    };
    for (const auto& e : kEdges) drawEdge(p[e[0]], p[e[1]], ok[e[0]], ok[e[1]], lw, lineCol);

    Vector3 pos = ENTITY::GET_ENTITY_COORDS(ent, TRUE);
    drawLabelTag(topX, topY, title, dist, pos.z - g_app.playerPos.z, col, isActive);
    return true;
}

static void drawPoi3DPillar(float wx, float wy, float wz, const char* title, float dist, uint32_t col, bool isActive) {
    const float r = isActive ? 0.85f : 0.55f;
    const float h = isActive ? 2.2f : 1.5f;
    const Vector3 pts[8] = {
        {wx, wy - r, wz, 0.0f}, {wx + r, wy, wz, 0.0f}, {wx, wy + r, wz, 0.0f}, {wx - r, wy, wz, 0.0f},
        {wx, wy - r, wz + h, 0.0f}, {wx + r, wy, wz + h, 0.0f}, {wx, wy + r, wz + h, 0.0f}, {wx - r, wy, wz + h, 0.0f}
    };
    float p[8][2] = {};
    bool ok[8] = {};
    int vis = 0;
    for (int i = 0; i < 8; ++i) {
        ok[i] = worldToScreen(pts[i].x, pts[i].y, pts[i].z, &p[i][0], &p[i][1]);
        if (ok[i]) ++vis;
    }
    float cBot[2] = {}, cTop[2] = {};
    bool okBot = worldToScreen(wx, wy, wz, &cBot[0], &cBot[1]);
    bool okTop = worldToScreen(wx, wy, wz + (isActive ? 6.5f : 3.2f), &cTop[0], &cTop[1]);
    if (vis < 2 && !okBot && !okTop) return;

    const float lw = isActive ? 0.0022f : 0.0015f;
    const uint32_t boxCol = (col & 0xFFFFFF00u) | (isActive ? 0xEEu : 0xC4u);
    static const int kEdges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4}, {0,4},{1,5},{2,6},{3,7}
    };
    for (const auto& e : kEdges) drawEdge(p[e[0]], p[e[1]], ok[e[0]], ok[e[1]], lw, boxCol);

    // Vertical locator beam through walls/roofs
    if (okBot && okTop) drawLine(cBot[0], cBot[1], cTop[0], cTop[1], lw * 0.85f, (col & 0xFFFFFF00u) | 0x88u);

    float lblX = okTop ? cTop[0] : cBot[0];
    float lblY = okTop ? cTop[1] : cBot[1];
    drawLabelTag(lblX, lblY, title, dist, wz - g_app.playerPos.z, col, isActive);
}

static float resolveGroundZ(int poiIdx, float wx, float wy) {
    auto it = g_groundZCache.find(poiIdx);
    if (it != g_groundZCache.end()) return it->second;
    alignas(16) float oz[4] = {}, on[4] = {};
    float probeZ = g_app.playerPos.z + 35.0f;
    if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{wx, wy, probeZ, 0.0f},
            reinterpret_cast<Any>(oz), reinterpret_cast<Any>(on)) &&
        oz[0] > -40.0f && oz[0] < 1200.0f) {
        g_groundZCache[poiIdx] = oz[0];
        return oz[0];
    }
    return g_app.playerPos.z;
}

static void refreshEntityCache() {
    ULONGLONG now = GetTickCount64();
    if (now - g_lastEntScanMs < 350) return;
    g_lastEntScanMs = now;
    g_ents.clear();

    static Entity buf[192];
    auto addPool = [&](int pool, int kind, float maxR) {
        int n = worldGetAll(pool, buf, 192);
        if (n > 192) n = 192;
        for (int i = 0; i < n; ++i) {
            if (!buf[i].valid()) continue;
            Vector3 c = ENTITY::GET_ENTITY_COORDS(buf[i], TRUE);
            if (c.x == 0.0f && c.y == 0.0f) continue;
            if (dist2D(g_app.playerPos.x, g_app.playerPos.y, c.x, c.y) <= maxR) {
                g_ents.push_back({buf[i], c.x, c.y, c.z, kind});
            }
        }
    };
    addPool(VH_WORLD_VEHICLES, 0, 95.0f);
    addPool(VH_WORLD_PICKUPS, 1, 75.0f);
    addPool(VH_WORLD_OBJECTS, 2, 55.0f);
}

static Entity findMatchingEntity(const Poi& poi) {
    float bestD = (poi.cat == CAT_HIDDEN_CARS) ? 10.0f : 4.5f;
    Entity best{};
    for (const auto& ce : g_ents) {
        if (poi.cat == CAT_HIDDEN_CARS && ce.kind != 0) continue;
        if (poi.cat != CAT_HIDDEN_CARS && ce.kind == 0) continue;
        float d = dist2D(poi.x, poi.y, ce.x, ce.y);
        if (d < bestD) { bestD = d; best = ce.ent; }
    }
    return best;
}

void espDrawAll() {
    const int mode = g_app.cfg.beaconMode;
    if (mode == ESP_OFF || !g_app.playerValid || !gameInView()) return;
    refreshEntityCache();

    // 1. Active Guided Journey step (always drawn up to 450m)
    if (g_guided.active && g_guided.stepIndex < static_cast<int>(g_guided.steps.size())) {
        const auto& st = g_guided.steps[g_guided.stepIndex];
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, st.x, st.y);
        if (d <= 450.0f) {
            float gz = resolveGroundZ(-1000 - g_guided.stepIndex, st.x, st.y);
            drawPoi3DPillar(st.x, st.y, gz, st.title.c_str(), d, 0xFFD95AFFu, true);
        }
    }

    // 2. Active single target (always drawn up to 450m)
    if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex >= 0 &&
        g_app.mission.poiIndex < static_cast<int>(g_app.pois.size())) {
        const Poi& poi = g_app.pois[g_app.mission.poiIndex];
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d <= 450.0f) {
            Entity ent = findMatchingEntity(poi);
            if (!ent.valid() || !drawEntity3DBox(ent, poi.name.c_str(), d, 0xFFD95AFFu, true)) {
                float gz = resolveGroundZ(g_app.mission.poiIndex, poi.x, poi.y);
                drawPoi3DPillar(poi.x, poi.y, gz, poi.name.c_str(), d, 0xFFD95AFFu, true);
            }
        }
    }

    if (mode == ESP_ACTIVE_ONLY || !g_app.cfg.masterEnabled) return;

    const float maxR = (mode == ESP_WIDE) ? 120.0f : 65.0f;
    const int maxItems = (mode == ESP_WIDE) ? 14 : 8;

    struct Cand { int idx; float dist; };
    std::vector<Cand> cands;
    for (int i = 0; i < static_cast<int>(g_app.pois.size()); ++i) {
        if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == i) continue;
        const Poi& poi = g_app.pois[i];
        if (g_app.cfg.catMode[poi.cat] == MODE_OFF) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d > maxR) continue;
        PoiEval ev = evaluatePoi(i);
        if (ev.status == PS_DONE || ev.status == PS_LOCKED) continue;
        cands.push_back({i, d});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.dist < b.dist; });

    for (int k = 0; k < static_cast<int>(cands.size()) && k < maxItems; ++k) {
        const int idx = cands[k].idx;
        const Poi& poi = g_app.pois[idx];
        const uint32_t col = kCategories[poi.cat].uiColor;
        Entity ent = findMatchingEntity(poi);
        if (!ent.valid() || !drawEntity3DBox(ent, poi.name.c_str(), cands[k].dist, col, false)) {
            float gz = resolveGroundZ(idx, poi.x, poi.y);
            drawPoi3DPillar(poi.x, poi.y, gz, poi.name.c_str(), cands[k].dist, col, false);
        }
    }

    // 3. Also box live spawned world pickups within 40m
    if (g_app.cfg.liveEntityRadar) {
        int pDrawn = 0;
        for (const auto& ce : g_ents) {
            if (ce.kind != 1 || pDrawn >= 5) continue;
            float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, ce.x, ce.y);
            if (d <= 40.0f && drawEntity3DBox(ce.ent, "World Pickup", d, 0x4ADE80FFu, false)) ++pDrawn;
        }
    }
}

}  // namespace jm
