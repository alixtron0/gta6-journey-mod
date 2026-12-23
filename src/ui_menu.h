#pragma once
#include <windows.h>
#include <vector>

namespace jm {

constexpr int kTabCount = 5;

enum MenuTab : int {
    TAB_MAP      = 0,
    TAB_MISSIONS = 1,
    TAB_SAFES    = 2,
    TAB_NEARBY   = 3,
    TAB_SETTINGS = 4
};

struct MenuActionReq {
    int type = 0;  // 0 none, 1 activate, 2 teleport, 3 autodrive, 4 pause/resume, 5 deactivate, 6 complete, 7 reload, 8 prepare
    int poiIndex = -1;
};

struct MenuState {
    int tab = TAB_MAP;
    int sel = 0;
    int scroll = 0;
    int missionFilter = 0;  // MissionFilter
    int nearbyFilter = -1;  // -1 = All, 0..8 = specific category
    std::vector<int> listIndices;
    bool listDirty = true;
    MenuActionReq pending;
};

extern MenuState g_menu;

void menuOpen();
void menuClose();
void menuToggle();
void menuRebuildList();
void menuHandleKey(DWORD key, BOOL isUp);
void menuProcessPending();
void menuDraw();

}  // namespace jm
