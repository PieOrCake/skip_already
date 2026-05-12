#include "MacroPlayer.h"
#include "Shared.h"
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <cstdio>

#define SA_LOG(fmt, ...) do { \
    char _buf[256]; \
    snprintf(_buf, sizeof(_buf), fmt, ##__VA_ARGS__); \
    if (APIDefs) APIDefs->Log(LOGL_DEBUG, "SkipAlready", _buf); \
} while(0)

static std::atomic<bool> s_Playing      { false };
static std::atomic<bool> s_Clicking     { false }; // true only while click loop is running
static std::atomic<bool> s_StopRequest  { false };
static std::atomic<int>  s_CurrentRepeat{ 0 };
static std::atomic<int>  s_TotalRepeats { 0 };

static std::mutex              s_SparkMutex;
static std::vector<SparkEntry> s_SparkQueue;

static float SparkNow()
{
    return std::chrono::duration<float>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void PlayThread(Macro macro, int initialDelayMs)
{
    s_TotalRepeats = macro.repeatCount;

    SA_LOG("[play] START macro='%s' clicks=%d repeat=%d initialDelay=%dms",
           macro.name.c_str(), (int)macro.clicks.size(), macro.repeatCount, initialDelayMs);

    if (initialDelayMs > 0) {
        SA_LOG("[play] sleeping initial delay %dms", initialDelayMs);
        std::this_thread::sleep_for(std::chrono::milliseconds(initialDelayMs));
    }

    if (!g_GameHwnd) {
        SA_LOG("[play] ABORT no game hwnd");
        s_Clicking = false;
        s_Playing  = false;
        return;
    }

    RECT rect = {};
    GetClientRect(g_GameHwnd, &rect);
    int winW = rect.right  - rect.left;
    int winH = rect.bottom - rect.top;
    SA_LOG("[play] window client size %dx%d", winW, winH);

    s_Clicking = true; // from here the dialog is open — suppress mouse movement
    bool aborted = false;
    for (int rep = 0; rep < macro.repeatCount && !s_StopRequest && !aborted; ++rep) {
        s_CurrentRepeat = rep + 1;
        SA_LOG("[play] repeat %d/%d", rep + 1, macro.repeatCount);

        int clickIdx = 0;
        for (auto& click : macro.clicks) {
            if (s_StopRequest) { SA_LOG("[play] stop requested before click %d", clickIdx + 1); break; }

            if (click.delayMs > 0) {
                SA_LOG("[play] click %d: sleeping %dms", clickIdx + 1, click.delayMs);
                std::this_thread::sleep_for(std::chrono::milliseconds(click.delayMs));
            }
            if (s_StopRequest) { SA_LOG("[play] stop requested after delay, click %d", clickIdx + 1); break; }

            int px = (int)(click.relX * winW);
            int py = (int)(click.relY * winH);
            LPARAM lp = MAKELPARAM(px, py);

            POINT screenPt = { px, py };
            if (!ClientToScreen(g_GameHwnd, &screenPt)) {
                SA_LOG("[play] ABORT ClientToScreen failed at click %d", clickIdx + 1);
                aborted = true; break;
            }

            SA_LOG("[play] click %d: client(%d,%d) screen(%ld,%ld) rel(%.3f,%.3f)",
                   clickIdx + 1, px, py, screenPt.x, screenPt.y, click.relX, click.relY);

            SetCursorPos(screenPt.x, screenPt.y);
            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_MOUSEMOVE,   0,          lp);
            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp);
            SA_LOG("[play] click %d: WM_LBUTTONDOWN sent", clickIdx + 1);
            {
                std::lock_guard<std::mutex> lk(s_SparkMutex);
                s_SparkQueue.push_back({ (float)px, (float)py, SparkNow() });
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_LBUTTONUP,   0,          lp);
            SA_LOG("[play] click %d: WM_LBUTTONUP sent", clickIdx + 1);

            ++clickIdx;
        }
    }
    SA_LOG("[play] END aborted=%d", (int)aborted);
    s_CurrentRepeat = 0;
    s_Clicking = false;
    s_Playing  = false;
}

void MacroPlayer_Play(const Macro& macro, int initialDelayMs)
{
    if (s_Playing.exchange(true)) return; // atomic CAS — prevents double-play
    s_StopRequest  = false;               // clear before thread starts
    std::thread(PlayThread, macro, initialDelayMs).detach();
}

void MacroPlayer_WaitStop()
{
    s_StopRequest = true;
    while (s_Playing) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void MacroPlayer_Stop()           { s_StopRequest = true; }
bool MacroPlayer_IsPlaying()      { return s_Playing; }
bool MacroPlayer_IsClicking()     { return s_Clicking; }
int  MacroPlayer_CurrentRepeat()  { return s_CurrentRepeat; }
int  MacroPlayer_TotalRepeats()   { return s_TotalRepeats; }

void MacroPlayer_DrainSparks(std::vector<SparkEntry>& out)
{
    std::lock_guard<std::mutex> lk(s_SparkMutex);
    out.insert(out.end(), s_SparkQueue.begin(), s_SparkQueue.end());
    s_SparkQueue.clear();
}
