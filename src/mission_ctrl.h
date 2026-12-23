#pragma once

namespace jm {

void activateMission(int poiIndex);
void pauseMission();
void resumeMission();
void togglePauseMission();
void deactivateMission();
void completeMission();
void teleportToPoi(int poiIndex);
void autoDriveToPoi(int poiIndex);
void stopAutoDrive();
void unstickPlayer(bool silent = false);
void missionTick();
void missionCleanup();

}  // namespace jm
