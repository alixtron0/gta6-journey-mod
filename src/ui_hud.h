#pragma once
#include <cstdint>

namespace jm {

void jmToast(const char* text, uint32_t accent = 0x5DD5F0FFu, uint64_t durationMs = 2200);
void drawHudOverlays();

}  // namespace jm
