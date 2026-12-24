#include "types_data.h"
#include "esp.h"
#include "journey_guide.h"
#include "story_sync.h"
#include "veh_models.h"
#include "loot_props.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace jm {

struct CachedEnt {
    Entity ent;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int kind = 0;  // 0 vehicle, 1 pickup, 2 verified loot/mission object
    uint32_t modelHash = 0;
    bool isMission = false;
    const LootPropInfo* propInfo = nullptr;
};

static std::vector<CachedEnt> g_ents;
static ULONGLONG g_lastEntScanMs = 0;
static std::unordered_map<int, float> g_groundZCache;

const char* espModeName(int m) {
    switch (m) {
        case ESP_NEARBY:      return "SMART 3D ESP (REAL OBJECTS)";
        case ESP_ACTIVE_ONLY: return "ACTIVE TARGET ONLY";
        case ESP_WIDE:        return "ALL NEARBY POIs (<85m)";
        case ESP_OFF:         return "OFF";
        default:              return "SMART 3D ESP (REAL OBJECTS)";
    }
}

const char* espModeDesc(int m) {
    switch (m) {
        case ESP_NEARBY:      return "SMART: 3D boxes ONLY on real parked hidden cars, live pickups & your Active Target.";
        case ESP_ACTIVE_ONLY: return "ACTIVE ONLY: Shows a clean 3D diamond beacon only on your active tracked target.";
        case ESP_WIDE:        return "ALL NEARBY: Adds compact 3D pinpoints for nearby database POIs (<85m).";
        case ESP_OFF:         return "OFF: No 3D overlays drawn in the world.";
        default:              return "";
    }
}

static bool worldToScreen(float wx, float wy, float wz, float* sx, float* sy) {
    alignas(16) float ox[4] = {}, oy[4] = {};
    if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(Vector3{wx, wy, wz, 0.0f},
            reinterpret_cast<Any>(ox), reinterpret_cast<Any>(oy))) {
        return false;
    }
    if (ox[0] < -0.10f || ox[0] > 1.10f || oy[0] < -0.10f || oy[0] > 1.10f) return false;
    *sx = ox[0];
    *sy = oy[0];
    return true;
}

static void drawEdge(const float a[2], const float b[2], bool okA, bool okB, float width, uint32_t col) {
    if (!okA || !okB) return;
    drawLine(a[0], a[1], b[0], b[1], width, col);
}

static void drawLabelTag(float sx, float sy, const char* title, float dist, float dz, uint32_t col, bool isActive, const char* clue = nullptr) {
    if (sx < 0.02f || sx > 0.98f || sy < 0.02f || sy > 0.94f) return;
    char buf[96];
    if (dz >= 2.5f) std::snprintf(buf, sizeof(buf), "%.26s  %.0fm  ^ +%.0fm", title, dist, dz);
    else if (dz <= -2.5f) std::snprintf(buf, sizeof(buf), "%.26s  %.0fm  v %.0fm", title, dist, dz);
    else std::snprintf(buf, sizeof(buf), "%.28s  %.0fm", title, dist);

    const bool hasClue = (clue && clue[0] && dist <= 28.0f);
    char clueBuf[72];
    if (hasClue) std::snprintf(clueBuf, sizeof(clueBuf), "%.44s", clue);

    float tw = getTextWidth(buf, 0.013f);
    if (hasClue) {
        float cw = getTextWidth(clueBuf, 0.0112f);
        if (cw > tw) tw = cw;
    }
    if (tw < 0.055f) tw = 0.055f;
    const float bw = tw + 0.014f;
    const float bh = hasClue ? 0.036f : 0.021f;
    drawRect(sx - bw * 0.5f, sy - bh - 0.004f, bw, bh, isActive ? 0x101626E8u : 0x090D18D4u);
    drawRect(sx - bw * 0.5f, sy - bh - 0.004f, 0.003f, bh, col);
    drawText(buf, sx, sy - bh + 0.0005f, 0.013f, isActive ? 0xFFD95AFFu : 0xF8FAFCFFu, 1);
    if (hasClue) {
        drawText(clueBuf, sx, sy - bh + 0.0175f, 0.0112f, 0x94A3B8FFu, 1);
    }
}

static bool drawEntity3DBox(Entity ent, const char* title, float dist, uint32_t col, bool isActive, bool isVehicle) {
    if (!ent.valid()) return false;
    if (ENTITY::IS_ENTITY_ATTACHED(ent)) return false;

    Hash model = ENTITY::GET_ENTITY_MODEL(ent);
    const VehModelInfo* vinfo = isVehicle ? lookupVehModel(static_cast<uint32_t>(model)) : nullptr;
    alignas(16) Vector3 mn{}, mx{};
    MISC::GET_MODEL_DIMENSIONS(model, reinterpret_cast<Any>(&mn), reinterpret_cast<Any>(&mx));
    const float sxLen = mx.x - mn.x, syLen = mx.y - mn.y, szLen = mx.z - mn.z;
    if (sxLen < 0.25f || sxLen > 9.0f || syLen < 0.25f || syLen > 12.0f || szLen < 0.15f || szLen > 6.0f) {
        if (isVehicle) {
            const bool bike = vinfo && vinfo->isBike;
            mn = bike ? Vector3{-0.42f, -1.05f, -0.25f, 0.0f} : Vector3{-0.95f, -2.15f, -0.35f, 0.0f};
            mx = bike ? Vector3{0.42f, 1.05f, 0.95f, 0.0f} : Vector3{0.95f, 2.15f, 1.25f, 0.0f};
        } else {
            mn = Vector3{-0.30f, -0.30f, -0.05f, 0.0f};
            mx = Vector3{0.30f, 0.30f, 0.55f, 0.0f};
        }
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
    if (visCount < 4) return false;

    const float lw = isActive ? 0.0020f : 0.0014f;
    const uint32_t lineCol = (col & 0xFFFFFF00u) | (isActive ? 0xEEu : 0xCCu);
    static const int kEdges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4}, {0,4},{1,5},{2,6},{3,7}
    };
    for (const auto& e : kEdges) drawEdge(p[e[0]], p[e[1]], ok[e[0]], ok[e[1]], lw, lineCol);

    Vector3 pos = ENTITY::GET_ENTITY_COORDS(ent, TRUE);
    drawLabelTag(topX, topY, title, dist, pos.z - g_app.playerPos.z, col, isActive);
    return true;
}

// Clean compact floating 3D diamond pinpoint (no giant cage blocking the view)
static void drawClean3DPin(float wx, float wy, float wz, const char* title, float dist, uint32_t col, bool isActive, const char* clue = nullptr) {
    const float r = isActive ? 0.35f : 0.22f;
    const float zMid = wz + (isActive ? 1.5f : 1.05f);
    float top[2] = {}, bot[2] = {}, l[2] = {}, ri[2] = {};
    bool okT = worldToScreen(wx, wy, zMid + r * 1.4f, &top[0], &top[1]);
    bool okB = worldToScreen(wx, wy, zMid - r * 1.4f, &bot[0], &bot[1]);
    bool okL = worldToScreen(wx - r, wy, zMid, &l[0], &l[1]);
    bool okR = worldToScreen(wx + r, wy, zMid, &ri[0], &ri[1]);
    if (!okT && !okB) return;

    const float lw = isActive ? 0.0020f : 0.0015f;
    const uint32_t c = (col & 0xFFFFFF00u) | (isActive ? 0xF0u : 0xD4u);
    drawEdge(top, l, okT, okL, lw, c);
    drawEdge(top, ri, okT, okR, lw, c);
    drawEdge(bot, l, okB, okL, lw, c);
    drawEdge(bot, ri, okB, okR, lw, c);
    drawLabelTag(okT ? top[0] : bot[0], okT ? top[1] : bot[1], title, dist, wz - g_app.playerPos.z, col, isActive, clue);
}

static float resolveGroundZ(float wx, float wy, float dist2d) {
    // Probe just above player head (+1.6m) when close so indoors it hits the room floor, NEVER the roof above!
    const float probeOffset = (dist2d <= 35.0f) ? 1.6f : 15.0f;
    alignas(16) float oz[4] = {}, on[4] = {};
    if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{wx, wy, g_app.playerPos.z + probeOffset, 0.0f},
            reinterpret_cast<Any>(oz), reinterpret_cast<Any>(on)) &&
        oz[0] > -40.0f && oz[0] < 1200.0f) {
        if (dist2d <= 25.0f && std::fabs(oz[0] - g_app.playerPos.z) > 4.0f) return g_app.playerPos.z;
        return oz[0];
    }
    return g_app.playerPos.z;
}

static void refreshEntityCache() {
    ULONGLONG now = GetTickCount64();
    if (now - g_lastEntScanMs < 350) return;
    g_lastEntScanMs = now;
    g_ents.clear();

    Ped me = PLAYER::PLAYER_PED_ID();
    Vehicle myVeh = me.valid() ? PED::GET_VEHICLE_PED_IS_USING(me, FALSE) : Vehicle{};

    static Entity vBuf[512];
    int nV = worldGetAll(VH_WORLD_VEHICLES, vBuf, 512);
    if (nV > 512) nV = 512;
    for (int i = 0; i < nV; ++i) {
        if (!vBuf[i].valid() || (myVeh.valid() && vBuf[i] == myVeh)) continue;
        if (ENTITY::IS_ENTITY_ATTACHED(vBuf[i])) continue;
        Vector3 c = ENTITY::GET_ENTITY_COORDS(vBuf[i], TRUE);
        if (c.x == 0.0f && c.y == 0.0f) continue;
        if (dist2D(g_app.playerPos.x, g_app.playerPos.y, c.x, c.y) <= 85.0f) {
            g_ents.push_back({vBuf[i], c.x, c.y, c.z, 0, static_cast<uint32_t>(ENTITY::GET_ENTITY_MODEL(vBuf[i])),
                              ENTITY::IS_ENTITY_A_MISSION_ENTITY(vBuf[i]) != 0, nullptr});
        }
    }

    int nP = worldGetAll(VH_WORLD_PICKUPS, vBuf, 512);
    if (nP > 512) nP = 512;
    for (int i = 0; i < nP; ++i) {
        if (!vBuf[i].valid() || ENTITY::IS_ENTITY_ATTACHED(vBuf[i])) continue;
        Vector3 c = ENTITY::GET_ENTITY_COORDS(vBuf[i], TRUE);
        if (c.x == 0.0f && c.y == 0.0f) continue;
        if (dist2D(g_app.playerPos.x, g_app.playerPos.y, c.x, c.y) <= 65.0f) {
            g_ents.push_back({vBuf[i], c.x, c.y, c.z, 1, 0, true, nullptr});
        }
    }

    // Large 4096 buffer so dense interiors/motels never clip out loot boxes, safes & cards!
    static Entity oBuf[4096];
    int nO = worldGetAll(VH_WORLD_OBJECTS, oBuf, 4096);
    if (nO > 4096) nO = 4096;
    for (int i = 0; i < nO; ++i) {
        if (!oBuf[i].valid()) continue;
        const uint32_t mh = static_cast<uint32_t>(ENTITY::GET_ENTITY_MODEL(oBuf[i]));
        const LootPropInfo* lp = lookupLootProp(mh);
        const bool isMis = ENTITY::IS_ENTITY_A_MISSION_ENTITY(oBuf[i]) != 0;
        if (!lp && !isMis) continue;
        if (ENTITY::IS_ENTITY_ATTACHED(oBuf[i])) continue;
        Vector3 c = ENTITY::GET_ENTITY_COORDS(oBuf[i], TRUE);
        if (c.x == 0.0f && c.y == 0.0f) continue;
        if (dist2D(g_app.playerPos.x, g_app.playerPos.y, c.x, c.y) > 55.0f) continue;
        alignas(16) Vector3 mn{}, mx{};
        MISC::GET_MODEL_DIMENSIONS(mh, reinterpret_cast<Any>(&mn), reinterpret_cast<Any>(&mx));
        if ((mx.x - mn.x) > 3.2f || (mx.y - mn.y) > 3.2f || (mx.z - mn.z) > 3.2f) continue;
        g_ents.push_back({oBuf[i], c.x, c.y, c.z, 2, mh, isMis, lp});
    }
}

static bool modelNameMatchesPoi(const char* modelName, const std::string& poiName) {
    if (!modelName || !modelName[0]) return false;
    std::string loPoi;
    loPoi.reserve(poiName.size());
    for (char c : poiName) loPoi.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    // Strip trailing digits/variant letters (e.g. "zombieb" -> "zombie", "dubsta2" -> "dubsta")
    std::string base = modelName;
    while (base.size() > 4 && std::isdigit(static_cast<unsigned char>(base.back()))) base.pop_back();
    if (loPoi.find(base) != std::string::npos) return true;
    if (base.size() >= 5 && loPoi.find(base.substr(0, base.size() - 1)) != std::string::npos) return true;
    return false;
}

static Entity findMatchingEntity(const Poi& poi) {
    const int wantKind = (poi.cat == CAT_HIDDEN_CARS) ? 0 : 1;
    float bestD = (wantKind == 0) ? 9.0f : 6.0f;
    Entity best{};
    for (const auto& ce : g_ents) {
        if (ce.kind != wantKind) continue;
        float d = dist2D(poi.x, poi.y, ce.x, ce.y);
        if (d >= bestD) continue;
        if (wantKind == 0) {
            // Verify live vehicle model actually matches the POI name — never label a random traffic van as a bike!
            const VehModelInfo* vi = lookupVehModel(static_cast<uint32_t>(ENTITY::GET_ENTITY_MODEL(ce.ent)));
            if (!vi || !modelNameMatchesPoi(vi->name, poi.name)) continue;
        }
        bestD = d;
        best = ce.ent;
    }
    return best;
}

void espDrawAll() {
    const int mode = g_app.cfg.beaconMode;
    if (mode == ESP_OFF || !g_app.playerValid || !gameInView()) return;
    refreshEntityCache();

    // 1. Active Guided Journey step (clean 3D diamond pinpoint)
    if (g_guided.active && g_guided.stepIndex < static_cast<int>(g_guided.steps.size())) {
        const auto& st = g_guided.steps[g_guided.stepIndex];
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, st.x, st.y);
        if (d <= 450.0f) {
            float gz = resolveGroundZ(st.x, st.y, d);
            drawClean3DPin(st.x, st.y, gz, st.title.c_str(), d, 0xFFD95AFFu, true);
        }
    }

    // 2. Active single target (real 3D box if vehicle/pickup, else clean 3D pinpoint)
    if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex >= 0 &&
        g_app.mission.poiIndex < static_cast<int>(g_app.pois.size())) {
        const Poi& poi = g_app.pois[g_app.mission.poiIndex];
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d <= 450.0f) {
            Entity ent = findMatchingEntity(poi);
            if (!ent.valid() || !drawEntity3DBox(ent, poi.name.c_str(), d, 0xFFD95AFFu, true, poi.cat == CAT_HIDDEN_CARS)) {
                float gz = resolveGroundZ(poi.x, poi.y, d);
                drawClean3DPin(poi.x, poi.y, gz, poi.name.c_str(), d, 0xFFD95AFFu, true,
                               poi.desc.empty() ? nullptr : poi.desc.c_str());
            }
        }
    }

    if (mode == ESP_ACTIVE_ONLY || !g_app.cfg.masterEnabled) return;

    // 3. Real 3D wireframe boxes ONLY on live verified vehicles & live world pickups (ZERO fake traffic matches!)
    int boxed = 0;
    for (const auto& ce : g_ents) {
        if (ce.kind != 0 || boxed >= 6) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, ce.x, ce.y);
        if (d > 65.0f) continue;
        Hash mh = ENTITY::GET_ENTITY_MODEL(ce.ent);
        const VehModelInfo* vi = lookupVehModel(static_cast<uint32_t>(mh));
        bool isMissionVeh = ENTITY::IS_ENTITY_A_MISSION_ENTITY(ce.ent) != 0;

        // Check if this exact live vehicle model matches a nearby Hidden Car POI
        const char* label = nullptr;
        if (vi && g_app.cfg.catMode[CAT_HIDDEN_CARS] != MODE_OFF) {
            for (const auto& poi : g_app.pois) {
                if (poi.cat != CAT_HIDDEN_CARS) continue;
                if (dist2D(poi.x, poi.y, ce.x, ce.y) <= 12.0f && modelNameMatchesPoi(vi->name, poi.name)) {
                    label = poi.name.c_str();
                    break;
                }
            }
        }
        char liveLbl[64];
        if (!label && isMissionVeh && vi) {
            std::snprintf(liveLbl, sizeof(liveLbl), "Special: %s", vi->name);
            label = liveLbl;
        }
        if (label && drawEntity3DBox(ce.ent, label, d, 0x5DD5F0FFu, false, true)) ++boxed;
    }

    if (g_app.cfg.liveEntityRadar) {
        int pDrawn = 0;
        for (const auto& ce : g_ents) {
            if (ce.kind == 1 && pDrawn < 6) {
                float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, ce.x, ce.y);
                if (d <= 55.0f && drawEntity3DBox(ce.ent, "Pickup / Loot", d, 0x4ADE80FFu, false, false)) ++pDrawn;
            }
        }
    }

    // 4. Real 3D wireframe boxes on actual spawned Loot Boxes, Safes, Keypads, Collectibles & Script Loot Objects!
    std::vector<int> alreadyBoxedPoi;
    int objBoxed = 0;
    for (const auto& ce : g_ents) {
        if (ce.kind != 2 || objBoxed >= 10) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, ce.x, ce.y);
        if (d > 50.0f) continue;

        const char* label = nullptr;
        uint32_t col = 0xFFE066FFu;
        if (ce.propInfo) {
            label = ce.propInfo->label;
            if (ce.propInfo->kind == 2) col = 0xFFD147FFu;       // Safe / Vault
            else if (ce.propInfo->kind == 3) col = 0x4ADE80FFu;  // Keypad
            else if (ce.propInfo->kind == 4) col = 0x5CD678FFu;  // Collectible
            else if (ce.propInfo->kind == 5) col = 0xFF9E44FFu;  // Cash / Stash
        }
        int matchedPoi = -1;
        for (int i = 0; i < static_cast<int>(g_app.pois.size()); ++i) {
            const Poi& poi = g_app.pois[i];
            if (poi.cat != CAT_LOOT_SPOTS && poi.cat != CAT_SAFES_VAULTS &&
                poi.cat != CAT_HIDDEN_STASH && poi.cat != CAT_COLLECTIBLES && poi.cat != CAT_WEAPONS_GEAR) continue;
            if (dist2D(poi.x, poi.y, ce.x, ce.y) <= 10.0f) {
                label = poi.name.c_str();
                col = kCategories[poi.cat].uiColor;
                matchedPoi = i;
                break;
            }
        }
        if (label && drawEntity3DBox(ce.ent, label, d, col, false, false)) {
            ++objBoxed;
            if (matchedPoi >= 0) alreadyBoxedPoi.push_back(matchedPoi);
        }
    }

    // 5. Close-range clean 3D diamond pinpoints + room/location clue (38m in SMART mode, 85m in WIDE mode)
    //    so cards/safes/loot inside rooms or behind walls are ALWAYS easy to locate without giant cages!
    const float pinRange = (mode == ESP_WIDE) ? 85.0f : 38.0f;
    const int pinMax = (mode == ESP_WIDE) ? 10 : 6;
    struct Cand { int idx; float dist; };
    std::vector<Cand> cands;
    for (int i = 0; i < static_cast<int>(g_app.pois.size()); ++i) {
        if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == i) continue;
        if (std::find(alreadyBoxedPoi.begin(), alreadyBoxedPoi.end(), i) != alreadyBoxedPoi.end()) continue;
        const Poi& poi = g_app.pois[i];
        if (g_app.cfg.catMode[poi.cat] == MODE_OFF) continue;
        // In SMART mode skip Activities & Hidden Cars (cars use verified live vehicle ESP above)
        if (mode == ESP_NEARBY && (poi.cat == CAT_ACTIVITIES || poi.cat == CAT_HIDDEN_CARS)) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d > pinRange) continue;
        PoiEval ev = evaluatePoi(i);
        if (ev.status == PS_DONE || ev.status == PS_LOCKED) continue;
        cands.push_back({i, d});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.dist < b.dist; });
    for (int k = 0; k < static_cast<int>(cands.size()) && k < pinMax; ++k) {
        const Poi& poi = g_app.pois[cands[k].idx];
        float gz = resolveGroundZ(poi.x, poi.y, cands[k].dist);
        drawClean3DPin(poi.x, poi.y, gz, poi.name.c_str(), cands[k].dist, kCategories[poi.cat].uiColor, false,
                       poi.desc.empty() ? nullptr : poi.desc.c_str());
    }
}

}  // namespace jm
