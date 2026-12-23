#pragma once
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace jm {

enum PoiStatus : int {
    PS_READY_NEAR = 0,  // Unlocked & ready: go near and it activates automatically
    PS_NEEDS_PREP = 1,  // Unlocked, needs extra step (night time, phone/WAiNK, wanted, menu prep)
    PS_LOCKED     = 2,  // Locked behind a later story chapter
    PS_DONE       = 3   // Already completed in live save Story Flow or marked done
};

enum TriggerKind : int {
    TRIG_WALK_NEAR    = 0,  // Approach spot to trigger automatically
    TRIG_NIGHT_ONLY   = 1,  // Requires nighttime (21:00 - 05:00)
    TRIG_PHONE_WAINK  = 2,  // Read flyer / scan QR with WAiNK / call contact / wait for text
    TRIG_WANTED_CAPRI = 3,  // Get 1-2 star wanted level in downtown Capri & surrender
    TRIG_DYNAMIC_VAULT = 4  // Bank vault / dynamic robbery (intimidate staff or hack)
};

enum MissionFilter : int {
    MFILT_GUIDED      = 0,  // Default: 15 Step-by-Step Guided Side-Mission Journeys
    MFILT_ALL         = 1,
    MFILT_READY_NEAR  = 2,
    MFILT_NEEDS_PREP  = 3,
    MFILT_LOCKED      = 4,
    MFILT_DONE        = 5,
    MFILT_LIVE_FLOW   = 6
};

enum MapStatusFilter : int {
    MSFILT_INCOMPLETE = 0,  // Default: hides Done & Locked future-chapter spots
    MSFILT_READY_ONLY = 1,  // Only spots you can walk up and trigger right now
    MSFILT_PREP_ONLY  = 2,  // Only spots needing Night/Phone/Prep
    MSFILT_ALL        = 3   // Everything including Done and Locked
};

struct FlowEntry {
    uint32_t node = 0;
    const char* title = "";
    const char* kind = "";
    int chapter = 1;
    bool selfStart = false;
    bool isActive = false;
    bool isFinished = false;
};

struct PoiEval {
    PoiStatus status = PS_READY_NEAR;
    TriggerKind trig = TRIG_WALK_NEAR;
    int reqChapter = 1;
    bool inFlowActive = false;
    bool doneInSave = false;
    char badge[32] = {};
    char reason[192] = {};
};

struct LiveFlowSnapshot {
    bool supported = false;
    bool valid = false;
    bool inMission = false;
    int currentChapter = 1;
    int clockHour = 12;
    int activeCount = 0;
    int finishedCount = 0;
    std::unordered_set<uint32_t> activeNodes;
    std::unordered_set<uint32_t> finishedNodes;
    std::vector<FlowEntry> flowMissions;
};

extern LiveFlowSnapshot g_flow;

void storySyncTick(bool force = false);
void storyClassifyAllPois();
struct TitleFlow { int matched = 0; int finished = 0; int active = 0; bool lastFinished = false; };
TitleFlow storyTitleFlow(const char* title);
bool storyTitleDone(const char* title);
const char* storyTitleOfPoi(int poiIndex);
bool storyForceStartTitle(const char* title);
PoiEval evaluatePoi(int poiIndex);
void preparePoiCondition(int poiIndex);

const char* missionFilterName(int f);
const char* missionFilterDesc(int f);
const char* mapStatusFilterName(int f);
const char* mapStatusFilterDesc(int f);

}  // namespace jm
