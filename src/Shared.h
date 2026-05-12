#pragma once
#include "nexus/Nexus.h"
#include "mumble/Mumble.h"

extern AddonAPI_t*   APIDefs;
extern Mumble::Data* g_MumbleLink;
extern HWND          g_GameHwnd;

void SA_SaveMacros();
