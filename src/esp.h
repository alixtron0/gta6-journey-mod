#pragma once

namespace jm {

enum EspMode : int {
    ESP_NEARBY      = 0,  // Active target + nearby POIs (<65m) with 3D boxes & pillars
    ESP_ACTIVE_ONLY = 1,  // Active target / Guided Journey step only
    ESP_WIDE        = 2,  // Wide 3D ESP (<120m)
    ESP_OFF         = 3   // Off
};

const char* espModeName(int m);
const char* espModeDesc(int m);
void espDrawAll();

}  // namespace jm
