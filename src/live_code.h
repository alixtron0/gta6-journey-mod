#pragma once
#include <cstdint>

namespace jm {

struct LiveSafeCode {
    bool active = false;
    uint32_t safeId = 0;
    int digitCount = 0;
    char formatted[64] = {};
    uint64_t capturedMs = 0;
    uint64_t expiresMs = 0;
};

void liveCodeInit();
bool liveCodeGet(LiveSafeCode* out);
void liveCodeDismiss();

}  // namespace jm
