#include "types_data.h"
#include "tracker.h"
#include "data_loader.h"
#include "story_sync.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace jm {

struct LiveRadarMark {
    Entity ent;
    int blipId = 0;
};

static std::vector<LiveRadarMark> g_liveMarks;
static ULONGLONG g_lastRefreshMs = 0;
static ULONGLONG g_lastSpriteSyncMs = 0;
static ULONGLONG g_lastLiveScanMs = 0;
static int g_activePoiBlips = 0;

static uint32_t g_blipsSprites[kCatCount] = {};
static uint32_t g_customSprites[kCatCount] = {};
static uint32_t g_blipsVault = 0;
static uint32_t g_blipsActive = 0;
static uint32_t g_blipsStep = 0;
static uint32_t g_blipsPickup = 0;
static uint32_t g_diamondSprite = 0;
static uint32_t g_customActive = 0;
static uint32_t g_customStep = 0;
static uint32_t g_customPickup = 0;
static int g_blipsDictState = 0;   // 0 unchecked, 1 loaded, -1 unavailable
static int g_customDictState = 0;  // 0 unchecked, 1 loaded, -1 unavailable

static void initSprites() {
    if (g_blipsDictState == 0) {
        int st = pictureDictionaryLoad("blips");
        if (st == 1) {
            g_blipsDictState = 1;
            int ok = 0;
            for (int c = 0; c < kCatCount; ++c) {
                g_blipsSprites[c] = mapSpriteAdd("blips", kCategories[c].spriteName);
                if (g_blipsSprites[c] != 0) ++ok;
            }
            g_blipsVault = mapSpriteAdd("blips", "blip_ambient_vault");
            g_blipsActive = mapSpriteAdd("blips", "blip_marker_star");
            g_blipsStep = mapSpriteAdd("blips", "blip_marker_diamond");
            g_blipsPickup = mapSpriteAdd("blips", "blip_cash_stash");
            g_diamondSprite = g_blipsStep;
            logMsg("Registered %d/%d unique non-dot sprites from blips.ztd via mapSpriteAdd", ok, kCatCount);
            g_app.blipsRebuild = true;
        } else if (st == -1) {
            g_blipsDictState = -1;
            logMsg("Warning: blips dictionary unavailable for mapSpriteAdd");
        }
    }
    if (g_customDictState == 0) {
        int st = pictureDictionaryLoad("journeymod_icons");
        if (st == 1) {
            g_customDictState = 1;
            g_app.customIconsLoaded = true;
            int ok = 0;
            for (int c = 0; c < kCatCount; ++c) {
                g_customSprites[c] = mapSpriteAdd("journeymod_icons", kCategories[c].customTex);
                if (g_customSprites[c] != 0) ++ok;
            }
            g_customActive = mapSpriteAdd("journeymod_icons", "player_status_lungs");
            g_customStep = mapSpriteAdd("journeymod_icons", "player_status_stamina");
            g_customPickup = mapSpriteAdd("journeymod_icons", "player_status_cash_bag");
            logMsg("Loaded %d/%d bespoke Journey Mod icons from journeymod_icons.ztd!", ok, kCatCount);
            g_app.blipsRebuild = true;
        } else if (st == -1) {
            g_customDictState = -1;
            logMsg("journeymod_icons.ztd not streamed yet (needs vicerpf_mods.dll + game restart); using unique blips.ztd icons");
        }
    }
}

uint32_t trackerResolvePoiSprite(const Poi& poi) {
    initSprites();
    if (g_app.cfg.mapIconStyle == ICON_DIAMONDS && g_diamondSprite != 0) {
        return g_diamondSprite;
    }
    if (g_app.cfg.mapIconStyle == ICON_UNIQUE && g_app.customIconsLoaded && g_customSprites[poi.cat] != 0) {
        return g_customSprites[poi.cat];
    }
    if (poi.cat == CAT_SAFES_VAULTS && g_blipsVault != 0 &&
        (poi.subType == "Bank" || poi.name.find("Bank") != std::string::npos || poi.name.find("Vault") != std::string::npos)) {
        return g_blipsVault;
    }
    if (g_blipsSprites[poi.cat] != 0) return g_blipsSprites[poi.cat];
    return joaat32("blip_location_bank");
}

uint32_t trackerResolveActiveSprite(bool isSafe) {
    initSprites();
    if (g_app.cfg.mapIconStyle == ICON_UNIQUE && g_app.customIconsLoaded) {
        if (isSafe && g_customSprites[CAT_SAFES_VAULTS] != 0) return g_customSprites[CAT_SAFES_VAULTS];
        if (g_customActive != 0) return g_customActive;
    }
    if (isSafe && g_blipsVault != 0) return g_blipsVault;
    if (g_blipsActive != 0) return g_blipsActive;
    return joaat32("blip_location_bank");
}

uint32_t trackerResolveStepSprite() {
    initSprites();
    if (g_app.cfg.mapIconStyle == ICON_UNIQUE && g_app.customIconsLoaded && g_customStep != 0) {
        return g_customStep;
    }
    if (g_blipsStep != 0) return g_blipsStep;
    return joaat32("blip_location_bank");
}

uint32_t trackerResolvePickupSprite() {
    initSprites();
    if (g_app.cfg.mapIconStyle == ICON_UNIQUE && g_app.customIconsLoaded && g_customPickup != 0) {
        return g_customPickup;
    }
    if (g_blipsPickup != 0) return g_blipsPickup;
    return joaat32("blip_location_bank");
}

static uint32_t ensurePoiLabel(Poi& poi) {
    if (poi.labelHash != 0) return poi.labelHash;
    char key[64];
    std::snprintf(key, sizeof(key), "JM_POI_%s", poi.id.c_str());
    uint32_t h = joaat32(key);
    if (h == 0) h = 1;
    char label[256];
    if (!poi.code.empty()) {
        std::snprintf(label, sizeof(label), "%s [CODE: %s]", poi.name.c_str(), poi.code.c_str());
    } else {
        std::snprintf(label, sizeof(label), "%s", poi.name.c_str());
    }
    if (textLabelSet(h, label)) poi.labelHash = h;
    return poi.labelHash;
}

static void spawnPoiBlip(Poi& poi) {
    if (poi.blipId != 0) return;
    const CategoryMeta& meta = kCategories[poi.cat];
    Vector3 pos{poi.x, poi.y, 0.0f, 0.0f};
    int id = mapMarkerAdd(pos, VH_MARKER_SAFEHOUSE);
    if (id == 0) return;

    uint32_t sp = trackerResolvePoiSprite(poi);
    if (sp != 0) mapMarkerSprite(id, sp);
    if (meta.blipColour != 0) mapMarkerColour(id, meta.blipColour);
    uint32_t lbl = ensurePoiLabel(poi);
    if (lbl != 0) mapMarkerName(id, lbl);
    poi.blipId = id;
    ++g_activePoiBlips;
}

static void removePoiBlip(Poi& poi) {
    if (poi.blipId == 0) return;
    mapMarkerRemove(poi.blipId);
    poi.blipId = 0;
    if (g_activePoiBlips > 0) --g_activePoiBlips;
}

static void clearLiveRadar() {
    for (auto& m : g_liveMarks) {
        if (m.blipId != 0) mapMarkerRemove(m.blipId);
    }
    g_liveMarks.clear();
}

void trackerClearAllBlips() {
    for (auto& poi : g_app.pois) {
        if (poi.blipId != 0) {
            mapMarkerRemove(poi.blipId);
            poi.blipId = 0;
        }
    }
    g_activePoiBlips = 0;
    clearLiveRadar();
}

int trackerActiveBlipCount() {
    return g_activePoiBlips + static_cast<int>(g_liveMarks.size());
}

static void updateNearestSafeAndEntryState() {
    int best = -1;
    float bestD = 999999.0f;
    for (int i = 0; i < static_cast<int>(g_app.pois.size()); ++i) {
        const Poi& poi = g_app.pois[i];
        if (poi.cat != CAT_SAFES_VAULTS && poi.code.empty()) continue;
        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (d < bestD) { bestD = d; best = i; }
    }
    g_app.nearestSafeIdx = best;
    g_app.nearestSafeDist = bestD;

    // Detect keypad / vault / door password entry mode when standing right in front of a safe/vault
    bool entryNow = false;
    if (best >= 0 && g_app.playerOnFoot && bestD <= 14.0f) {
        Ped me = PLAYER::PLAYER_PED_ID();
        const bool scriptCam = !CAM::IS_GAMEPLAY_CAM_RENDERING() || CAM::IS_INTERPOLATING_TO_SCRIPT_CAMS();
        const bool inScenario = me.valid() && PED::IS_PED_USING_ANY_SCENARIO(me, TRUE);
        const bool latched = (g_app.passwordLatchedIdx == best && GetTickCount64() < g_app.passwordLatchUntilMs);
        entryNow = scriptCam || inScenario || latched;
    } else {
        g_app.passwordLatchUntilMs = 0;
        g_app.passwordLatchedIdx = -1;
    }
    g_app.passwordEntryActive = entryNow;
}

static void refreshPoiBlips() {
    if (!g_app.cfg.masterEnabled) {
        if (g_activePoiBlips > 0) trackerClearAllBlips();
        return;
    }
    if (g_app.blipsRebuild) {
        g_app.blipsRebuild = false;
        trackerClearAllBlips();
    }

    const int n = static_cast<int>(g_app.pois.size());
    std::vector<uint8_t> want(n, 0);

    int closestIdx[kCatCount];
    float closestDist[kCatCount];
    for (int c = 0; c < kCatCount; ++c) { closestIdx[c] = -1; closestDist[c] = 999999.0f; }

    struct Cand { int idx; float dist; int priority; };
    std::vector<Cand> cands;
    cands.reserve(256);

    for (int i = 0; i < n; ++i) {
        const Poi& poi = g_app.pois[i];
        if (g_app.mission.state != MS_IDLE && g_app.mission.poiIndex == i) continue;
        int mode = g_app.cfg.catMode[poi.cat];
        if (mode == MODE_OFF) continue;

        const PoiEval ev = evaluatePoi(i);
        const int sf = g_app.cfg.mapStatusFilter;
        if (sf == MSFILT_INCOMPLETE && (ev.status == PS_DONE || ev.status == PS_LOCKED)) continue;
        if (sf == MSFILT_READY_ONLY && ev.status != PS_READY_NEAR) continue;
        if (sf == MSFILT_PREP_ONLY && ev.status != PS_NEEDS_PREP) continue;

        float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);
        if (mode == MODE_CLOSEST) {
            if (d < closestDist[poi.cat]) { closestDist[poi.cat] = d; closestIdx[poi.cat] = i; }
        } else if (mode == MODE_ALL) {
            int prio = (poi.cat == CAT_SIDE_MISSIONS || poi.cat == CAT_SAFES_VAULTS) ? 0 : 1;
            cands.push_back({i, d, prio});
        } else if (mode == MODE_NEARBY && d <= g_app.cfg.scanRadius) {
            int prio = (poi.cat == CAT_SAFES_VAULTS || poi.cat == CAT_SIDE_MISSIONS) ? 0 : 2;
            cands.push_back({i, d, prio});
        }
    }

    for (int c = 0; c < kCatCount; ++c) {
        if (closestIdx[c] >= 0) cands.push_back({closestIdx[c], closestDist[c], 0});
    }

    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        return (a.priority != b.priority) ? (a.priority < b.priority) : (a.dist < b.dist);
    });

    for (int k = 0; k < static_cast<int>(cands.size()) && k < g_app.cfg.maxBlips; ++k) {
        want[cands[k].idx] = 1;
    }

    for (int i = 0; i < n; ++i) {
        if (!want[i] && g_app.pois[i].blipId != 0) removePoiBlip(g_app.pois[i]);
    }
    for (int i = 0; i < n; ++i) {
        if (want[i] && g_app.pois[i].blipId == 0) spawnPoiBlip(g_app.pois[i]);
    }
}

static void syncSprites() {
    initSprites();
    for (auto& poi : g_app.pois) {
        if (poi.blipId == 0) continue;
        uint32_t sp = trackerResolvePoiSprite(poi);
        if (sp == 0) continue;
        VhMarkerInfo info{};
        if (mapMarkerInfo(poi.blipId, &info) && info.sprite != sp) {
            mapMarkerSprite(poi.blipId, sp);
            if (poi.labelHash != 0) mapMarkerName(poi.blipId, poi.labelHash);
        }
    }
}

static void refreshLiveEntityRadar() {
    if (!g_app.cfg.masterEnabled || !g_app.cfg.liveEntityRadar) {
        if (!g_liveMarks.empty()) clearLiveRadar();
        return;
    }
    clearLiveRadar();

    static Entity pickups[128];
    int pCount = worldGetAll(VH_WORLD_PICKUPS, pickups, 128);
    if (pCount > 128) pCount = 128;
    int added = 0;
    uint32_t pickSp = trackerResolvePickupSprite();
    for (int i = 0; i < pCount && added < 10; ++i) {
        if (!pickups[i].valid()) continue;
        Vector3 pos = ENTITY::GET_ENTITY_COORDS(pickups[i], TRUE);
        if (pos.x == 0.0f && pos.y == 0.0f) continue;
        if (dist2D(g_app.playerPos.x, g_app.playerPos.y, pos.x, pos.y) > 220.0f) continue;
        int id = mapMarkerAdd(pos, VH_MARKER_SAFEHOUSE);
        if (id != 0) {
            if (pickSp != 0) mapMarkerSprite(id, pickSp);
            mapMarkerColour(id, VH_MARKER_COLOUR_GREEN);
            g_liveMarks.push_back({pickups[i], id});
            ++added;
        }
    }
}

void trackerTick() {
    if (!g_app.playerValid) return;
    ULONGLONG now = GetTickCount64();

    // Fast 150ms check for keypad/vault entry state so password banner appears instantly
    static ULONGLONG lastSafeCheck = 0;
    if (now - lastSafeCheck >= 150) {
        lastSafeCheck = now;
        updateNearestSafeAndEntryState();
    }

    if (g_app.blipsDirty || g_app.blipsRebuild || now - g_lastRefreshMs >= 1000) {
        g_app.blipsDirty = false;
        g_lastRefreshMs = now;
        refreshPoiBlips();
    }
    if (now - g_lastSpriteSyncMs >= 1500) {
        g_lastSpriteSyncMs = now;
        syncSprites();
    }
    if (now - g_lastLiveScanMs >= 2500) {
        g_lastLiveScanMs = now;
        refreshLiveEntityRadar();
    }
}

}  // namespace jm
