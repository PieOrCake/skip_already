#include <windows.h>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "nexus/Nexus.h"
#include "mumble/Mumble.h"
#include "imgui.h"
#include "Shared.h"
#include "Config.h"
#include "Navigator.h"
#include "Macro.h"
#include "Recorder.h"
#include "ProximityMonitor.h"
#include "MacroPlayer.h"
#include "UI.h"
#define V_MAJOR    0
#define V_MINOR    1
#define V_BUILD    0
#define V_REVISION 0

AddonAPI_t*   APIDefs     = nullptr;
Mumble::Data* g_MumbleLink = nullptr;
HWND          g_GameHwnd  = nullptr;
std::atomic<bool> g_CapturingInteractKey{false};
std::atomic<float> g_CameraFOV{0.873f}; // ~50 degrees default, updated by EV_MUMBLE_IDENTITY_UPDATED

static std::filesystem::path MacrosFilePath()
{
    return std::filesystem::path(APIDefs->Paths_GetAddonDirectory("SkipAlready")) / "macros.json";
}

static std::filesystem::path ConfigFilePath()
{
    return std::filesystem::path(APIDefs->Paths_GetAddonDirectory("SkipAlready")) / "config.json";
}

// Map a DOWN mouse-button message to VK (used for key capture only).
static uint16_t MouseDownToVK(UINT uMsg, WPARAM wParam)
{
    switch (uMsg) {
        case WM_LBUTTONDOWN: return VK_LBUTTON;
        case WM_RBUTTONDOWN: return VK_RBUTTON;
        case WM_MBUTTONDOWN: return VK_MBUTTON;
        case WM_XBUTTONDOWN:
            return (GET_XBUTTON_WPARAM(wParam) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2;
        default: return 0;
    }
}

// Map an UP mouse-button message to VK (used for macro triggering).
static uint16_t MouseUpToVK(UINT uMsg, WPARAM wParam)
{
    switch (uMsg) {
        case WM_LBUTTONUP: return VK_LBUTTON;
        case WM_RBUTTONUP: return VK_RBUTTON;
        case WM_MBUTTONUP: return VK_MBUTTON;
        case WM_XBUTTONUP:
            return (GET_XBUTTON_WPARAM(wParam) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2;
        default: return 0;
    }
}

static UINT Playback_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // Mouse movement: only suppress while clicks are actively firing.
    // During the initial delay the dialog must receive hover events to warm up its UI state.
    if (MacroPlayer_IsClicking() && (uMsg == WM_MOUSEMOVE || uMsg == WM_NCMOUSEMOVE))
        return 0;

    // Interact key auto-repeat: suppress throughout the entire playback (including initial delay)
    // so repeated F presses don't advance or dismiss the dialog between clicks.
    if (MacroPlayer_IsPlaying()
        && (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
        && (UINT)wParam == (UINT)g_Config.interactKey
        && (lParam & (1 << 30)))
        return 0;

    return uMsg;
}

static UINT Interact_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // Key capture: respond to DOWN so the user sees immediate feedback.
    if (g_CapturingInteractKey) {
        bool     isKeyDown   = (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN);
        uint16_t mouseDownVK = MouseDownToVK(uMsg, wParam);
        if (isKeyDown || mouseDownVK) {
            if (isKeyDown && (lParam & (1 << 30))) return uMsg; // skip auto-repeat during capture
            g_Config.interactKey   = isKeyDown ? (uint16_t)wParam : mouseDownVK;
            g_CapturingInteractKey = false;
            SA_SaveConfig();
            return 0;
        }
        return uMsg;
    }

    // Macro trigger: fire on key/button UP so GW2 has already started opening the dialog
    // before our initial delay timer begins. Key-up also never auto-repeats.
    bool     isKeyUp   = (uMsg == WM_KEYUP || uMsg == WM_SYSKEYUP);
    uint16_t mouseUpVK = MouseUpToVK(uMsg, wParam);
    bool     isMouse   = (mouseUpVK != 0);

    if (!isKeyUp && !isMouse) return uMsg;

    uint16_t pressedVK = isKeyUp ? (uint16_t)wParam : mouseUpVK;

    if (pressedVK == g_Config.interactKey) {
        int idx = ProximityMonitor_TriggeredIndex();
        if (idx >= 0 && idx < (int)g_Macros.size() && g_Macros[idx].interactTrigger) {
            MacroPlayer_Play(g_Macros[idx], g_Macros[idx].initialDelayMs);
            // No dismiss here — the proximity window auto-dismisses when playback ends
        }
    }
    return uMsg;
}

static void OnIdentityUpdated(void* payload)
{
    if (!payload) return;
    const Mumble::Identity* id = (const Mumble::Identity*)payload;
    if (id->FOV > 0.1f && id->FOV < 3.14f)
        g_CameraFOV.store(id->FOV, std::memory_order_relaxed);
}

static void AddonLoad(AddonAPI_t* aAPI)
{
    APIDefs = aAPI;

    ImGui::SetCurrentContext((ImGuiContext*)APIDefs->ImguiContext);
    ImGui::SetAllocatorFunctions(
        (void* (*)(size_t, void*))APIDefs->ImguiMalloc,
        (void (*)(void*, void*))APIDefs->ImguiFree);

    UI_BuildTheme();

    g_MumbleLink = (Mumble::Data*)APIDefs->DataLink_Get(DL_MUMBLE_LINK);

    g_GameHwnd = FindWindowA("ArenaNet_Dx_Window_Class", nullptr);
    if (!g_GameHwnd) g_GameHwnd = FindWindowA("ArenaNet_Gr_Window_Class", nullptr);

    LoadMacros(MacrosFilePath());
    LoadConfig(ConfigFilePath());

    APIDefs->GUI_Register(RT_Render,        UI_RenderOverlay);
    APIDefs->GUI_Register(RT_OptionsRender, UI_RenderSettings);

    APIDefs->WndProc_Register(Recorder_WndProc);
    APIDefs->WndProc_Register(Interact_WndProc);
    APIDefs->WndProc_Register(Playback_WndProc);

    ProximityMonitor_Start();

    APIDefs->Events_Subscribe("EV_MUMBLE_IDENTITY_UPDATED", OnIdentityUpdated);
}

void SA_SaveMacros()
{
    SaveMacros(MacrosFilePath());
}

void SA_SaveConfig()
{
    SaveConfig(ConfigFilePath());
}

static void AddonUnload()
{
    MacroPlayer_WaitStop();

    APIDefs->Events_Unsubscribe("EV_MUMBLE_IDENTITY_UPDATED", OnIdentityUpdated);

    ProximityMonitor_Stop();

    APIDefs->WndProc_Deregister(Recorder_WndProc);
    APIDefs->WndProc_Deregister(Interact_WndProc);
    APIDefs->WndProc_Deregister(Playback_WndProc);
    APIDefs->GUI_Deregister(UI_RenderOverlay);
    APIDefs->GUI_Deregister(UI_RenderSettings);

    SaveConfig(ConfigFilePath());
    SaveMacros(MacrosFilePath());

    APIDefs = nullptr;
}

extern "C" __declspec(dllexport) AddonDefinition_t* GetAddonDef()
{
    static AddonDefinition_t def = {};
    def.Signature         = 0x534B4950; // 'SKIP'
    def.APIVersion        = NEXUS_API_VERSION;
    def.Name              = "SkipAlready";
    def.Version           = { V_MAJOR, V_MINOR, V_BUILD, V_REVISION };
    def.Author            = "PieOrCake.7635";
    def.Description       = "Record and auto-replay NPC interaction macros.";
    def.Load              = AddonLoad;
    def.Unload            = AddonUnload;
    def.Flags             = AF_None;
    def.Provider          = UP_GitHub;
    def.UpdateLink        = "https://github.com/PieOrCake/skip_already";
    return &def;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(hModule);
    return TRUE;
}
