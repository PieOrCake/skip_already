#pragma once
#include <string>
#include <vector>
#include <filesystem>
#include "mumble/Mumble.h"

struct ClickEvent {
    float relX;    // click X as fraction of window width (0.0–1.0)
    float relY;    // click Y as fraction of window height (0.0–1.0)
    int   delayMs; // milliseconds to wait before sending this click
};

struct Macro {
    std::string            name;
    Vector3                position;       // MumbleLink world coords at recording time
    float                  proximityRadius = 1.6f; // trigger distance in MumbleLink metres (~NPC interaction range)
    std::vector<ClickEvent> clicks;
    int                    repeatCount    = 1;   // >1 for Mystic Forge
    int                    initialDelayMs = 500; // ms to wait after interact key before first click
    bool                   enabled          = true;
    uint32_t               mapId            = 0;
    bool                   interactTrigger  = false;
};

// Global macro list — owned by Macro.cpp
extern std::vector<Macro> g_Macros;

void LoadMacros(const std::filesystem::path& path);
void SaveMacros(const std::filesystem::path& path);
