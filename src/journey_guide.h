#pragma once
#include <string>
#include <vector>

namespace jm {

struct JourneyStep {
    float x = 0.0f;
    float y = 0.0f;
    std::string title;
    std::string action;
    std::string code;
    bool needsNight = false;
    int blipId = 0;
};

struct GuidedJourneyDef {
    const char* id;
    const char* name;
    const char* matchKey;     // Keyword to match POIs in JourneyMod_data.tsv
    const char* storyTitle;   // Matching title in kStory for live save Done/Active check
    int reqChapter;
    bool needsNight;
    const char* summary;
};

struct ActiveGuidedJourney {
    bool active = false;
    bool paused = false;
    int defIndex = -1;
    int stepIndex = 0;
    bool arrivalNotified = false;
    bool autoDriving = false;
    std::vector<JourneyStep> steps;
};

constexpr int kGuidedJourneyCount = 15;
extern const GuidedJourneyDef kGuidedJourneys[kGuidedJourneyCount];
extern ActiveGuidedJourney g_guided;

void guidedStart(int defIndex);
void guidedNextStep();
void guidedPrevStep();
void guidedPauseToggle();
void guidedStop();
void guidedTeleportStep();
void guidedAutoDriveStep();
void guidedPrepareStep();
void guidedTick();
void drawGuidedJourneyHud();

// Evaluates live status of a guided journey from live save flow & clock
struct GuidedEval {
    int status = 0;  // PoiStatus
    char badge[32] = {};
    char reason[180] = {};
};
GuidedEval evaluateGuidedJourney(int defIndex);

}  // namespace jm
