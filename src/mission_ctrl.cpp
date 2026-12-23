#include "types_data.h"
#include "mission_ctrl.h"
#include "data_loader.h"

#include <cstdio>

namespace jm {

static void removeMissionBlip() {
    if (g_app.mission.blipId != 0) {
        mapMarkerRemove(g_app.mission.blipId);
        g_app.mission.blipId = 0;
    }
}

static void createMissionBlip(const Poi& poi, bool paused) {
    removeMissionBlip();
    Vector3 pos{poi.x, poi.y, 0.0f, 0.0f};
    uint32_t style = paused ? VH_MARKER_FRIENDLY : VH_MARKER_SAFEHOUSE;
    int id = mapMarkerAdd(pos, style);
    if (id == 0) id = mapMarkerAdd(pos, VH_MARKER_WAYPOINT);
    if (id != 0) {
        if (!paused) {
            uint32_t sp = poi.code.empty() ? joaat32("blip_objective") : joaat32("blip_lock");
            mapMarkerSprite(id, sp);
            MAP::BLIP_ADD_MODIFIER(id, joaat32("blip_modifier_pulse_forever"));
        }
        mapMarkerColour(id, paused ? VH_MARKER_COLOUR_GREY : VH_MARKER_COLOUR_GOLD);
        uint32_t h = joaat32("JM_ACTIVE_MISSION_LBL");
        char title[200];
        if (!poi.code.empty()) {
            std::snprintf(title, sizeof(title), "%s [CODE: %s]", poi.name.c_str(), poi.code.c_str());
        } else {
            std::snprintf(title, sizeof(title), "%s", poi.name.c_str());
        }
        if (textLabelSet(h, title)) mapMarkerName(id, h);
    }
    g_app.mission.blipId = id;
}

void stopAutoDrive() {
    if (!g_app.mission.autoDriving) return;
    g_app.mission.autoDriving = false;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (me.valid()) {
        TASK::CLEAR_PED_TASKS(me, TRUE, FALSE);
    }
    showNotification("Journey Mod: Auto-drive stopped");
}

void activateMission(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return;
    stopAutoDrive();
    const Poi& poi = g_app.pois[poiIndex];

    g_app.mission.state = MS_ACTIVE;
    g_app.mission.poiIndex = poiIndex;
    g_app.mission.arrivalNotified = false;
    g_app.mission.startedMs = GetTickCount64();
    g_app.mission.pausedAccumMs = 0;
    g_app.mission.pauseBeginMs = 0;
    g_app.blipsDirty = true;

    createMissionBlip(poi, false);

    char msg[256];
    if (!poi.code.empty()) {
        std::snprintf(msg, sizeof(msg), "Tracking: %s | CODE: %s", poi.name.c_str(), poi.code.c_str());
    } else if (!poi.desc.empty()) {
        std::snprintf(msg, sizeof(msg), "%.180s", poi.desc.c_str());
    } else {
        std::snprintf(msg, sizeof(msg), "Destination marked on map & minimap.");
    }
    hudHint(poi.name.c_str(), msg, 6.0f);
    logMsg("Activated mission: [%s] %s (%.1f, %.1f)", poi.id.c_str(), poi.name.c_str(), poi.x, poi.y);
}

void pauseMission() {
    if (g_app.mission.state != MS_ACTIVE) return;
    stopAutoDrive();
    g_app.mission.state = MS_PAUSED;
    g_app.mission.pauseBeginMs = GetTickCount64();
    if (g_app.mission.poiIndex >= 0 && g_app.mission.poiIndex < static_cast<int>(g_app.pois.size())) {
        createMissionBlip(g_app.pois[g_app.mission.poiIndex], true);
    }
    showNotification("Journey Mission: HELD / PAUSED");
    logMsg("Paused active mission");
}

void resumeMission() {
    if (g_app.mission.state != MS_PAUSED) return;
    if (g_app.mission.pauseBeginMs > 0) {
        g_app.mission.pausedAccumMs += (GetTickCount64() - g_app.mission.pauseBeginMs);
        g_app.mission.pauseBeginMs = 0;
    }
    g_app.mission.state = MS_ACTIVE;
    if (g_app.mission.poiIndex >= 0 && g_app.mission.poiIndex < static_cast<int>(g_app.pois.size())) {
        createMissionBlip(g_app.pois[g_app.mission.poiIndex], false);
    }
    showNotification("Journey Mission: RESUMED");
    logMsg("Resumed active mission");
}

void togglePauseMission() {
    if (g_app.mission.state == MS_ACTIVE) pauseMission();
    else if (g_app.mission.state == MS_PAUSED) resumeMission();
}

void deactivateMission() {
    if (g_app.mission.state == MS_IDLE) return;
    stopAutoDrive();
    removeMissionBlip();
    g_app.mission = ActiveMission{};
    g_app.blipsDirty = true;
    showNotification("Journey Mission: Deactivated");
    logMsg("Deactivated active mission");
}

void completeMission() {
    if (g_app.mission.state == MS_IDLE) return;
    int idx = g_app.mission.poiIndex;
    if (idx >= 0 && idx < static_cast<int>(g_app.pois.size())) {
        Poi& poi = g_app.pois[idx];
        poi.completed = true;
        g_app.completedIds.insert(poi.id);
        saveProgress();
        char msg[192];
        std::snprintf(msg, sizeof(msg), "Completed: %s", poi.name.c_str());
        hudNotice(VH_NOTICE_TOAST, msg, 4.0f);
        logMsg("Completed POI: [%s] %s", poi.id.c_str(), poi.name.c_str());
    }
    stopAutoDrive();
    removeMissionBlip();
    g_app.mission = ActiveMission{};
    g_app.blipsDirty = true;
}

void teleportToPoi(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;

    stopAutoDrive();
    const Poi& poi = g_app.pois[poiIndex];
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
    Entity target = veh.valid() ? veh : me;

    Vector3 probe{poi.x, poi.y, 180.0f, 0.0f};
    ENTITY::FREEZE_ENTITY_POSITION(target, TRUE);
    ENTITY::SET_ENTITY_COORDS(target, probe, FALSE, FALSE, FALSE, TRUE, 0.0f);
    WAIT(250);

    alignas(16) float outZ[4] = {};
    alignas(16) float outNorm[4] = {};
    float finalZ = 35.0f;
    static const float kHeights[] = {600.0f, 300.0f, 150.0f, 80.0f, 40.0f};
    for (int tries = 0; tries < 6; ++tries) {
        bool found = false;
        for (float h : kHeights) {
            Vector3 q{poi.x, poi.y, h, 0.0f};
            if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(q, reinterpret_cast<Any>(outZ), reinterpret_cast<Any>(outNorm))) {
                if (outZ[0] > -50.0f && outZ[0] < 1500.0f) {
                    finalZ = outZ[0] + 1.4f;
                    found = true;
                    break;
                }
            }
        }
        if (found) break;
        WAIT(100);
    }

    Vector3 land{poi.x, poi.y, finalZ, 0.0f};
    ENTITY::SET_ENTITY_COORDS(target, land, FALSE, FALSE, FALSE, TRUE, 0.0f);
    ENTITY::FREEZE_ENTITY_POSITION(target, FALSE);

    char msg[192];
    if (!poi.code.empty()) {
        std::snprintf(msg, sizeof(msg), "Arrived: %s | CODE: %s", poi.name.c_str(), poi.code.c_str());
    } else {
        std::snprintf(msg, sizeof(msg), "Teleported to: %s", poi.name.c_str());
    }
    showNotification(msg);
    logMsg("Teleported to %s (%.1f, %.1f, %.1f)", poi.name.c_str(), land.x, land.y, land.z);
}

void autoDriveToPoi(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
    if (!veh.valid()) {
        showNotification("Journey Mod: Get in a vehicle for Auto-Drive (or use Teleport)");
        return;
    }

    const Poi& poi = g_app.pois[poiIndex];
    Vector3 dest{poi.x, poi.y, g_app.playerPos.z, 0.0f};
    alignas(16) Vector3 roadPos{};
    alignas(16) float roadHead[4] = {};
    if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(dest, reinterpret_cast<Any>(&roadPos),
            reinterpret_cast<Any>(roadHead), 1, 3.0f, FALSE)) {
        if (roadPos.x != 0.0f || roadPos.y != 0.0f) dest = roadPos;
    }

    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me, veh, dest, g_app.cfg.autoDriveSpeed, 0, 0, 0x104087, 10.0f, -1.f);
    g_app.mission.autoDriving = true;
    showNotification("Journey Mod: Auto-Drive engaged (F9 to pause/stop)");
    logMsg("Auto-drive started toward %s (%.1f, %.1f)", poi.name.c_str(), dest.x, dest.y);
}

void missionTick() {
    if (!g_app.playerValid || g_app.mission.state != MS_ACTIVE) return;
    int idx = g_app.mission.poiIndex;
    if (idx < 0 || idx >= static_cast<int>(g_app.pois.size())) return;

    const Poi& poi = g_app.pois[idx];
    float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y);

    if (g_app.mission.autoDriving) {
        Ped me = PLAYER::PLAYER_PED_ID();
        Vehicle veh = me.valid() ? PED::GET_VEHICLE_PED_IS_USING(me, FALSE) : Vehicle{};
        if (!veh.valid() || d <= 20.0f) {
            stopAutoDrive();
        }
    }

    if (d <= 16.0f && !g_app.mission.arrivalNotified) {
        g_app.mission.arrivalNotified = true;
        char body[256];
        if (!poi.code.empty()) {
            std::snprintf(body, sizeof(body), "CODE: %s | %.160s", poi.code.c_str(), poi.desc.c_str());
        } else if (!poi.desc.empty()) {
            std::snprintf(body, sizeof(body), "%.220s", poi.desc.c_str());
        } else {
            std::snprintf(body, sizeof(body), "You arrived at %s.", poi.name.c_str());
        }
        hudHint(poi.name.c_str(), body, 8.0f);
        if (g_app.cfg.autoCompleteOnArrive) {
            completeMission();
        }
    }
}

void missionCleanup() {
    stopAutoDrive();
    removeMissionBlip();
}

}  // namespace jm
