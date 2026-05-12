#pragma once
#include "nexus/Nexus.h"
#include "mumble/Mumble.h"
#include "Config.h"

extern AddonAPI_t*   APIDefs;
extern Mumble::Data* g_MumbleLink;
extern HWND          g_GameHwnd;

void SA_SaveMacros();
void SA_SaveConfig();

// Set to true while the settings key-picker is waiting for a keypress.
// Read by Interact_WndProc in dllmain; written by UI settings panel.
extern bool g_CapturingInteractKey;
