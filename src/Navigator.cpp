#include "Navigator.h"
#include "Macro.h"
#include "Shared.h"
#include <atomic>

static std::atomic<int> s_TargetIndex{-1};

void Navigator_Start(int idx)
{
    s_TargetIndex = (idx >= 0 && idx < (int)g_Macros.size()) ? idx : -1;
}

void Navigator_Stop()  { s_TargetIndex = -1; }

bool Navigator_IsActive()
{
    return s_TargetIndex >= 0 && s_TargetIndex < (int)g_Macros.size();
}

int Navigator_TargetIndex() { return s_TargetIndex; }

bool Navigator_OnCorrectMap()
{
    if (!Navigator_IsActive() || !g_MumbleLink) return false;
    return g_MumbleLink->Context.MapID == g_Macros[s_TargetIndex].mapId;
}
