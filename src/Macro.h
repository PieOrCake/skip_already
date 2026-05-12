#pragma once
#include <string>
#include <vector>
#include <filesystem>
#include "mumble/Mumble.h"
#include "MapData.h"

struct ClickEvent {
    float relX;    // click X as fraction of window width (0.0–1.0)
    float relY;    // click Y as fraction of window height (0.0–1.0)
    int   delayMs; // milliseconds to wait before sending this click
};

struct Macro {
    std::string            name;
    Vector3                position;       // MumbleLink world coords at recording time
    float                  proximityRadius = 200.0f; // trigger distance in GW2 units
    std::vector<ClickEvent> clicks;
    int                    repeatCount = 1; // >1 for Mystic Forge
    bool                   enabled          = true;
    uint32_t               mapId            = 0;
    bool                   interactTrigger  = false;
};

// Global macro list — owned by Macro.cpp
extern std::vector<Macro> g_Macros;

void LoadMacros(const std::filesystem::path& path);
void SaveMacros(const std::filesystem::path& path);
