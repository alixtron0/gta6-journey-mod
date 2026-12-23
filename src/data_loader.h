#pragma once
#include <string>

namespace jm {

void initPaths(HMODULE mod);
void logMsg(const char* fmt, ...);
void loadConfig();
void saveConfig();
void loadProgress();
void saveProgress();
bool loadPoiDatabase();
void resetProgress();

}  // namespace jm
