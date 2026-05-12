#include "ProximityMonitor.h"
#include "Macro.h"
#include "Shared.h"
#include <vector>
#include <cmath>

static bool              s_Running      = false;
static int               s_Triggered    = -1;
static std::vector<bool> s_Dismissed;   // parallel to g_Macros
static std::vector<bool> s_WasInRange;  // tracks previous-frame state for reset

static float Distance(const Vector3& a, const Vector3& b)
{
    float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return std::sqrt(dx*dx + dy*dy + dz*dz);
}

void ProximityMonitor_Start() { s_Running = true; }
void ProximityMonitor_Stop()  { s_Running = false; s_Triggered = -1; }

int  ProximityMonitor_TriggeredIndex() { return s_Triggered; }

void ProximityMonitor_Dismiss(int idx)
{
    if (idx >= 0 && idx < (int)s_Dismissed.size())
        s_Dismissed[idx] = true;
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

        float dist = Distance(pos, m.position);
        bool  inRange = dist <= m.proximityRadius;

        if (!inRange && s_WasInRange[i]) {
            // Player left range — reset dismiss so it can trigger next time
            s_Dismissed[i] = false;
            if (s_Triggered == i) s_Triggered = -1;
        }

        if (inRange && !s_Dismissed[i] && s_Triggered == -1) {
            s_Triggered = i;
        }

        s_WasInRange[i] = inRange;
    }
}
