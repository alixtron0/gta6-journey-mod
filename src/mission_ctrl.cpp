#include "types_data.h"
#include "mission_ctrl.h"
#include "data_loader.h"
#include "tracker.h"
#include "journey_guide.h"
#include "ui_menu.h"
#include "ui_hud.h"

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
    int id = mapMarkerAdd(pos, VH_MARKER_SAFEHOUSE);
    if (id == 0) id = mapMarkerAdd(pos, VH_MARKER_WAYPOINT);
    if (id != 0) {
        uint32_t sp = trackerResolveActiveSprite(!poi.code.empty());
        if (sp != 0) mapMarkerSprite(id, sp);
        if (!paused) {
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
    const bool was = g_app.mission.autoDriving || g_guided.autoDriving;
    g_app.mission.autoDriving = false;
    g_guided.autoDriving = false;
    if (!was) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (me.valid()) {
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(me, FALSE, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(me, FALSE);
        Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
        if (veh.valid()) ENTITY::FREEZE_ENTITY_POSITION(veh, FALSE);
        PLAYER::RESET_PLAYER_INPUT_GAIT(PLAYER::GET_PLAYER_INDEX());
    }
}

void unstickPlayer(bool silent) {
    menuClose();
    g_app.mission.autoDriving = false;
    g_guided.autoDriving = false;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (me.valid()) {
        ENTITY::FREEZE_ENTITY_POSITION(me, FALSE);
        Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
        if (veh.valid()) ENTITY::FREEZE_ENTITY_POSITION(veh, FALSE);
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(me, FALSE, FALSE);
        PLAYER::RESET_PLAYER_INPUT_GAIT(PLAYER::GET_PLAYER_INDEX());
    }
    if (!silent) jmToast("Player control freed", 0x4ADE80FFu);
    logMsg("unstickPlayer executed (silent=%d)", silent ? 1 : 0);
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
    jmToast("Journey paused", 0xFFD95AFFu);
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
    jmToast("Journey resumed", 0x4ADE80FFu);
    logMsg("Resumed active mission");
}

void togglePauseMission() {
    if (g_app.mission.state == MS_ACTIVE) pauseMission();
    else if (g_app.mission.state == MS_PAUSED) resumeMission();
}

void deactivateMission() {
    if (g_app.mission.state == MS_IDLE) return;
    if (g_app.mission.poiIndex >= 0 && g_app.mission.poiIndex < static_cast<int>(g_app.pois.size()))
        g_app.forcedIds.erase(g_app.pois[g_app.mission.poiIndex].id);
    stopAutoDrive();
    removeMissionBlip();
    g_app.mission = ActiveMission{};
    g_app.blipsDirty = true;
    jmToast("Journey stopped", 0x94A3B8FFu);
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
        std::snprintf(msg, sizeof(msg), "Completed: %.40s", poi.name.c_str());
        jmToast(msg, 0x4ADE80FFu);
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

    char msg[160];
    if (!poi.code.empty()) {
        std::snprintf(msg, sizeof(msg), "%.34s | Code: %s", poi.name.c_str(), poi.code.c_str());
    } else {
        std::snprintf(msg, sizeof(msg), "Teleported: %.38s", poi.name.c_str());
    }
    jmToast(msg, 0x5DD5F0FFu);
    logMsg("Teleported to %s (%.1f, %.1f, %.1f)", poi.name.c_str(), land.x, land.y, land.z);
}

void autoDriveToPoi(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
    if (!veh.valid()) {
        jmToast("Get in a vehicle for Auto-Drive", 0xFBBF24FFu);
        return;
    }

    const Poi& poi = g_app.pois[poiIndex];
    if (dist2D(g_app.playerPos.x, g_app.playerPos.y, poi.x, poi.y) < 30.0f) {
        stopAutoDrive();
        jmToast("Already at destination (<30m)", 0x4ADE80FFu);
        return;
    }
    Vector3 dest{poi.x, poi.y, g_app.playerPos.z, 0.0f};
    alignas(16) Vector3 roadPos{};
    alignas(16) float roadHead[4] = {};
    if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(dest, reinterpret_cast<Any>(&roadPos),
            reinterpret_cast<Any>(roadHead), 1, 3.0f, FALSE)) {
        if (roadPos.x != 0.0f || roadPos.y != 0.0f) dest = roadPos;
    }

    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me, veh, dest, g_app.cfg.autoDriveSpeed, 0, 0, 0x104087, 10.0f, -1.f);
    g_app.mission.autoDriving = true;
    jmToast("Auto-Drive ON (WASD cancels anytime)", 0x4ADE80FFu);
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
