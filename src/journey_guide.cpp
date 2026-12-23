#include "types_data.h"
#include "journey_guide.h"
#include "story_sync.h"
#include "storylist.h"
#include "mission_ctrl.h"
#include "data_loader.h"
#include "tracker.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace jm {

ActiveGuidedJourney g_guided;

const GuidedJourneyDef kGuidedJourneys[kGuidedJourneyCount] = {
    {"ufo",      "UFO Abduction Journey",          "UFO Abduction",       "Non-Disclosure Agreement", 2, false,
     "Shortest path across all 9 abandoned-car UFO spots to trigger Non-Disclosure Agreement."},
    {"skunk",    "Skunk Apeology 101 Journey",     "Skunk Apeology 101",  "Skunk Apeology 101",       1, false,
     "Find Kirk's nearest flyer -> call Kirk on phone -> meet at night by Pelican River."},
    {"flush",    "The Final Flush Journey",        "The Final Flush",     "The Final Flush",          1, false,
     "Visit nearest #NoFlushers QR flyer -> scan with WAiNK -> wait for their text."},
    {"russo",    "President Russo's Bunkers",      "President Russo",     "",                         1, false,
     "Meet Jose Bermudez -> visit IAA Blacksite (085355) & hidden bunker door (090607)."},
    {"satan",    "Defeat Satan (Circles of Hell)", "Defeat Satan",        "",                         2, true,
     "Set Night (22:00) -> visit Circles of Hell house -> enter open garage party."},
    {"freddie",  "Retest Freddie's Defenses",      "Retest Freddie",      "Retest Freddie's Defenses",1, false,
     "Go to Freddie's bunker -> move container -> dodge mines & grab Freddie's Dubsta."},
    {"farm",     "McKittrick Farm (Kyle's Job)",   "McKittrick Farm",     "Aerial Application",       1, false,
     "Read Kyle's flyer -> call Kyle -> head to McKittrick Farm airstrip for crop dusting."},
    {"tourists", "Gellhorn's Missing Tourists",    "Gellhorn's Missing",  "Missing Person",           2, false,
     "Inspect both Missing Persons posters along shortest route to unlock Missing Person."},
    {"mushroom", "Mushroom Trip Journey",          "Mushroom Trip",       "",                         1, false,
     "Locate open orange container -> eat mushrooms from egg carton -> run trance course."},
    {"scarlet",  "Scarlet Sun (Aura Reading)",     "Scarlet Sun",         "",                         1, false,
     "Visit Sunshine's 3 aura reading stands in shortest order from your location."},
    {"capri",    "Capri Cops (Hidden Cells)",      "Capri Cops",          "",                         1, false,
     "Go to Downtown Capri -> get 1-2 star wanted level -> surrender to wake in hidden cells."},
    {"chimp",    "Bring Out the Chimp Journey",    "Bring Out the Chimp", "Bring Out the Chimp",      1, false,
     "Talk to Dodos Rising protesters south of VCIA highway -> wait for Noah's message."},
    {"sisters",  "Sisters of the Sea Journey",     "Sisters of the Sea",  "VC Oceanarium",            1, false,
     "Meet Dodos Rising protesters outside Catalan Key Oceanarium -> wait for Rosebud's text."},
    {"nopaws",   "No Paws Clause (Fox Rescue)",    "No Paws Clause",      "",                         1, true,
     "Set Night (22:00) -> visit nearest Chase fox-costume spots -> rescue from police."},
    {"stuntman", "The Unknown Stuntman Journey",   "Unknown Stuntman",    "The Unknown Stuntman",     3, false,
     "Chapter 3 -> go to Ocean Beach promo set -> help Papa Audacity shoot his stunt."}
};

static void clearGuidedBlips() {
    for (auto& s : g_guided.steps) {
        if (s.blipId != 0) {
            mapMarkerRemove(s.blipId);
            s.blipId = 0;
        }
    }
}

static void refreshGuidedBlips() {
    clearGuidedBlips();
    if (!g_guided.active) return;
    for (int i = g_guided.stepIndex; i < static_cast<int>(g_guided.steps.size()); ++i) {
        auto& s = g_guided.steps[i];
        Vector3 pos{s.x, s.y, 0.0f, 0.0f};
        bool cur = (i == g_guided.stepIndex);
        int id = mapMarkerAdd(pos, VH_MARKER_SAFEHOUSE);
        if (id != 0) {
            if (cur) {
                uint32_t sp = trackerResolveActiveSprite(!s.code.empty());
                if (sp != 0) mapMarkerSprite(id, sp);
                if (!g_guided.paused) MAP::BLIP_ADD_MODIFIER(id, joaat32("blip_modifier_pulse_forever"));
                mapMarkerColour(id, g_guided.paused ? VH_MARKER_COLOUR_GREY : VH_MARKER_COLOUR_GOLD);
            } else {
                uint32_t sp = trackerResolveStepSprite();
                if (sp != 0) mapMarkerSprite(id, sp);
                mapMarkerColour(id, VH_MARKER_COLOUR_PURPLE);
            }
            char key[32], lbl[180];
            std::snprintf(key, sizeof(key), "JM_GSTEP_%d", i);
            std::snprintf(lbl, sizeof(lbl), "Step %d/%zu: %s", i + 1, g_guided.steps.size(), s.title.c_str());
            uint32_t h = joaat32(key);
            if (textLabelSet(h, lbl)) mapMarkerName(id, h);
            s.blipId = id;
        }
    }
}

static std::vector<const Poi*> findMatchingPoisSorted(const char* key) {
    std::vector<const Poi*> out;
    for (const auto& p : g_app.pois) {
        if (p.cat == CAT_SIDE_MISSIONS && p.name.find(key) != std::string::npos) {
            out.push_back(&p);
        }
    }
    if (g_app.playerValid) {
        std::sort(out.begin(), out.end(), [](const Poi* a, const Poi* b) {
            return dist2D(g_app.playerPos.x, g_app.playerPos.y, a->x, a->y) <
                   dist2D(g_app.playerPos.x, g_app.playerPos.y, b->x, b->y);
        });
    }
    return out;
}

GuidedEval evaluateGuidedJourney(int defIndex) {
    GuidedEval ev{};
    if (defIndex < 0 || defIndex >= kGuidedJourneyCount) return ev;
    const auto& def = kGuidedJourneys[defIndex];

    if (g_flow.valid && def.storyTitle && def.storyTitle[0]) {
        int matched = 0, fin = 0, act = 0;
        for (const StoryMission& m : kStory) {
            if (m.title && std::strcmp(m.title, def.storyTitle) == 0) {
                ++matched;
                if (g_flow.finishedNodes.count(m.node)) ++fin;
                if (g_flow.activeNodes.count(m.node)) ++act;
            }
        }
        if (matched > 0 && fin > 0 && act == 0) {
            ev.status = PS_DONE;
            std::snprintf(ev.badge, sizeof(ev.badge), "[DONE:SAVE]");
            std::snprintf(ev.reason, sizeof(ev.reason), "Already finished in your live save Story Flow!");
            return ev;
        }
    }
    if (g_flow.valid && def.reqChapter > g_flow.currentChapter) {
        ev.status = PS_LOCKED;
        std::snprintf(ev.badge, sizeof(ev.badge), "[LOCKED Ch.%d]", def.reqChapter);
        std::snprintf(ev.reason, sizeof(ev.reason), "Needs Chapter %d (your save is in Ch.%d). Still playable to explore.",
                      def.reqChapter, g_flow.currentChapter);
        return ev;
    }
    const bool isNight = (g_flow.clockHour >= 21 || g_flow.clockHour < 5);
    if (def.needsNight && !isNight) {
        ev.status = PS_NEEDS_PREP;
        std::snprintf(ev.badge, sizeof(ev.badge), "[NIGHT 22h]");
        std::snprintf(ev.reason, sizeof(ev.reason), "Night only (21:00-05:00). Press [P] to set 22:00 & start journey!");
        return ev;
    }
    ev.status = PS_READY_NEAR;
    std::snprintf(ev.badge, sizeof(ev.badge), "[JOURNEY]");
    std::snprintf(ev.reason, sizeof(ev.reason), "%s", def.summary);
    return ev;
}

void guidedStart(int defIndex) {
    if (defIndex < 0 || defIndex >= kGuidedJourneyCount) return;
    deactivateMission();
    guidedStop();

    const auto& def = kGuidedJourneys[defIndex];
    auto spots = findMatchingPoisSorted(def.matchKey);

    g_guided.active = true;
    g_guided.paused = false;
    g_guided.defIndex = defIndex;
    g_guided.stepIndex = 0;
    g_guided.arrivalNotified = false;
    g_guided.steps.clear();

    if (std::strcmp(def.id, "ufo") == 0) {
        for (size_t i = 0; i < spots.size() && i < 6; ++i) {
            char t[64];
            std::snprintf(t, sizeof(t), "UFO Spot #%zu (Abandoned Car)", i + 1);
            g_guided.steps.push_back({spots[i]->x, spots[i]->y, t,
                "Check for abandoned car with open doors; follow alien trail! Press PgDn if not spawned here.", "", false, 0});
        }
    } else if (std::strcmp(def.id, "russo") == 0) {
        if (!spots.empty()) {
            g_guided.steps.push_back({spots[0]->x, spots[0]->y, "Meet Jose Bermudez (Memorial)",
                "Talk to Jose Bermudez by Friends of Freedom memorial to start Russo bunker hunt.", "", false, 0});
        }
        g_guided.steps.push_back({-5702.4f, -1628.8f, "IAA Blacksite Hatch",
            "Go to IAA Blacksite hatch in North Mariana County and enter keypad code 085355.", "085355", false, 0});
        g_guided.steps.push_back({-5708.0f, -1620.0f, "IAA Brainwashing Door & Terminal",
            "Door code: 090607 | Computer Login: President Russo / Password: 0612.", "090607 / 0612", false, 0});
    } else if (std::strcmp(def.id, "farm") == 0 && !spots.empty()) {
        g_guided.steps.push_back({spots[0]->x, spots[0]->y, "Read Kyle's Job Flyer",
            "Read Kyle's notice & call Kyle from your phone contacts to accept the job.", "", false, 0});
        g_guided.steps.push_back({-4040.0f, 4061.0f, "McKittrick Farm Airstrip",
            "Go to McKittrick Farm airstrip & board Kyle's Mallard plane for the fumigation job.", "", false, 0});
    } else if (std::strcmp(def.id, "freddie") == 0 && !spots.empty()) {
        g_guided.steps.push_back({spots[0]->x, spots[0]->y, "Freddie's Bunker Entrance",
            "Move the container blocking the bunker entrance and dodge Freddie's mines for cash.", "", false, 0});
        g_guided.steps.push_back({-2440.9f, 5426.0f, "Bonus: Freddie's Dubsta",
            "Grab Freddie's unique Benefactor Dubsta parked right outside the compound.", "", false, 0});
    } else if (std::strcmp(def.id, "skunk") == 0 && !spots.empty()) {
        g_guided.steps.push_back({spots[0]->x, spots[0]->y, "Read Kirk's Nearest Flyer",
            "Inspect Kirk's Skunk Ape flyer, then open your Phone and call Kirk from Contacts.", "", false, 0});
        if (spots.size() > 1) {
            g_guided.steps.push_back({spots[1]->x, spots[1]->y, "Backup Flyer / Night Meeting",
                "Press [P] for Night (22:00) and meet Kirk by his truck near Pelican River.", "", true, 0});
        }
    } else if (std::strcmp(def.id, "flush") == 0 && !spots.empty()) {
        for (size_t i = 0; i < spots.size() && i < 3; ++i) {
            char t[64];
            std::snprintf(t, sizeof(t), "#NoFlushers QR Spot #%zu", i + 1);
            g_guided.steps.push_back({spots[i]->x, spots[i]->y, t,
                "Open WAiNK app on phone & scan the #NoFlushers QR flyer, then wait for text.", "", false, 0});
        }
    } else {
        for (size_t i = 0; i < spots.size() && i < 5; ++i) {
            char t[80];
            std::snprintf(t, sizeof(t), "%s (%zu/%zu)", def.name, i + 1, std::min<size_t>(spots.size(), 5));
            g_guided.steps.push_back({spots[i]->x, spots[i]->y, t, spots[i]->desc, spots[i]->code, def.needsNight, 0});
        }
    }

    if (g_guided.steps.empty()) {
        g_guided.active = false;
        showNotification("Journey Mod: No coordinates found for this journey");
        return;
    }

    refreshGuidedBlips();
    hudHint(def.name, g_guided.steps[0].action.c_str(), 7.0f);
    logMsg("Started Guided Journey '%s' (%zu steps)", def.name, g_guided.steps.size());
}

void guidedNextStep() {
    if (!g_guided.active) return;
    stopAutoDrive();
    if (g_guided.stepIndex + 1 < static_cast<int>(g_guided.steps.size())) {
        ++g_guided.stepIndex;
        g_guided.arrivalNotified = false;
        refreshGuidedBlips();
        const auto& st = g_guided.steps[g_guided.stepIndex];
        hudHint(st.title.c_str(), st.action.c_str(), 6.0f);
    } else {
        showNotification("Guided Journey complete! Deactivating route.");
        guidedStop();
    }
}

void guidedPrevStep() {
    if (!g_guided.active || g_guided.stepIndex <= 0) return;
    stopAutoDrive();
    --g_guided.stepIndex;
    g_guided.arrivalNotified = false;
    refreshGuidedBlips();
}

void guidedPauseToggle() {
    if (!g_guided.active) return;
    g_guided.paused = !g_guided.paused;
    if (g_guided.paused) stopAutoDrive();
    refreshGuidedBlips();
    showNotification(g_guided.paused ? "Guided Journey: PAUSED / HELD" : "Guided Journey: RESUMED");
}

void guidedStop() {
    if (!g_guided.active) return;
    stopAutoDrive();
    clearGuidedBlips();
    g_guided = ActiveGuidedJourney{};
    showNotification("Guided Journey: Stopped");
}

void guidedPrepareStep() {
    if (!g_guided.active) return;
    const auto& st = g_guided.steps[g_guided.stepIndex];
    if (st.needsNight || kGuidedJourneys[g_guided.defIndex].needsNight) {
        CLOCK::SET_CLOCK_TIME(22, 0, 0, FALSE);
        g_flow.clockHour = 22;
        showNotification("Journey Mod: Clock set to 22:00 (Night) for this step!");
    } else {
        hudHint(st.title.c_str(), st.action.c_str(), 6.0f);
    }
}

void guidedTeleportStep() {
    if (!g_guided.active || g_guided.stepIndex >= static_cast<int>(g_guided.steps.size())) return;
    const auto& st = g_guided.steps[g_guided.stepIndex];
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(me, FALSE);
    Entity target = veh.valid() ? veh : me;
    ENTITY::FREEZE_ENTITY_POSITION(target, TRUE);
    ENTITY::SET_ENTITY_COORDS(target, Vector3{st.x, st.y, 180.0f, 0.0f}, FALSE, FALSE, FALSE, TRUE, 0.0f);
    WAIT(250);
    alignas(16) float outZ[4] = {};
    alignas(16) float outN[4] = {};
    float fz = 35.0f;
    static const float kH[] = {600.0f, 300.0f, 150.0f, 80.0f, 40.0f};
    for (int t = 0; t < 6; ++t) {
        bool ok = false;
        for (float h : kH) {
            if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{st.x, st.y, h, 0.0f},
                    reinterpret_cast<Any>(outZ), reinterpret_cast<Any>(outN)) &&
                outZ[0] > -50.0f && outZ[0] < 1500.0f) {
                fz = outZ[0] + 1.4f; ok = true; break;
            }
        }
        if (ok) break;
        WAIT(100);
    }
    ENTITY::SET_ENTITY_COORDS(target, Vector3{st.x, st.y, fz, 0.0f}, FALSE, FALSE, FALSE, TRUE, 0.0f);
    ENTITY::FREEZE_ENTITY_POSITION(target, FALSE);
    hudHint(st.title.c_str(), st.action.c_str(), 6.0f);
}

void guidedAutoDriveStep() {
    if (!g_guided.active || g_guided.stepIndex >= static_cast<int>(g_guided.steps.size())) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    Vehicle veh = me.valid() ? PED::GET_VEHICLE_PED_IS_USING(me, FALSE) : Vehicle{};
    if (!veh.valid()) { guidedTeleportStep(); return; }
    const auto& st = g_guided.steps[g_guided.stepIndex];
    Vector3 dest{st.x, st.y, g_app.playerPos.z, 0.0f};
    alignas(16) Vector3 road{};
    alignas(16) float rh[4] = {};
    if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(dest, reinterpret_cast<Any>(&road),
            reinterpret_cast<Any>(rh), 1, 3.0f, FALSE) && (road.x != 0.0f || road.y != 0.0f)) {
        dest = road;
    }
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me, veh, dest, g_app.cfg.autoDriveSpeed, 0, 0, 0x104087, 10.0f, -1.0f);
    g_guided.autoDriving = true;
    showNotification("Guided Journey: Auto-Driving to current step!");
}

void guidedTick() {
    if (!g_guided.active || g_guided.paused || !g_app.playerValid) return;
    const auto& st = g_guided.steps[g_guided.stepIndex];
    float d = dist2D(g_app.playerPos.x, g_app.playerPos.y, st.x, st.y);
    if (g_guided.autoDriving && d <= 20.0f) {
        g_guided.autoDriving = false;
        Ped me = PLAYER::PLAYER_PED_ID();
        if (me.valid()) TASK::CLEAR_PED_TASKS(me, TRUE, FALSE);
    }
    if (d <= 18.0f && !g_guided.arrivalNotified) {
        g_guided.arrivalNotified = true;
        hudHint(st.title.c_str(), st.action.c_str(), 8.0f);
    }
}

void drawGuidedJourneyHud() {
    if (!g_guided.active || !g_app.cfg.showHud || !g_app.playerValid || !gameInView()) return;
    const auto& def = kGuidedJourneys[g_guided.defIndex];
    const auto& st = g_guided.steps[g_guided.stepIndex];

    const float dx = st.x - g_app.playerPos.x;
    const float dy = st.y - g_app.playerPos.y;
    const float dist = std::sqrt(dx * dx + dy * dy);
    const char* dir = compassDir(dx, dy);

    // 3D world beacon on current step
    if (g_app.cfg.beaconMode != BEACON_OFF && dist <= 550.0f) {
        alignas(16) float sx[4] = {}, sy[4] = {};
        if (GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(Vector3{st.x, st.y, g_app.playerPos.z + 1.8f, 0.0f},
                reinterpret_cast<Any>(sx), reinterpret_cast<Any>(sy)) &&
            sx[0] > 0.03f && sx[0] < 0.97f && sy[0] > 0.03f && sy[0] < 0.94f) {
            char tag[96];
            std::snprintf(tag, sizeof(tag), "STEP %d/%zu: %.28s (%.0fm)",
                          g_guided.stepIndex + 1, g_guided.steps.size(), st.title.c_str(), dist);
            float tw = getTextWidth(tag, 0.0145f);
            float bw = (tw < 0.08f ? 0.08f : tw) + 0.018f;
            drawRect(sx[0] - bw * 0.5f, sy[0] - 0.013f, bw, 0.026f, 0x0A0E1AE2u);
            drawRect(sx[0] - bw * 0.5f, sy[0] - 0.013f, 0.0035f, 0.026f, 0xFFD95AFFu);
            drawText(tag, sx[0], sy[0] - 0.008f, 0.0145f, 0xFFD95AFFu, 1);
        }
    }

    const float x = 0.695f, y = 0.032f, w = 0.285f;
    const float h = st.code.empty() ? 0.168f : 0.198f;
    const uint32_t accent = g_guided.paused ? 0x94A3B8FFu : 0xFF66B2FFu;

    drawGradient(x, y, w, h, 0x0B101CEEu, 0x131B2EE6u, 0, 0.010f, 0.0f);
    drawRect(x, y, 0.005f, h, accent);

    char hdr[96];
    std::snprintf(hdr, sizeof(hdr), "GUIDED JOURNEY [%s]  STEP %d/%zu",
                  g_guided.paused ? "PAUSED" : "ACTIVE", g_guided.stepIndex + 1, g_guided.steps.size());
    drawText(hdr, x + 0.013f, y + 0.009f, 0.014f, accent, 0);

    char dstr[32];
    if (dist >= 1000.0f) std::snprintf(dstr, sizeof(dstr), "%.2f km %s", dist / 1000.0f, dir);
    else std::snprintf(dstr, sizeof(dstr), "%.0f m %s", dist, dir);
    drawText(dstr, x + w - 0.010f, y + 0.009f, 0.015f, 0xFFFFFFFFu, 2);

    char title[72];
    std::snprintf(title, sizeof(title), "%.44s", st.title.c_str());
    drawText(title, x + 0.013f, y + 0.032f, 0.019f, 0xFFFFFFFFu, 0);

    // Progress bar across journey steps
    float frac = static_cast<float>(g_guided.stepIndex + 1) / static_cast<float>(g_guided.steps.size());
    drawRect(x + 0.013f, y + 0.060f, w - 0.026f, 0.005f, 0x1E293BFFu);
    drawRect(x + 0.013f, y + 0.060f, (w - 0.026f) * frac, 0.005f, 0xFFD95AFFu);

    float cy = y + 0.072f;
    if (!st.code.empty()) {
        drawRect(x + 0.013f, cy, w - 0.026f, 0.026f, 0x3A2A08E0u);
        char cb[80];
        std::snprintf(cb, sizeof(cb), "STEP CODE:  %s", st.code.c_str());
        drawText(cb, x + 0.020f, cy + 0.004f, 0.0165f, 0xFFD95AFFu, 0);
        cy += 0.031f;
    }

    char act1[96], act2[96];
    std::snprintf(act1, sizeof(act1), "DO: %.58s", st.action.c_str());
    drawText(act1, x + 0.013f, cy, 0.0138f, 0xE2E8F0FFu, 0);

    if (g_guided.stepIndex + 1 < static_cast<int>(g_guided.steps.size())) {
        std::snprintf(act2, sizeof(act2), "NEXT: %.52s", g_guided.steps[g_guided.stepIndex + 1].title.c_str());
        drawText(act2, x + 0.013f, cy + 0.023f, 0.0128f, 0x7DD3FCFFu, 0);
    } else {
        std::snprintf(act2, sizeof(act2), "FINAL STEP of %s", def.name);
        drawText(act2, x + 0.013f, cy + 0.023f, 0.0128f, 0x4ADE80FFu, 0);
    }

    drawText("F9:Pause  F10:Go  PgDn:Next Step  PgUp:Prev  F8:Menu", x + 0.013f, y + h - 0.023f, 0.0122f, 0x94A3B8FFu, 0);
}

}  // namespace jm
