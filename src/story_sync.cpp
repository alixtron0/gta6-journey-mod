#include "types_data.h"
#include "story_sync.h"
#include "storylist.h"
#include "data_loader.h"
#include "mission_ctrl.h"
#include "ui_hud.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace jm {

LiveFlowSnapshot g_flow;
static ULONGLONG g_lastSyncMs = 0;

static bool containsCI(const std::string& hay, const char* needle) {
    if (!needle || !needle[0]) return false;
    const size_t nlen = std::strlen(needle);
    if (hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
        size_t j = 0;
        while (j < nlen && std::tolower(static_cast<unsigned char>(hay[i + j])) ==
                           std::tolower(static_cast<unsigned char>(needle[j]))) {
            ++j;
        }
        if (j == nlen) return true;
    }
    return false;
}

static int parseRequiredChapter(const std::string& name, const std::string& desc) {
    // Explicit known side-mission chapters from GTA VI progression
    if (containsCI(name, "Unknown Stuntman")) return 3;
    if (containsCI(name, "Defeat Satan")) return 2;
    if (containsCI(name, "UFO Abduction")) return 2;
    if (containsCI(name, "Gellhorn's Missing")) return 2;
    if (containsCI(name, "Evergreen Cabin")) return 2;

    for (const char* tag : {"chapter 5", "chapter 4", "chapter 3", "chapter 2"}) {
        if (containsCI(desc, tag)) return tag[8] - '0';
    }
    return 1;
}

static TriggerKind detectTriggerKind(const Poi& poi) {
    const std::string& n = poi.name;
    const std::string& d = poi.desc;
    if (containsCI(n, "Capri Cops")) return TRIG_WANTED_CAPRI;
    if (containsCI(n, "Defeat Satan") || containsCI(n, "No Paws") ||
        containsCI(d, "at night") || containsCI(d, "late at night") ||
        containsCI(d, "nighttime") || containsCI(d, "midnight")) {
        return TRIG_NIGHT_ONLY;
    }
    if (containsCI(n, "Skunk Apeology") || containsCI(n, "Final Flush") ||
        containsCI(n, "McKittrick") || containsCI(n, "Bring Out the Chimp") ||
        containsCI(n, "Sisters of the Sea") || containsCI(d, "WAiNK") ||
        containsCI(d, "call him") || (containsCI(d, "wait for") && containsCI(d, "message"))) {
        return TRIG_PHONE_WAINK;
    }
    if (poi.cat == CAT_SAFES_VAULTS && poi.code.empty() &&
        (containsCI(poi.subType, "Bank") || containsCI(n, "Bank") || containsCI(d, "vault"))) {
        return TRIG_DYNAMIC_VAULT;
    }
    return TRIG_WALK_NEAR;
}

// Maps side-mission POI names to their matching kStory title keyword
static const char* storyMatchTitle(const std::string& poiName) {
    if (containsCI(poiName, "Skunk Apeology")) return "Skunk Apeology 101";
    if (containsCI(poiName, "Final Flush")) return "The Final Flush";
    if (containsCI(poiName, "Retest Freddie")) return "Retest Freddie's Defenses";
    if (containsCI(poiName, "McKittrick")) return "Aerial Application";
    if (containsCI(poiName, "Gellhorn's Missing")) return "Missing Person";
    if (containsCI(poiName, "UFO Abduction")) return "Non-Disclosure Agreement";
    if (containsCI(poiName, "Bring Out the Chimp")) return "Bring Out the Chimp";
    if (containsCI(poiName, "Sisters of the Sea")) return "VC Oceanarium";
    if (containsCI(poiName, "Unknown Stuntman")) return "The Unknown Stuntman";
    return nullptr;
}

void storyClassifyAllPois() {
    for (auto& poi : g_app.pois) {
        poi.reqChapter = parseRequiredChapter(poi.name, poi.desc);
        poi.trigKind = static_cast<int>(detectTriggerKind(poi));
    }
}

static void parseHexIdsInto(const char* text, std::unordered_set<uint32_t>& out) {
    out.clear();
    if (!text) return;
    const char* p = text;
    // Skip header lines ("program ...", "runner ...")
    while (*p) {
        const char* eol = std::strchr(p, '\n');
        size_t len = eol ? static_cast<size_t>(eol - p) : std::strlen(p);
        if (std::strncmp(p, "program ", 8) != 0 && std::strncmp(p, "runner ", 7) != 0 &&
            std::strncmp(p, "(listed ", 8) != 0) {
            const char* cur = p;
            const char* end = p + len;
            while (cur < end) {
                while (cur < end && (*cur == ' ' || *cur == '\t' || *cur == '\r')) ++cur;
                const char* tok = cur;
                while (cur < end && std::isxdigit(static_cast<unsigned char>(*cur))) ++cur;
                if (cur - tok == 8 && (cur == end || *cur == ' ' || *cur == '\r' || *cur == '\t')) {
                    uint32_t id = static_cast<uint32_t>(std::strtoul(tok, nullptr, 16));
                    if (id != 0) out.insert(id);
                } else {
                    while (cur < end && *cur != ' ' && *cur != '\t') ++cur;
                }
            }
        }
        if (!eol) break;
        p = eol + 1;
    }
}

void storySyncTick(bool force) {
    if (!g_app.playerValid) return;
    ULONGLONG now = GetTickCount64();
    if (!force && now - g_lastSyncMs < 6000) return;
    g_lastSyncMs = now;

    g_flow.clockHour = CLOCK::GET_CLOCK_HOURS();
    g_flow.supported = gameStoryKnown();
    if (!g_flow.supported) {
        g_flow.valid = false;
        return;
    }

    VhFlow st{};
    if (!getFlowState(&st)) {
        g_flow.valid = false;
        return;
    }
    g_flow.inMission = !st.ticking;

    static uint32_t actBuf[5000];
    int nAct = getFlowActiveNodes(actBuf, 5000);
    g_flow.activeNodes.clear();
    if (nAct > 0) {
        int lim = nAct > 5000 ? 5000 : nAct;
        for (int i = 0; i < lim; ++i) g_flow.activeNodes.insert(actBuf[i]);
    }
    g_flow.activeCount = static_cast<int>(g_flow.activeNodes.size());

    static char finBuf[262144];
    finBuf[0] = '\0';
    if (flowRun("finished 30000", finBuf, sizeof(finBuf)) != 0) {
        parseHexIdsInto(finBuf, g_flow.finishedNodes);
        static bool loggedTrunc = false;
        const char* cut = std::strstr(finBuf, "(listed ");
        if (cut && !loggedTrunc) {
            loggedTrunc = true;
            char line[96];
            std::snprintf(line, sizeof(line), "%.90s", cut);
            logMsg("Story flow finished list was cut: %s", line);
        }
    }
    g_flow.finishedCount = static_cast<int>(g_flow.finishedNodes.size());

    // Infer current chapter from highest active or finished Story mission node
    int maxCh = 1;
    g_flow.flowMissions.clear();
    for (const StoryMission& m : kStory) {
        const bool isAct = g_flow.activeNodes.count(m.node) > 0;
        const bool isFin = g_flow.finishedNodes.count(m.node) > 0;
        if ((isAct || isFin) && std::strcmp(m.kind, "Story") == 0 && m.chapter > maxCh) {
            maxCh = m.chapter;
        }
        if (m.title && m.title[0] && (isAct || isFin)) {
            g_flow.flowMissions.push_back({m.node, m.title, m.kind, m.chapter, m.selfStart, isAct, isFin});
        }
    }
    // Sort flow missions: Active offers first, then highest chapter / newest finished
    std::sort(g_flow.flowMissions.begin(), g_flow.flowMissions.end(), [](const FlowEntry& a, const FlowEntry& b) {
        if (a.isActive != b.isActive) return a.isActive;
        if (a.chapter != b.chapter) return a.chapter > b.chapter;
        return std::strcmp(a.title, b.title) < 0;
    });

    g_flow.currentChapter = maxCh;
    g_flow.valid = true;
}

TitleFlow storyTitleFlow(const char* title) {
    TitleFlow r;
    int lastOrder = -1;
    bool lastFin = false;
    for (const StoryMission& m : kStory) {
        if (!m.title || std::strcmp(m.title, title) != 0) continue;
        ++r.matched;
        const bool fin = g_flow.finishedNodes.count(m.node) > 0;
        if (fin) ++r.finished;
        if (g_flow.activeNodes.count(m.node)) ++r.active;
        if (m.order > lastOrder) { lastOrder = m.order; lastFin = fin; }
    }
    r.lastFinished = lastFin;
    return r;
}

const char* storyTitleOfPoi(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return nullptr;
    const char* t = storyMatchTitle(g_app.pois[poiIndex].name);
    if (!t || storyTitleFlow(t).matched == 0) return nullptr;
    return t;
}

// Re-opens a mission's first story node with the game's own flow jump, even when it is already finished
bool storyForceStartTitle(const char* title) {
    if (!title || !title[0]) return false;
    if (!g_flow.valid) { jmToast("Story flow not readable right now", 0xF87171FFu); return false; }
    if (g_flow.inMission) { jmToast("Finish or leave your current mission first", 0xF87171FFu); return false; }
    uint32_t node = 0;
    int best = 1 << 30;
    for (const StoryMission& m : kStory) {
        if (m.title && std::strcmp(m.title, title) == 0 && m.order < best) { best = m.order; node = m.node; }
    }
    if (!node) return false;
    char line[96];
    std::snprintf(line, sizeof(line), "jump %08X timeout=6000", node);
    static char out[4096];
    out[0] = '\0';
    const int ok = flowRun(line, out, sizeof(out));
    logMsg("Force start '%s' via '%s' -> %d: %.400s", title, line, ok, out);
    storySyncTick(true);
    jmToast(ok ? "Story jump sent: the mission should be available again" : "Story jump refused (see JourneyMod.log)",
            ok ? 0x4ADE80FFu : 0xF87171FFu, 3500);
    return ok != 0;
}

bool storyTitleDone(const char* title) {
    if (!g_flow.valid || !title || !title[0]) return false;
    const TitleFlow t = storyTitleFlow(title);
    return t.matched > 0 && t.finished > 0 && (t.active == 0 || t.lastFinished);
}

PoiEval evaluatePoi(int poiIndex) {
    PoiEval ev{};
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return ev;
    const Poi& poi = g_app.pois[poiIndex];
    ev.reqChapter = poi.reqChapter;
    ev.trig = static_cast<TriggerKind>(poi.trigKind);

    if (g_app.forcedIds.count(poi.id)) {
        ev.status = PS_READY_NEAR;
        std::snprintf(ev.badge, sizeof(ev.badge), "[FORCED]");
        std::snprintf(ev.reason, sizeof(ev.reason), "Forced by you: Done / Locked / prep rules are ignored for this target.");
        return ev;
    }

    // Check live Story Flow status if this POI matches a known mission in kStory
    if (g_flow.valid) {
        const char* matchTitle = storyMatchTitle(poi.name);
        if (matchTitle) {
            const TitleFlow t = storyTitleFlow(matchTitle);
            if (t.active > 0) ev.inFlowActive = true;
            if (storyTitleDone(matchTitle)) ev.doneInSave = true;
        }
    }

    // 1. Done check (either live save Story Flow or manual completion)
    if (poi.completed || ev.doneInSave) {
        ev.status = PS_DONE;
        std::snprintf(ev.badge, sizeof(ev.badge), ev.doneInSave ? "[DONE:SAVE]" : "[DONE]");
        std::snprintf(ev.reason, sizeof(ev.reason), ev.doneInSave
            ? "Already completed in your live save (detected from GTA VI Story Flow)."
            : "Marked completed in JourneyMod_progress.txt.");
        return ev;
    }

    // 2. Chapter lock check
    if (g_flow.valid && ev.reqChapter > g_flow.currentChapter && !ev.inFlowActive) {
        ev.status = PS_LOCKED;
        std::snprintf(ev.badge, sizeof(ev.badge), "[LOCKED Ch.%d]", ev.reqChapter);
        std::snprintf(ev.reason, sizeof(ev.reason), "Locked until Chapter %d (your live save is currently in Chapter %d).",
                      ev.reqChapter, g_flow.currentChapter);
        return ev;
    }

    // 3. Condition / Prep check
    const bool isNight = (g_flow.clockHour >= 21 || g_flow.clockHour < 5);
    if (ev.trig == TRIG_NIGHT_ONLY && !isNight) {
        ev.status = PS_NEEDS_PREP;
        std::snprintf(ev.badge, sizeof(ev.badge), "[NIGHT ONLY]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Needs Night (21:00-05:00), game clock is %02d:00. Press [P] in menu to set Night 22:00!",
                      g_flow.clockHour);
        return ev;
    }
    if (ev.trig == TRIG_PHONE_WAINK) {
        ev.status = PS_NEEDS_PREP;
        std::snprintf(ev.badge, sizeof(ev.badge), "[PHONE/SCAN]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Needs interaction at spot: read flyer / scan QR with WAiNK, then call or wait for text.");
        return ev;
    }
    if (ev.trig == TRIG_WANTED_CAPRI) {
        ev.status = PS_NEEDS_PREP;
        std::snprintf(ev.badge, sizeof(ev.badge), "[1-2 STARS]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Needs 1-2 star wanted level in downtown Capri, then surrender to police to start.");
        return ev;
    }
    if (ev.trig == TRIG_DYNAMIC_VAULT) {
        ev.status = PS_NEEDS_PREP;
        std::snprintf(ev.badge, sizeof(ev.badge), "[VAULT/STAFF]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Dynamic vault: intimidate bank staff or hack manager terminal (no static code).");
        return ev;
    }

    // 4. Ready right now by going near!
    ev.status = PS_READY_NEAR;
    if (ev.inFlowActive) {
        std::snprintf(ev.badge, sizeof(ev.badge), "[GO NEAR*]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "LIVE in your Story Flow! Go near the location now to start automatically.");
    } else if (ev.trig == TRIG_NIGHT_ONLY) {
        std::snprintf(ev.badge, sizeof(ev.badge), "[GO NEAR]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Nighttime (%02d:00) active — ready now! Go near the spot to trigger.", g_flow.clockHour);
    } else {
        std::snprintf(ev.badge, sizeof(ev.badge), "[GO NEAR]");
        std::snprintf(ev.reason, sizeof(ev.reason),
                      "Available in Chapter %d — simply go near this spot to activate/collect.", g_flow.currentChapter);
    }
    return ev;
}

void preparePoiCondition(int poiIndex) {
    if (poiIndex < 0 || poiIndex >= static_cast<int>(g_app.pois.size())) return;
    PoiEval ev = evaluatePoi(poiIndex);
    const Poi& poi = g_app.pois[poiIndex];

    if (ev.status == PS_LOCKED) {
        char msg[120];
        std::snprintf(msg, sizeof(msg), "Locked until Chapter %d (save is Ch.%d)", ev.reqChapter, g_flow.currentChapter);
        jmToast(msg, 0xF87171FFu);
        return;
    }
    if (ev.trig == TRIG_NIGHT_ONLY && !(g_flow.clockHour >= 21 || g_flow.clockHour < 5)) {
        CLOCK::SET_CLOCK_TIME(22, 0, 0, FALSE);
        g_flow.clockHour = 22;
        activateMission(poiIndex);
        jmToast("Clock set to 22:00 (Night) & tracked", 0xFFD95AFFu);
        logMsg("Prepared Night condition (22:00) for %s", poi.name.c_str());
        return;
    }
    activateMission(poiIndex);
    jmToast(poi.name.c_str(), 0x5DD5F0FFu);
}

const char* missionFilterName(int f) {
    switch (f) {
        case MFILT_GUIDED:     return "GUIDED JOURNEYS (15)";
        case MFILT_ALL:        return "ALL SIDE POIs";
        case MFILT_READY_NEAR: return "READY (GO NEAR)";
        case MFILT_NEEDS_PREP: return "NEEDS PREP / PHONE / NIGHT";
        case MFILT_LOCKED:     return "LOCKED (FUTURE CHAPTER)";
        case MFILT_DONE:       return "ALREADY DONE";
        case MFILT_LIVE_FLOW:  return "LIVE SAVE STORY FLOW";
        default:               return "GUIDED JOURNEYS (15)";
    }
}

const char* missionFilterDesc(int f) {
    switch (f) {
        case MFILT_GUIDED:     return "GUIDED JOURNEYS: Multi-step side mission paths showing exact route & what to do!";
        case MFILT_ALL:        return "ALL: Shows every side mission spot with its live status badge from your save.";
        case MFILT_READY_NEAR: return "READY (GO NEAR): Only missions unlocked now that trigger simply by approaching.";
        case MFILT_NEEDS_PREP: return "NEEDS PREP: Missions needing Night time, Phone/WAiNK scan, or Wanted level.";
        case MFILT_LOCKED:     return "LOCKED: Missions requiring a higher Story Chapter than your live save.";
        case MFILT_DONE:       return "ALREADY DONE: Missions completed in your live save Story Flow or marked done.";
        case MFILT_LIVE_FLOW:  return "LIVE STORY FLOW: Direct view of active & finished story/side nodes in your save.";
        default:               return "";
    }
}

const char* mapStatusFilterName(int f) {
    switch (f) {
        case MSFILT_INCOMPLETE: return "AVAILABLE ONLY";
        case MSFILT_READY_ONLY: return "GO NEAR NOW ONLY";
        case MSFILT_PREP_ONLY:  return "NEEDS PREP ONLY";
        case MSFILT_ALL:        return "ALL (INCL. DONE/LOCKED)";
        default:                return "AVAILABLE ONLY";
    }
}

const char* mapStatusFilterDesc(int f) {
    switch (f) {
        case MSFILT_INCOMPLETE: return "AVAILABLE ONLY: Hides Done and future-Chapter Locked spots on map & minimap.";
        case MSFILT_READY_ONLY: return "GO NEAR NOW: Map shows only spots ready to trigger immediately by approaching.";
        case MSFILT_PREP_ONLY:  return "NEEDS PREP: Map shows only Night-only, Phone/WAiNK, Wanted or Vault spots.";
        case MSFILT_ALL:        return "ALL: Shows every enabled category marker including Done and Locked spots.";
        default:                return "";
    }
}

}  // namespace jm
