#pragma once
#include <cstdint>

namespace jm {

struct Poi;

void trackerTick();
void trackerClearAllBlips();
int trackerActiveBlipCount();

uint32_t trackerResolvePoiSprite(const Poi& poi);
uint32_t trackerResolveActiveSprite(bool isSafe);
uint32_t trackerResolveStepSprite();
uint32_t trackerResolvePickupSprite();

}  // namespace jm
