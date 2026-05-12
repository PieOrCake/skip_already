#include "ProximityMonitor.h"
#include "Macro.h"
#include "Shared.h"
#include "Navigator.h"
#include <vector>

static bool              s_Running      = false;
static int               s_Triggered    = -1;
static std::vector<bool> s_Dismissed;   // parallel to g_Macros
static std::vector<bool> s_WasInRange;  // tracks previous-frame state for reset

static float DistanceSq(const Vector3& a, const Vector3& b)
{
    float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return dx*dx + dy*dy + dz*dz;
}

void ProximityMonitor_Start() { s_Running = true; }
void ProximityMonitor_Stop()
{
    s_Running   = false;
    s_Triggered = -1;
    s_Dismissed.clear();
    s_WasInRange.clear();
}

int  ProximityMonitor_TriggeredIndex() { return s_Triggered; }

void ProximityMonitor_Dismiss(int idx)
{
    if (idx >= 0 && idx < (int)s_Dismissed.size())
        s_Dismissed[idx] = true;
    if (s_Triggered == idx)
        s_Triggered = -1;
}

void ProximityMonitor_OnMacroDeleted(int idx)
{
    if (idx >= 0 && idx < (int)s_Dismissed.size())
        s_Dismissed.erase(s_Dismissed.begin() + idx);
    if (idx >= 0 && idx < (int)s_WasInRange.size())
        s_WasInRange.erase(s_WasInRange.begin() + idx);
    if (s_Triggered == idx)
        s_Triggered = -1;
    else if (s_Triggered > idx)
        --s_Triggered;
}

void ProximityMonitor_Tick()
{
    if (!s_Running || !g_MumbleLink) return;

    // Resize state vectors to match g_Macros
    while (s_Dismissed.size()  < g_Macros.size()) s_Dismissed.push_back(false);
    while (s_WasInRange.size() < g_Macros.size()) s_WasInRange.push_back(false);

    Vector3 pos = g_MumbleLink->AvatarPosition;

    for (int i = 0; i < (int)g_Macros.size(); ++i) {
        auto& m = g_Macros[i];
        if (!m.enabled) continue;

        float distSq  = DistanceSq(pos, m.position);
        bool  inRange = distSq <= m.proximityRadius * m.proximityRadius;

        if (!inRange && s_WasInRange[i]) {
            // Player left range — reset dismiss so it can trigger next time
            s_Dismissed[i] = false;
            if (s_Triggered == i) s_Triggered = -1;
        }

        if (inRange && !s_Dismissed[i] && s_Triggered == -1) {
            s_Triggered = i;
            // Arriving at the navigated NPC cancels the compass
            if (Navigator_TargetIndex() == i)
                Navigator_Stop();
        }

        s_WasInRange[i] = inRange;
    }
}
