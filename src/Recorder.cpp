#include "Recorder.h"
#include "Shared.h"
#include "MapData.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <windowsx.h>

static std::atomic<bool> s_Active{false};
static std::mutex        s_Mutex;
static Macro  s_Current;
static std::chrono::steady_clock::time_point s_LastClickTime;

bool Recorder_IsActive() { return s_Active; }

void Recorder_Start()
{
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Current = {};
    if (g_MumbleLink) {
        s_Current.position = g_MumbleLink->AvatarPosition;
        s_Current.mapId    = g_MumbleLink->Context.MapID;
    }
    // Auto-label: "Map Name (x, z)" — overrides the empty placeholder name
    const std::string& mapName = MapData::GetMapName(s_Current.mapId);
    char buf[128];
    snprintf(buf, sizeof(buf), "%s (%.0f, %.0f)",
        mapName.c_str(),
        s_Current.position.X,
        s_Current.position.Z);
    s_Current.name = buf;   // user-supplied name param is ignored; label is auto-generated
    s_LastClickTime = std::chrono::steady_clock::now();
    s_Active        = true;
}

void Recorder_Stop()
{
    s_Active = false;
    std::lock_guard<std::mutex> lock(s_Mutex);
    if (!s_Current.clicks.empty())
        s_Current.clicks.pop_back(); // last click is always the Stop Recording button
    if (!s_Current.clicks.empty()) {
        // Reset all inter-click delays to 500ms — recorded timing reflects mouse speed,
        // not dialog progression speed. Users tune these in the editor as needed.
        for (int i = 1; i < (int)s_Current.clicks.size(); ++i)
            s_Current.clicks[i].delayMs = 500;
        g_Macros.push_back(std::move(s_Current));
    }
    s_Current = {};
}

void Recorder_Cancel()
{
    s_Active  = false;
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Current = {};
}

UINT Recorder_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!s_Active) return uMsg;
    if (uMsg != WM_LBUTTONDOWN) return uMsg;

    RECT rect = {};
    GetClientRect(hWnd, &rect);
    int winW = rect.right  - rect.left;
    int winH = rect.bottom - rect.top;
    if (winW <= 0 || winH <= 0) return uMsg;

    int x = GET_X_LPARAM(lParam);
    int y = GET_Y_LPARAM(lParam);

    auto now     = std::chrono::steady_clock::now();

    ClickEvent e;
    e.relX    = (float)x / (float)winW;
    e.relY    = (float)y / (float)winH;

    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        e.delayMs = s_Current.clicks.empty() ? 0
            : (int)std::chrono::duration_cast<std::chrono::milliseconds>(
                  now - s_LastClickTime).count();
        s_LastClickTime = now;
        s_Current.clicks.push_back(e);
    }

    return uMsg; // pass through — don't consume
}
