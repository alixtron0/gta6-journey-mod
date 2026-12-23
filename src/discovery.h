#pragma once
#include <cstdint>

namespace jm {

enum DiscoveryMode : int {
    DISC_ALL_HIDDEN = 0,  // Default: Hidden Cars, Cards, Safes, Loot, Stashes, Weapons, Side Missions
    DISC_HIGH_VALUE = 1,  // Only Side Missions, Safes/Vaults, Hidden Cars, Cards, Unique Weapons
    DISC_OFF        = 2   // Disabled (minimap markers still work)
};

struct DiscoveryAlert {
    bool active = false;
    int poiIndex = -1;
    uint64_t shownMs = 0;
    uint64_t expiresMs = 0;
};

extern DiscoveryAlert g_discovery;

void discoveryTick();
void discoveryMarkCurrent();
void discoveryDismissCurrent();
void drawDiscoveryAlert();

const char* discoveryModeName(int m);
const char* discoveryModeDesc(int m);

}  // namespace jm
