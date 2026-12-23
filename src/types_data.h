#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_set>

#include "vicehook/main.h"
#include "vicehook/natives.h"

namespace jm {

constexpr int kCatCount = 9;

enum CatId : int {
    CAT_SIDE_MISSIONS = 0,
    CAT_SAFES_VAULTS  = 1,
    CAT_LOOT_SPOTS    = 2,
    CAT_HIDDEN_STASH  = 3,
    CAT_HIDDEN_CARS   = 4,
    CAT_WEAPONS_GEAR  = 5,
    CAT_HIDDEN_EVENTS = 6,
    CAT_COLLECTIBLES  = 7,
    CAT_ACTIVITIES    = 8
};

enum DisplayMode : int {
    MODE_OFF     = 0,
    MODE_NEARBY  = 1,
    MODE_CLOSEST = 2,
    MODE_ALL     = 3
};

enum SafePopupMode : int {
    SAFE_POPUP_ENTRY  = 0,  // Only when opening keypad / password entry at vault or door
    SAFE_POPUP_DOOR   = 1,  // On foot directly in front of safe/door (<= 12m)
    SAFE_POPUP_NEARBY = 2,  // Wide building proximity (<= 65m)
    SAFE_POPUP_OFF    = 3   // Disabled (view in menu only)
};

enum MapIconStyle : int {
    ICON_UNIQUE   = 0,  // Custom Journey Mod icons (journeymod_icons.ztd, or unique blips.ztd shapes)
    ICON_THEMATIC = 1,  // Verified GTA VI thematic shapes (chest, vault, gem, sports car, alien, card, trophy)
    ICON_DIAMONDS = 2   // Clean minimal colour-coded diamonds (never generic mission dots)
};

enum BeaconMode : int {
    BEACON_OFF         = 0,
    BEACON_ACTIVE_ONLY = 1,
    BEACON_ALL_NEARBY  = 2
};

enum MissionState : int {
    MS_IDLE   = 0,
    MS_ACTIVE = 1,
    MS_PAUSED = 2
};

struct CategoryMeta {
    const char* name;
    const char* desc;
    const char* spriteName;
    const char* customTex;
    uint32_t blipColour;
    uint32_t uiColor;
    int defaultMode;
};

struct Poi {
    std::string id;
    int cat = 0;
    float x = 0.0f;
    float y = 0.0f;
    std::string name;
    std::string subType;
    std::string code;
    std::string desc;
    int reqChapter = 1;
    int trigKind = 0;
    bool completed = false;
    int blipId = 0;
    uint32_t labelHash = 0;
};

struct ActiveMission {
    MissionState state = MS_IDLE;
    int poiIndex = -1;
    int blipId = 0;
    bool autoDriving = false;
    bool arrivalNotified = false;
    uint64_t startedMs = 0;
    uint64_t pausedAccumMs = 0;
    uint64_t pauseBeginMs = 0;
};

enum MenuKeyPreset : int {
    MKEY_ALT_J = 0,
    MKEY_F11   = 1,
    MKEY_F12   = 2,
    MKEY_HOME  = 3,
    MKEY_ALT_M = 4,
    MKEY_COUNT = 5
};

struct Config {
    bool masterEnabled = true;
    int catMode[kCatCount] = {
        MODE_ALL,     // Side Missions
        MODE_NEARBY,  // Safes & Vaults
        MODE_NEARBY,  // Loot Spots
        MODE_NEARBY,  // Hidden Stashes
        MODE_NEARBY,  // Hidden Cars
        MODE_NEARBY,  // Weapons & Gear
        MODE_CLOSEST, // Hidden Events
        MODE_NEARBY,  // Collectibles (Cards, Flamingos, Doubloons)
        MODE_OFF      // Activities
    };
    float scanRadius = 450.0f;
    int maxBlips = 50;
    int mapIconStyle = ICON_UNIQUE;
    int mapStatusFilter = 0;  // MapStatusFilter: 0=Available Only, 1=Ready Near, 2=Needs Prep, 3=All
    bool showCompleted = false;
    bool liveEntityRadar = true;
    bool showHud = true;
    bool showToasts = true;
    bool listShowDone = true;
    int beaconMode = BEACON_OFF;
    int safePopupMode = SAFE_POPUP_ENTRY;
    int discoveryMode = 2;       // 0=All Hidden, 1=High Value, 2=Off (quiet minimap-only default)
    float discoveryRange = 85.0f;
    float autoDriveSpeed = 24.0f;
    bool autoCompleteOnArrive = false;
    bool safesWithCodeOnly = true;
    int menuKeyPreset = MKEY_ALT_J;
};

struct AppState {
    HMODULE self = nullptr;
    std::string modDir;
    std::string dataDir;
    std::string iniPath;
    std::string dataPath;
    std::string progressPath;
    std::string logPath;

    Config cfg;
    std::vector<Poi> pois;
    std::unordered_set<std::string> completedIds;
    ActiveMission mission;
    std::unordered_set<std::string> forcedIds;

    Vector3 playerPos{};
    float playerHeading = 0.0f;
    bool playerValid = false;
    bool playerOnFoot = true;

    int nearestSafeIdx = -1;
    float nearestSafeDist = 99999.0f;
    bool passwordEntryActive = false;
    uint64_t passwordLatchUntilMs = 0;
    int passwordLatchedIdx = -1;

    bool customIconsLoaded = false;
    bool blipsDirty = true;
    bool blipsRebuild = false;
    bool menuOpen = false;
    int inputOwner = 0;
};

extern AppState g_app;
extern const CategoryMeta kCategories[kCatCount];

uint32_t joaat32(const char* s);
const char* modeName(int m);
const char* modeDesc(int m);
const char* safePopupModeName(int m);
const char* safePopupModeDesc(int m);
const char* iconStyleName(int m);
const char* iconStyleDesc(int m);
const char* beaconModeName(int m);
const char* beaconModeDesc(int m);
const char* menuKeyPresetName(int p);
const char* menuKeyPresetDesc(int p);
void refreshInputClaims();
float dist2D(float x1, float y1, float x2, float y2);
const char* compassDir(float dx, float dy);

}  // namespace jm
