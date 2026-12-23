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

// Action executed when pressing Enter on a Journey / Mission / Safe / Nearby item
enum RowActionMode : int {
    ACT_TRACK     = 0,
    ACT_TELEPORT  = 1,
    ACT_AUTODRIVE = 2,
    ACT_PREPARE   = 3,
    ACT_FORCE     = 4,
    ACT_MARKDONE  = 5,
    ACT_COUNT     = 6
};

struct MenuActionReq {
    int type = 0;
    int poiIndex = -1;
};

struct MenuState {
    int tab = TAB_MAP;
    int sel = 0;
    int scroll = 0;
    int missionFilter = 0;
    int nearbyFilter = -1;
    int rowAction = ACT_TRACK;
    std::vector<int> listIndices;
    bool listDirty = true;
    MenuActionReq pending;
};

extern MenuState g_menu;

void menuOpen();
void menuClose();
void menuToggle();
void menuRebuildList();
void menuBlockNavKeysThisFrame();
void menuHandleKey(DWORD key, BOOL isUp);
void menuProcessPending();
void menuDraw();
bool menuSelectedRowTracked();

}  // namespace jm
