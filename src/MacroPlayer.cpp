#include "MacroPlayer.h"
#include "Shared.h"
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>

static std::atomic<bool> s_Playing      { false };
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

    if (initialDelayMs > 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(initialDelayMs));

    if (!g_GameHwnd) {
        s_Playing = false;
        return;
    }

    RECT rect = {};
    GetClientRect(g_GameHwnd, &rect);
    int winW = rect.right  - rect.left;
    int winH = rect.bottom - rect.top;

    bool aborted = false;
    for (int rep = 0; rep < macro.repeatCount && !s_StopRequest && !aborted; ++rep) {
        s_CurrentRepeat = rep + 1;
        for (auto& click : macro.clicks) {
            if (s_StopRequest) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(click.delayMs));
            if (s_StopRequest) break;

            int px = (int)(click.relX * winW);
            int py = (int)(click.relY * winH);
            LPARAM lp = MAKELPARAM(px, py);

            POINT screenPt = { px, py };
            if (!ClientToScreen(g_GameHwnd, &screenPt)) { aborted = true; break; }
            SetCursorPos(screenPt.x, screenPt.y);

            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_MOUSEMOVE,   0,          lp);
            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp);
            {
                std::lock_guard<std::mutex> lk(s_SparkMutex);
                s_SparkQueue.push_back({ (float)px, (float)py, SparkNow() });
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            APIDefs->WndProc_SendToGameOnly(g_GameHwnd, WM_LBUTTONUP,   0,          lp);
        }
    }
    s_CurrentRepeat = 0;
    s_Playing = false;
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
int  MacroPlayer_CurrentRepeat()  { return s_CurrentRepeat; }
int  MacroPlayer_TotalRepeats()   { return s_TotalRepeats; }

void MacroPlayer_DrainSparks(std::vector<SparkEntry>& out)
{
    std::lock_guard<std::mutex> lk(s_SparkMutex);
    out.insert(out.end(), s_SparkQueue.begin(), s_SparkQueue.end());
    s_SparkQueue.clear();
}
