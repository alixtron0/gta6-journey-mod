#include "types_data.h"
#include "data_loader.h"
#include "story_sync.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace jm {

AppState g_app;

// Verified non-dot GTA VI blips.ztd shapes + bespoke journeymod_icons.ztd texture slots
const CategoryMeta kCategories[kCatCount] = {
    {"Side Missions",  "Optional story & stranger side missions across Leonida.",
     "blip_new_item_star",                  "player_status_special_ability",          VH_MARKER_COLOUR_PINK,       0xFF66B2FFu, MODE_ALL},
    {"Safes & Vaults", "Locked safes, bank vaults, bunkers and keypad doors.",
     "blip_ambient_safe",                   "player_status_health",                   VH_MARKER_COLOUR_GOLD,       0xFFD147FFu, MODE_NEARBY},
    {"Loot Spots",     "Yellow loot boxes, SCOOP containers, treasures & watches.",
     "blip_ambient_treasure_chest",         "player_status_cash_bag",                 VH_MARKER_COLOUR_YELLOW,     0xFFE066FFu, MODE_NEARBY},
    {"Hidden Stashes", "Hidden packages, towable ATMs and Smash 'n' Grabs.",
     "blip_bag_jewelry",                    "player_status_jewelry_bag",              VH_MARKER_COLOUR_ORANGE,     0xFF9E44FFu, MODE_NEARBY},
    {"Hidden Cars",    "Rare, unique and standout vehicles parked around the map.",
     "blip_ambient_car_sports",             "player_status_vehicle",                  VH_MARKER_COLOUR_LIGHT_BLUE, 0x5DD5F0FFu, MODE_NEARBY},
    {"Weapons & Gear", "Unique weapons, hidden weapon pickups and clothing drops.",
     "blip_ambient_weapon_locker",          "player_status_danger",                   VH_MARKER_COLOUR_RED,        0xF25C66FFu, MODE_NEARBY},
    {"Hidden Events",  "Gang operations, secret encounters, Easter eggs & WAiNK.",
     "blip_activity_shooting_range_alien",  "player_status_overpowered_background_glow", VH_MARKER_COLOUR_PURPLE, 0xC490FFFFu, MODE_CLOSEST},
    {"Collectibles",   "Cocaine flamingos, cards, doubloons, meteorites & mags.",
     "blip_collectible_card",               "player_status_drug_bag",                 VH_MARKER_COLOUR_GREEN,      0x5CD678FFu, MODE_NEARBY},
    {"Activities",     "Stunt jumps, races, under-bridge flights and mini-games.",
     "blip_trophy",                         "player_status_oxygen",                   VH_MARKER_COLOUR_WHITE,      0xE2E8F0FFu, MODE_OFF}
};

uint32_t joaat32(const char* s) {
    uint32_t h = 0;
    for (; s && *s; ++s) {
        uint8_t c = static_cast<uint8_t>(*s);
        if (c >= 'A' && c <= 'Z') c = static_cast<uint8_t>(c + 32);
        h += c;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    return h + (h << 15);
}

const char* modeName(int m) {
    switch (m) {
        case MODE_OFF:     return "OFF";
        case MODE_NEARBY:  return "NEARBY";
        case MODE_CLOSEST: return "CLOSEST";
        case MODE_ALL:     return "ALL";
        default:           return "OFF";
    }
}

const char* modeDesc(int m) {
    switch (m) {
        case MODE_OFF:     return "OFF: Category hidden from map and minimap.";
        case MODE_NEARBY:  return "NEARBY: Shows spots inside your Scan Radius around you.";
        case MODE_CLOSEST: return "CLOSEST: Shows only the single nearest spot of this category.";
        case MODE_ALL:     return "ALL: Shows spots across the entire map (up to Max Blips).";
        default:           return "";
    }
}

const char* safePopupModeName(int m) {
    switch (m) {
        case SAFE_POPUP_ENTRY:  return "ENTRY MODE";
        case SAFE_POPUP_DOOR:   return "AT DOOR (<12m)";
        case SAFE_POPUP_NEARBY: return "NEARBY (<65m)";
        case SAFE_POPUP_OFF:    return "OFF";
        default:                return "ENTRY MODE";
    }
}

const char* safePopupModeDesc(int m) {
    switch (m) {
        case SAFE_POPUP_ENTRY:  return "ENTRY MODE: Pops up only when entering keypad/vault password (zero clutter).";
        case SAFE_POPUP_DOOR:   return "AT DOOR: Pops up whenever you stand on foot right in front of a safe/door.";
        case SAFE_POPUP_NEARBY: return "NEARBY: Pops up as you approach the building or room (<65m).";
        case SAFE_POPUP_OFF:    return "OFF: No automatic popup; check codes anytime in SAFES & CODES tab.";
        default:                return "";
    }
}

const char* iconStyleName(int m) {
    switch (m) {
        case ICON_UNIQUE:   return g_app.customIconsLoaded ? "JOURNEY CUSTOM (.ZTD)" : "JOURNEY UNIQUE";
        case ICON_THEMATIC: return "GTA VI THEMATIC";
        case ICON_DIAMONDS: return "CLEAN DIAMONDS";
        default:            return "JOURNEY UNIQUE";
    }
}

const char* iconStyleDesc(int m) {
    switch (m) {
        case ICON_UNIQUE:
            return g_app.customIconsLoaded
                ? "JOURNEY CUSTOM: 11 exclusive bespoke Journey Mod icons active from journeymod_icons.ztd!"
                : "JOURNEY UNIQUE: Unique non-dot shapes now; restart game once to activate bespoke journeymod_icons.ztd!";
        case ICON_THEMATIC:
            return "GTA VI THEMATIC: Glowing diamond, safe dial, treasure chest, gem, sports car, alien, cards & trophy.";
        case ICON_DIAMONDS:
            return "CLEAN DIAMONDS: Sharp colour-coded diamonds on map & minimap (zero mission dots).";
        default:
            return "";
    }
}

const char* beaconModeName(int m) {
    switch (m) {
        case BEACON_OFF:         return "OFF";
        case BEACON_ACTIVE_ONLY: return "ACTIVE TARGET";
        case BEACON_ALL_NEARBY:  return "ALL NEARBY";
        default:                 return "ACTIVE TARGET";
    }
}

const char* beaconModeDesc(int m) {
    switch (m) {
        case BEACON_OFF:         return "OFF: No floating 3D distance tags drawn over the game world.";
        case BEACON_ACTIVE_ONLY: return "ACTIVE TARGET: Shows a clean 3D floating tag only on your active destination.";
        case BEACON_ALL_NEARBY:  return "ALL NEARBY: Shows 3D floating tags on all enabled POIs within 120m.";
        default:                 return "";
    }
}

const char* menuKeyPresetName(int p) {
    switch (p) {
        case MKEY_ALT_J: return "Alt + J";
        case MKEY_F11:   return "F11";
        case MKEY_F12:   return "F12";
        case MKEY_HOME:  return "Home";
        case MKEY_ALT_M: return "Alt + M";
        default:         return "Alt + J";
    }
}

const char* menuKeyPresetDesc(int p) {
    switch (p) {
        case MKEY_ALT_J: return "Alt+J (Recommended): Zero conflict with VODKA, Kerosene (F4), SaveManager & GTA VI.";
        case MKEY_F11:   return "F11: Clean single-key toggle, unused by VODKA, larp, VIctory & darner.";
        case MKEY_F12:   return "F12: Clean single-key toggle (note: Steam overlay uses F12 if enabled).";
        case MKEY_HOME:  return "Home: Clean single-key toggle away from gameplay & F-keys.";
        case MKEY_ALT_M: return "Alt+M: Map/Missions combo, zero conflict with VODKA or trainers.";
        default:         return "";
    }
}

float dist2D(float x1, float y1, float x2, float y2) {
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    return std::sqrt(dx * dx + dy * dy);
}

const char* compassDir(float dx, float dy) {
    const float ang = std::atan2(dx, dy) * 57.2957795f;
    const float norm = ang < 0.0f ? ang + 360.0f : ang;
    static const char* kDirs[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return kDirs[static_cast<int>((norm + 22.5f) / 45.0f) & 7];
}

void initPaths(HMODULE mod) {
    g_app.self = mod;
    char buf[MAX_PATH] = {};
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (vh) GetModuleFileNameA(vh, buf, MAX_PATH);
    else GetModuleFileNameA(mod, buf, MAX_PATH);

    char* slash = std::strrchr(buf, '\\');
    if (slash) slash[1] = '\0';
    g_app.modDir = buf;
    g_app.dataDir = g_app.modDir + "JourneyMod\\";
    CreateDirectoryA(g_app.dataDir.c_str(), nullptr);

    g_app.iniPath = g_app.dataDir + "JourneyMod.ini";
    g_app.dataPath = g_app.dataDir + "JourneyMod_data.tsv";
    g_app.progressPath = g_app.dataDir + "JourneyMod_progress.txt";
    g_app.logPath = g_app.dataDir + "JourneyMod.log";
}

void logMsg(const char* fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    char vhLine[1100];
    std::snprintf(vhLine, sizeof(vhLine), "[JourneyMod] %s", msg);
    logLine(vhLine);

    if (g_app.logPath.empty()) return;
    FILE* f = std::fopen(g_app.logPath.c_str(), "a");
    if (!f) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::fprintf(f, "[%02u:%02u:%02u] %s\n", st.wHour, st.wMinute, st.wSecond, msg);
    std::fclose(f);
}

void loadConfig() {
    const char* p = g_app.iniPath.c_str();
    Config& c = g_app.cfg;
    c.masterEnabled = GetPrivateProfileIntA("General", "master_enabled", 1, p) != 0;
    c.scanRadius = static_cast<float>(GetPrivateProfileIntA("General", "scan_radius", 450, p));
    if (c.scanRadius < 150.0f) c.scanRadius = 150.0f;
    if (c.scanRadius > 3000.0f) c.scanRadius = 3000.0f;
    c.maxBlips = GetPrivateProfileIntA("General", "max_blips", 50, p);
    if (c.maxBlips < 15) c.maxBlips = 15;
    if (c.maxBlips > 140) c.maxBlips = 140;
    c.mapIconStyle = GetPrivateProfileIntA("General", "map_icon_style", ICON_UNIQUE, p);
    if (c.mapIconStyle < 0 || c.mapIconStyle > ICON_DIAMONDS) c.mapIconStyle = ICON_UNIQUE;
    c.mapStatusFilter = GetPrivateProfileIntA("General", "map_status_filter", MSFILT_INCOMPLETE, p);
    if (c.mapStatusFilter < 0 || c.mapStatusFilter > MSFILT_ALL) c.mapStatusFilter = MSFILT_INCOMPLETE;
    c.showCompleted = (c.mapStatusFilter == MSFILT_ALL);
    c.liveEntityRadar = GetPrivateProfileIntA("General", "live_entity_radar", 1, p) != 0;
    c.showHud = GetPrivateProfileIntA("HUD", "show_hud", 1, p) != 0;
    c.showToasts = GetPrivateProfileIntA("HUD", "show_toasts", 1, p) != 0;
    c.listShowDone = GetPrivateProfileIntA("Menu", "list_show_done", 1, p) != 0;
    c.beaconMode = GetPrivateProfileIntA("HUD", "beacon_mode", BEACON_OFF, p);
    if (c.beaconMode < 0 || c.beaconMode > BEACON_ALL_NEARBY) c.beaconMode = BEACON_OFF;
    c.safePopupMode = GetPrivateProfileIntA("HUD", "safe_popup_mode", SAFE_POPUP_ENTRY, p);
    if (c.safePopupMode < 0 || c.safePopupMode > SAFE_POPUP_OFF) c.safePopupMode = SAFE_POPUP_ENTRY;
    c.discoveryMode = GetPrivateProfileIntA("HUD", "discovery_mode", 2, p);
    if (c.discoveryMode < 0 || c.discoveryMode > 2) c.discoveryMode = 2;
    c.discoveryRange = static_cast<float>(GetPrivateProfileIntA("HUD", "discovery_range", 85, p));
    if (c.discoveryRange < 45.0f) c.discoveryRange = 45.0f;
    if (c.discoveryRange > 160.0f) c.discoveryRange = 160.0f;
    c.autoDriveSpeed = static_cast<float>(GetPrivateProfileIntA("Mission", "autodrive_speed", 24, p));
    c.autoCompleteOnArrive = GetPrivateProfileIntA("Mission", "auto_complete_arrive", 0, p) != 0;
    c.safesWithCodeOnly = GetPrivateProfileIntA("Menu", "safes_code_only", 1, p) != 0;
    c.menuKeyPreset = GetPrivateProfileIntA("Menu", "menu_key_preset", MKEY_ALT_J, p);
    if (c.menuKeyPreset < 0 || c.menuKeyPreset >= MKEY_COUNT) c.menuKeyPreset = MKEY_ALT_J;

    for (int i = 0; i < kCatCount; ++i) {
        char key[32];
        std::snprintf(key, sizeof(key), "cat_%d", i);
        int def = kCategories[i].defaultMode;
        int v = GetPrivateProfileIntA("Categories", key, def, p);
        if (v < 0 || v > MODE_ALL) v = def;
        c.catMode[i] = v;
    }
}

void saveConfig() {
    const char* p = g_app.iniPath.c_str();
    const Config& c = g_app.cfg;
    auto wi = [&](const char* sec, const char* k, int v) {
        char b[32];
        std::snprintf(b, sizeof(b), "%d", v);
        WritePrivateProfileStringA(sec, k, b, p);
    };
    wi("General", "master_enabled", c.masterEnabled ? 1 : 0);
    wi("General", "scan_radius", static_cast<int>(c.scanRadius));
    wi("General", "max_blips", c.maxBlips);
    wi("General", "map_icon_style", c.mapIconStyle);
    wi("General", "map_status_filter", c.mapStatusFilter);
    wi("General", "show_completed", c.showCompleted ? 1 : 0);
    wi("General", "live_entity_radar", c.liveEntityRadar ? 1 : 0);
    wi("HUD", "show_hud", c.showHud ? 1 : 0);
    wi("HUD", "show_toasts", c.showToasts ? 1 : 0);
    wi("Menu", "list_show_done", c.listShowDone ? 1 : 0);
    wi("HUD", "beacon_mode", c.beaconMode);
    wi("HUD", "safe_popup_mode", c.safePopupMode);
    wi("HUD", "discovery_mode", c.discoveryMode);
    wi("HUD", "discovery_range", static_cast<int>(c.discoveryRange));
    wi("Mission", "autodrive_speed", static_cast<int>(c.autoDriveSpeed));
    wi("Mission", "auto_complete_arrive", c.autoCompleteOnArrive ? 1 : 0);
    wi("Menu", "safes_code_only", c.safesWithCodeOnly ? 1 : 0);
    wi("Menu", "menu_key_preset", c.menuKeyPreset);
    for (int i = 0; i < kCatCount; ++i) {
        char key[32];
        std::snprintf(key, sizeof(key), "cat_%d", i);
        wi("Categories", key, c.catMode[i]);
    }
}

void loadProgress() {
    g_app.completedIds.clear();
    std::ifstream in(g_app.progressPath);
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (!line.empty()) g_app.completedIds.insert(line);
    }
    for (auto& poi : g_app.pois) poi.completed = g_app.completedIds.count(poi.id) > 0;
}

void saveProgress() {
    std::ofstream out(g_app.progressPath, std::ios::trunc);
    if (!out.is_open()) return;
    for (const auto& id : g_app.completedIds) out << id << "\n";
}

void resetProgress() {
    g_app.completedIds.clear();
    for (auto& poi : g_app.pois) poi.completed = false;
    saveProgress();
    g_app.blipsDirty = true;
}

bool loadPoiDatabase() {
    g_app.pois.clear();
    std::ifstream in(g_app.dataPath);
    if (!in.is_open()) {
        logMsg("Database not found: %s", g_app.dataPath.c_str());
        return false;
    }
    g_app.pois.reserve(8000);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty()) continue;
        std::string cols[8];
        size_t pos = 0;
        for (int i = 0; i < 8; ++i) {
            size_t tab = (i < 7) ? line.find('\t', pos) : std::string::npos;
            if (tab == std::string::npos) { cols[i] = line.substr(pos); break; }
            cols[i] = line.substr(pos, tab - pos);
            pos = tab + 1;
        }
        int cat = std::atoi(cols[1].c_str());
        if (cat < 0 || cat >= kCatCount) continue;
        Poi poi;
        poi.id = std::move(cols[0]);
        poi.cat = cat;
        poi.x = static_cast<float>(std::atof(cols[2].c_str()));
        poi.y = static_cast<float>(std::atof(cols[3].c_str()));
        poi.name = std::move(cols[4]);
        poi.subType = std::move(cols[5]);
        poi.code = std::move(cols[6]);
        poi.desc = std::move(cols[7]);
        poi.completed = g_app.completedIds.count(poi.id) > 0;
        g_app.pois.push_back(std::move(poi));
    }
    storyClassifyAllPois();
    logMsg("Loaded %zu POIs from %s", g_app.pois.size(), g_app.dataPath.c_str());
    return !g_app.pois.empty();
}

}  // namespace jm
