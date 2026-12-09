#include "UI.h"
#include "imgui.h"
#include "Projection.h"
#include "Macro.h"
#include "Recorder.h"
#include "ProximityMonitor.h"
#include "MacroPlayer.h"
#include "Shared.h"
#include "MapData.h"
#include "Navigator.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <chrono>
#include <cctype>

static std::vector<SparkEntry> s_ActiveSparks; // accumulated across frames, faded out over time

static bool  s_EditorOpen    = false;
static int   s_EditorIndex   = -1;
static Macro s_EditorMacro   = {};
static char  s_EditorNameBuf[128] = {};

// --- Copy-action picker state ---
static bool        s_CopyPickerOpen  = false;
static char        s_CopySearchBuf[64] = {};
static std::vector<char> s_CopyTargets;        // 1 = target selected; index-aligned to g_Macros
static std::string s_CopyConfirmMsg;
static double      s_CopyConfirmTime = -100.0; // ImGui::GetTime() when the message was set

// --- Window-position reset state ---
// Forces the next frame to place the window at its (reset) position even when unlocked
// (unlocked windows otherwise only take their position on appearing).
static bool  s_ForceProximityPos = false;
static bool  s_ForceCompassPos   = false;
static float s_ProximityLastH    = 160.0f; // last rendered height of the auto-sized proximity window

// --- Delete-confirmation state ---
static int        s_PendingDeleteIndex = -1; // g_Macros index awaiting delete confirmation; -1 = none
static std::string s_PendingDeleteName;       // name shown in the confirm popup

// Case-insensitive substring test; empty needle matches everything.
static bool ContainsCI(const std::string& haystack, const char* needle)
{
    if (!needle || needle[0] == '\0') return true;
    std::string h = haystack, n = needle;
    std::transform(h.begin(), h.end(), h.begin(),
                   [](unsigned char c){ return (char)std::tolower(c); });
    std::transform(n.begin(), n.end(), n.begin(),
                   [](unsigned char c){ return (char)std::tolower(c); });
    return h.find(n) != std::string::npos;
}

// --- GW2-Themed UI Style ---

static ImGuiStyle             g_GW2Style;
static std::vector<ImGuiStyle> g_StyleStack;

static void PushGW2Theme() {
    g_StyleStack.push_back(ImGui::GetStyle());
    ImGui::GetStyle() = g_GW2Style;
}

static void PopGW2Theme() {
    if (!g_StyleStack.empty()) {
        ImGui::GetStyle() = g_StyleStack.back();
        g_StyleStack.pop_back();
    }
}

struct ThemeGuard {
    ThemeGuard()  { PushGW2Theme(); }
    ~ThemeGuard() { PopGW2Theme(); }
};

void UI_BuildTheme() {
    g_GW2Style = ImGui::GetStyle();
    ImGuiStyle& s = g_GW2Style;

    s.WindowRounding    = 6.0f;
    s.ChildRounding     = 4.0f;
    s.FrameRounding     = 4.0f;
    s.PopupRounding     = 4.0f;
    s.ScrollbarRounding = 6.0f;
    s.GrabRounding      = 3.0f;
    s.TabRounding       = 4.0f;

    s.WindowPadding     = ImVec2(10, 10);
    s.FramePadding      = ImVec2(6, 4);
    s.ItemSpacing       = ImVec2(8, 5);
    s.ItemInnerSpacing  = ImVec2(6, 4);
    s.ScrollbarSize     = 12.0f;
    s.GrabMinSize       = 8.0f;
    s.WindowBorderSize  = 1.0f;
    s.ChildBorderSize   = 1.0f;
    s.PopupBorderSize   = 1.0f;
    s.FrameBorderSize   = 0.0f;
    s.TabBorderSize     = 0.0f;

    ImVec4* c = s.Colors;

    c[ImGuiCol_WindowBg]             = ImVec4(0.08f, 0.08f, 0.10f, 0.96f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.07f, 0.07f, 0.09f, 0.80f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.10f, 0.10f, 0.12f, 0.96f);

    c[ImGuiCol_Border]               = ImVec4(0.28f, 0.25f, 0.18f, 0.50f);
    c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    c[ImGuiCol_FrameBg]              = ImVec4(0.14f, 0.13f, 0.11f, 0.80f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.22f, 0.20f, 0.14f, 0.80f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.28f, 0.25f, 0.16f, 0.90f);

    c[ImGuiCol_TitleBg]              = ImVec4(0.10f, 0.09f, 0.07f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.16f, 0.14f, 0.08f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.08f, 0.07f, 0.05f, 0.75f);

    c[ImGuiCol_MenuBarBg]            = ImVec4(0.12f, 0.11f, 0.09f, 1.00f);

    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.06f, 0.06f, 0.07f, 0.60f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.30f, 0.27f, 0.18f, 0.80f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.40f, 0.36f, 0.22f, 0.90f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.50f, 0.44f, 0.26f, 1.00f);

    c[ImGuiCol_CheckMark]            = ImVec4(0.90f, 0.75f, 0.25f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.70f, 0.58f, 0.20f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.85f, 0.70f, 0.25f, 1.00f);

    c[ImGuiCol_Button]               = ImVec4(0.22f, 0.20f, 0.12f, 0.80f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.35f, 0.30f, 0.14f, 0.90f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.45f, 0.38f, 0.16f, 1.00f);

    c[ImGuiCol_Header]               = ImVec4(0.18f, 0.16f, 0.10f, 0.70f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.28f, 0.24f, 0.12f, 0.80f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.35f, 0.30f, 0.14f, 0.90f);

    c[ImGuiCol_Separator]            = ImVec4(0.28f, 0.25f, 0.18f, 0.40f);
    c[ImGuiCol_SeparatorHovered]     = ImVec4(0.50f, 0.42f, 0.20f, 0.70f);
    c[ImGuiCol_SeparatorActive]      = ImVec4(0.65f, 0.55f, 0.25f, 1.00f);

    c[ImGuiCol_ResizeGrip]           = ImVec4(0.30f, 0.27f, 0.18f, 0.30f);
    c[ImGuiCol_ResizeGripHovered]    = ImVec4(0.50f, 0.44f, 0.26f, 0.60f);
    c[ImGuiCol_ResizeGripActive]     = ImVec4(0.65f, 0.55f, 0.25f, 0.90f);

    c[ImGuiCol_Tab]                  = ImVec4(0.14f, 0.13f, 0.10f, 0.86f);
    c[ImGuiCol_TabHovered]           = ImVec4(0.35f, 0.30f, 0.14f, 0.90f);
    c[ImGuiCol_TabActive]            = ImVec4(0.28f, 0.24f, 0.10f, 1.00f);
    c[ImGuiCol_TabUnfocused]         = ImVec4(0.10f, 0.09f, 0.07f, 0.97f);
    c[ImGuiCol_TabUnfocusedActive]   = ImVec4(0.18f, 0.16f, 0.10f, 1.00f);

    c[ImGuiCol_Text]                 = ImVec4(0.90f, 0.87f, 0.78f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.50f, 0.47f, 0.40f, 1.00f);

    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.00f, 0.00f, 0.00f, 0.60f);

    c[ImGuiCol_NavHighlight]         = ImVec4(0.70f, 0.58f, 0.20f, 1.00f);

    c[ImGuiCol_TableHeaderBg]        = ImVec4(0.14f, 0.13f, 0.10f, 1.00f);
    c[ImGuiCol_TableBorderStrong]    = ImVec4(0.28f, 0.25f, 0.18f, 0.60f);
    c[ImGuiCol_TableBorderLight]     = ImVec4(0.22f, 0.20f, 0.15f, 0.40f);
    c[ImGuiCol_TableRowBg]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(0.10f, 0.10f, 0.08f, 0.30f);

    c[ImGuiCol_PlotHistogram]        = ImVec4(0.65f, 0.55f, 0.15f, 1.00f);
    c[ImGuiCol_PlotHistogramHovered] = ImVec4(0.80f, 0.68f, 0.20f, 1.00f);
}

static const ImU32 kClickColours[7] = {
    IM_COL32(231,  76,  60, 220),
    IM_COL32( 39, 174,  96, 220),
    IM_COL32( 41, 128, 185, 220),
    IM_COL32(243, 156,  18, 220),
    IM_COL32(155,  89, 182, 220),
    IM_COL32( 26, 188, 156, 220),
    IM_COL32(236, 240, 241, 220),
};
static constexpr int kNumClickColours = 7;

static void DrawDashedLine(ImDrawList* dl, ImVec2 p1, ImVec2 p2, ImU32 col,
                           float dashLen, float gapLen, float offset)
{
    float dx = p2.x - p1.x, dy = p2.y - p1.y;
    float totalLen = sqrtf(dx*dx + dy*dy);
    if (totalLen < 1.0f) return;
    float nx = dx / totalLen, ny = dy / totalLen;
    float period = dashLen + gapLen;
    for (float d = -fmodf(offset, period); d < totalLen; d += period) {
        float a = std::max(d, 0.0f);
        float b = std::min(d + dashLen, totalLen);
        if (b > a)
            dl->AddLine(ImVec2(p1.x + nx*a, p1.y + ny*a),
                        ImVec2(p1.x + nx*b, p1.y + ny*b), col, 1.5f);
    }
}

void UI_RenderSettings()
{
    ThemeGuard themeGuard;

    // Detect panel open: if more than 5 frames have elapsed since last render call,
    // the panel was closed and has just re-opened. Capture current map to auto-expand.
    static int      s_lastFrame    = -999;
    static bool     s_justOpened   = false;
    static uint32_t s_openedMapId  = 0;
    {
        int frame = ImGui::GetFrameCount();
        if (frame - s_lastFrame > 5) {
            s_justOpened  = (g_MumbleLink != nullptr);
            s_openedMapId = s_justOpened
                ? MapData::NormalizeMapId(g_MumbleLink->Context.MapID)
                : 0;
        }
        s_lastFrame = frame;
    }

    ImGui::TextColored(ImVec4(0.8f, 0.7f, 0.2f, 1.0f), "SkipAlready — NPC Macro Manager");
    ImGui::Separator();

    // ---- Recording section ----
    if (MacroPlayer_IsPlaying()) {
        ImGui::TextDisabled("Recording unavailable during playback.");
    } else if (!Recorder_IsActive()) {
        if (ImGui::Button("Start Recording")) {
            Recorder_Start();
        }
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Recording in progress...");
        if (ImGui::Button("Stop Recording")) { Recorder_Stop(); SA_SaveMacros(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))         { Recorder_Cancel(); }

        ImGui::Text("Move near the NPC and click through the dialog. Press Stop when done.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Saved Macros (%d):", (int)g_Macros.size());
    ImGui::Spacing();

    // Helper lambda: renders one macro row by g_Macros index.
    // Returns true if the macro was deleted (caller must --i).
    auto RenderMacroRow = [&](int i) -> bool {
        auto& m = g_Macros[i];
        bool deleted = false;
        ImGui::PushID(i);

        if (ImGui::Checkbox("##en", &m.enabled)) SA_SaveMacros();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Enable/disable this macro");
        ImGui::SameLine();
        if (ImGui::Checkbox("##it", &m.interactTrigger)) SA_SaveMacros();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Auto-trigger when interact key is pressed near this NPC");
        ImGui::SameLine();

        // Show summary text
        ImGui::Text("%s  (%.2fm, x%d, %d clicks)",
            m.name.c_str(), m.proximityRadius, m.repeatCount, (int)m.clicks.size());
        ImGui::SameLine();
        if (Navigator_IsActive() && Navigator_TargetIndex() == i) {
            if (ImGui::SmallButton("Stop nav")) Navigator_Stop();
        } else {
            if (ImGui::SmallButton("Navigate")) Navigator_Start(i);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Edit")) {
            s_EditorIndex = i;
            s_EditorMacro = m;
            strncpy(s_EditorNameBuf, m.name.c_str(), sizeof(s_EditorNameBuf) - 1);
            s_EditorNameBuf[sizeof(s_EditorNameBuf) - 1] = '\0';
            s_EditorOpen  = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Delete")) {
            // Defer the actual delete to a confirmation popup rendered after the list.
            s_PendingDeleteIndex = i;
            s_PendingDeleteName  = m.name;
        }

        ImGui::PopID();
        return deleted;
    };

    // Grouped display: expansion → map
    for (const auto& grp : MapData::GetMapGroups()) {
        bool grpHas = false;
        for (const auto& entry : grp.maps)
            for (const auto& m : g_Macros)
                if (MapData::NormalizeMapId(m.mapId) == entry.id) { grpHas = true; break; }
        if (!grpHas) continue;

        ImGui::PushID(grp.groupName);
        if (s_justOpened && s_openedMapId != 0) {
            for (const auto& entry : grp.maps)
                if (entry.id == s_openedMapId) { ImGui::SetNextItemOpen(true, ImGuiCond_Always); break; }
        }
        if (ImGui::CollapsingHeader(grp.groupName)) {
            ImGui::Indent(16.0f);
            for (const auto& entry : grp.maps) {
                bool mapHas = false;
                for (const auto& m : g_Macros)
                    if (MapData::NormalizeMapId(m.mapId) == entry.id) { mapHas = true; break; }
                if (!mapHas) continue;

                ImGui::PushID((int)entry.id);
                if (s_justOpened && entry.id == s_openedMapId)
                    ImGui::SetNextItemOpen(true, ImGuiCond_Always);
                if (ImGui::CollapsingHeader(entry.name)) {
                    for (int i = 0; i < (int)g_Macros.size(); ++i) {
                        if (MapData::NormalizeMapId(g_Macros[i].mapId) != entry.id) continue;
                        if (RenderMacroRow(i)) --i;
                    }
                }
                ImGui::PopID();
            }
            ImGui::Unindent(16.0f);
        }
        ImGui::PopID();
    }

    // Macros whose mapId doesn't appear in MapData (unknown or modded maps)
    {
        bool hasUnknown = false;
        for (const auto& m : g_Macros) {
            bool found = false;
            for (const auto& grp : MapData::GetMapGroups())
                for (const auto& e : grp.maps)
                    if (MapData::NormalizeMapId(m.mapId) == e.id) { found = true; break; }
            if (!found) { hasUnknown = true; break; }
        }
        if (hasUnknown && ImGui::CollapsingHeader("Unknown Map")) {
            for (int i = 0; i < (int)g_Macros.size(); ++i) {
                bool found = false;
                for (const auto& grp : MapData::GetMapGroups())
                    for (const auto& e : grp.maps)
                        if (MapData::NormalizeMapId(g_Macros[i].mapId) == e.id) { found = true; break; }
                if (found) continue;
                if (RenderMacroRow(i)) --i;
            }
        }
    }

    // ---- Delete confirmation popup ----
    if (s_PendingDeleteIndex >= 0 && !ImGui::IsPopupOpen("Delete macro?##SADeleteConfirm"))
        ImGui::OpenPopup("Delete macro?##SADeleteConfirm");

    if (ImGui::BeginPopupModal("Delete macro?##SADeleteConfirm", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete \"%s\"?", s_PendingDeleteName.c_str());
        ImGui::TextDisabled("This cannot be undone.");
        ImGui::Spacing();

        if (ImGui::Button("Delete")) {
            int i = s_PendingDeleteIndex;
            if (i >= 0 && i < (int)g_Macros.size()) {
                ProximityMonitor_OnMacroDeleted(i);
                g_Macros.erase(g_Macros.begin() + i);
                SA_SaveMacros();
                if (s_EditorIndex == i)                         { s_EditorOpen = false; s_EditorIndex = -1; }
                else if (s_EditorIndex > i)                     --s_EditorIndex;
                else if (s_EditorIndex >= (int)g_Macros.size()) { s_EditorOpen = false; s_EditorIndex = -1; }
            }
            s_PendingDeleteIndex = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            s_PendingDeleteIndex = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Window Positions:");
    if (ImGui::Checkbox("Lock proximity window position", &g_Config.proximityWinLocked))
        SA_SaveConfig();
    if (ImGui::Checkbox("Lock compass window position", &g_Config.compassWinLocked))
        SA_SaveConfig();
    if (ImGui::Button("Reset window positions")) {
        const Config defaults{};
        g_Config.proximityWinX = defaults.proximityWinX;
        g_Config.proximityWinY = defaults.proximityWinY;
        g_Config.compassWinX   = defaults.compassWinX;
        g_Config.compassWinY   = defaults.compassWinY;
        s_ForceProximityPos = true;
        s_ForceCompassPos   = true;
        SA_SaveConfig();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Move the proximity window and compass back to their default on-screen positions.");

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Interact Key:");
    ImGui::SameLine();

    if (g_CapturingInteractKey) {
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Press any key or mouse button...");
        ImGui::SameLine();
        if (ImGui::SmallButton("Cancel")) {
            g_CapturingInteractKey = false;
        }
    } else {
        // Display name for the configured key or mouse button
        const char* keyName = nullptr;
        char        keyBuf[64] = {};
        switch (g_Config.interactKey) {
            case VK_LBUTTON:  keyName = "Left Mouse Button";   break;
            case VK_RBUTTON:  keyName = "Right Mouse Button";  break;
            case VK_MBUTTON:  keyName = "Middle Mouse Button"; break;
            case VK_XBUTTON1: keyName = "Mouse Button 4";      break;
            case VK_XBUTTON2: keyName = "Mouse Button 5";      break;
            default: {
                UINT scanCode = MapVirtualKeyA(g_Config.interactKey, MAPVK_VK_TO_VSC);
                GetKeyNameTextA((LONG)(scanCode << 16), keyBuf, sizeof(keyBuf));
                if (keyBuf[0] == '\0')
                    snprintf(keyBuf, sizeof(keyBuf), "Key 0x%02X", g_Config.interactKey);
                keyName = keyBuf;
                break;
            }
        }
        ImGui::Text("%s", keyName);
        ImGui::SameLine();
        if (ImGui::SmallButton("Change")) {
            g_CapturingInteractKey = true;
        }
    }

    s_justOpened = false;
}

static void UI_RenderMacroEditor()
{
    if (!s_EditorOpen || s_EditorIndex < 0 || s_EditorIndex >= (int)g_Macros.size())
        return;

    ImGui::SetNextWindowSize(ImVec2(520.0f, 420.0f), ImGuiCond_Appearing);
    if (!ImGui::Begin("Edit Macro##SkipAlreadyEditor", &s_EditorOpen)) {
        ImGui::End();
        return;
    }

    // Name
    ImGui::Text("Name:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText("##ename", s_EditorNameBuf, sizeof(s_EditorNameBuf));

    // Properties
    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputFloat("Proximity radius (m)", &s_EditorMacro.proximityRadius, 0.1f, 1.0f, "%.2f");
    s_EditorMacro.proximityRadius = std::clamp(s_EditorMacro.proximityRadius, 0.1f, 5.0f);

    ImGui::SetNextItemWidth(80.0f);
    ImGui::InputInt("Repeat count", &s_EditorMacro.repeatCount);
    s_EditorMacro.repeatCount = std::max(1, s_EditorMacro.repeatCount);

    ImGui::SetNextItemWidth(80.0f);
    ImGui::InputInt("Initial delay (ms)", &s_EditorMacro.initialDelayMs);
    s_EditorMacro.initialDelayMs = std::max(0, s_EditorMacro.initialDelayMs);

    ImGui::Separator();
    ImGui::Text("%d clicks:", (int)s_EditorMacro.clicks.size());

    // Click table — each click has its own row, with a "wait Nms" row between consecutive clicks
    float tableH = std::max(60.0f, ImGui::GetContentRegionAvail().y - 36.0f);
    if (ImGui::BeginTable("##clicktbl", 5,
            ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_SizingFixedFit,
            ImVec2(0.0f, tableH)))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("#",        ImGuiTableColumnFlags_WidthFixed,   28.0f);
        ImGui::TableSetupColumn("X %",      ImGuiTableColumnFlags_WidthFixed,   90.0f);
        ImGui::TableSetupColumn("Y %",      ImGuiTableColumnFlags_WidthFixed,   90.0f);
        ImGui::TableSetupColumn("wait(ms)", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("",         ImGuiTableColumnFlags_WidthFixed,   36.0f);
        ImGui::TableHeadersRow();

        int n = (int)s_EditorMacro.clicks.size();
        for (int ci = 0; ci < n; ++ci) {
            auto& c = s_EditorMacro.clicks[ci];

            // --- Click row ---
            ImGui::TableNextRow();
            ImGui::PushID(ci * 2);

            ImGui::TableSetColumnIndex(0);
            {
                ImDrawList* wdl = ImGui::GetWindowDrawList();
                ImVec2 cp  = ImGui::GetCursorScreenPos();
                ImU32 ccol = kClickColours[ci % kNumClickColours];
                ImU32 cfill = (ccol & 0x00FFFFFFu) | (120u << 24);
                wdl->AddCircleFilled(ImVec2(cp.x + 8.0f, cp.y + 8.0f), 8.0f, cfill, 16);
                wdl->AddCircle(ImVec2(cp.x + 8.0f, cp.y + 8.0f), 8.0f, ccol, 16, 1.5f);
                char nbuf[4];
                snprintf(nbuf, sizeof(nbuf), "%d", ci + 1);
                ImVec2 tsz = ImGui::CalcTextSize(nbuf);
                wdl->AddText(ImVec2(cp.x + 8.0f - tsz.x * 0.5f, cp.y + 8.0f - tsz.y * 0.5f),
                             IM_COL32(255, 255, 255, 255), nbuf);
                ImGui::Dummy(ImVec2(16.0f, 16.0f));
            }

            ImGui::TableSetColumnIndex(1);
            float xPct = c.relX * 100.0f;
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputFloat("##cx", &xPct, 0.0f, 0.0f, "%.1f");
            c.relX = std::clamp(xPct, 0.0f, 100.0f) / 100.0f;

            ImGui::TableSetColumnIndex(2);
            float yPct = c.relY * 100.0f;
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputFloat("##cy", &yPct, 0.0f, 0.0f, "%.1f");
            c.relY = std::clamp(yPct, 0.0f, 100.0f) / 100.0f;

            // col 3: empty on click rows
            ImGui::TableSetColumnIndex(3);

            ImGui::TableSetColumnIndex(4);
            if (ImGui::SmallButton("Del")) {
                s_EditorMacro.clicks.erase(s_EditorMacro.clicks.begin() + ci);
                --ci;
                --n;
            }

            ImGui::PopID();

            // --- Delay row (shown between clicks, not after the last) ---
            if (ci + 1 < n) {
                auto& next = s_EditorMacro.clicks[ci + 1];
                ImGui::TableNextRow();
                ImGui::PushID(ci * 2 + 1);

                ImGui::TableSetColumnIndex(0);
                ImGui::TextDisabled("  |");

                // col 3: editable delay before the next click
                ImGui::TableSetColumnIndex(3);
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputInt("##wd", &next.delayMs);
                next.delayMs = std::max(0, next.delayMs);

                ImGui::PopID();
            }
        }
        ImGui::EndTable();
    }

    // Footer buttons
    if (ImGui::Button("Save")) {
        s_EditorMacro.name = s_EditorNameBuf;
        g_Macros[s_EditorIndex] = s_EditorMacro;
        SA_SaveMacros();
        s_EditorOpen  = false;
        s_EditorIndex = -1;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        s_EditorOpen = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy action to...")) {
        s_CopyTargets.assign(g_Macros.size(), 0);
        s_CopySearchBuf[0] = '\0';
        s_CopyPickerOpen = true;
    }
    if (!s_CopyConfirmMsg.empty() && ImGui::GetTime() - s_CopyConfirmTime < 3.0) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "%s", s_CopyConfirmMsg.c_str());
    }

    ImGui::End();
}

static void UI_RenderCopyPicker()
{
    if (!s_CopyPickerOpen)
        return;

    // Source macro must still be valid (editor open and index in range).
    if (s_EditorIndex < 0 || s_EditorIndex >= (int)g_Macros.size()) {
        s_CopyPickerOpen = false;
        return;
    }
    if ((int)s_CopyTargets.size() != (int)g_Macros.size())
        s_CopyTargets.assign(g_Macros.size(), 0);

    ImGui::SetNextWindowSize(ImVec2(360.0f, 440.0f), ImGuiCond_Appearing);
    if (!ImGui::Begin("Copy action to...##SkipAlreadyCopyPicker", &s_CopyPickerOpen)) {
        ImGui::End();
        return;
    }

    ImGui::TextWrapped("Copy this macro's action (clicks, delays, repeat count, initial "
                       "delay, interact trigger) onto the macros you tick below. Their "
                       "name and location are left unchanged. This overwrites the "
                       "target's existing clicks.");
    ImGui::Separator();

    // Name search bar.
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##copysearch", "Search by name (e.g. junk)",
                             s_CopySearchBuf, sizeof(s_CopySearchBuf));

    // Build the filtered index list (exclude the source macro itself).
    std::vector<int> filtered;
    for (int i = 0; i < (int)g_Macros.size(); ++i) {
        if (i == s_EditorIndex) continue;
        if (ContainsCI(g_Macros[i].name, s_CopySearchBuf))
            filtered.push_back(i);
    }

    // Bulk-selection buttons operate on the currently filtered set.
    if (ImGui::SmallButton("Select all"))
        for (int idx : filtered) s_CopyTargets[idx] = 1;
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear"))
        for (int idx : filtered) s_CopyTargets[idx] = 0;

    // One checkbox row for a macro index.
    auto renderMacroCheckbox = [&](int i) {
        ImGui::PushID(i);
        bool checked = s_CopyTargets[i] != 0;
        if (ImGui::Checkbox("##sel", &checked))
            s_CopyTargets[i] = checked ? 1 : 0;
        ImGui::SameLine();
        ImGui::TextUnformatted(g_Macros[i].name.c_str());
        ImGui::PopID();
    };

    float listH = ImGui::GetContentRegionAvail().y - 36.0f;
    if (listH < 80.0f) listH = 80.0f;

    if (g_Macros.size() <= 1) {
        ImGui::TextDisabled("No other macros to copy to.");
    } else if (filtered.empty()) {
        ImGui::TextDisabled("No macros match your search.");
    } else {
        ImGui::BeginChild("##copylist", ImVec2(0.0f, listH), true);
        // Grouped: expansion -> map (same logic as the settings list).
        for (const auto& grp : MapData::GetMapGroups()) {
            bool grpHas = false;
            for (int idx : filtered)
                for (const auto& entry : grp.maps)
                    if (MapData::NormalizeMapId(g_Macros[idx].mapId) == entry.id) { grpHas = true; break; }
            if (!grpHas) continue;

            ImGui::PushID(grp.groupName);
            if (ImGui::CollapsingHeader(grp.groupName, ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Indent(12.0f);
                for (const auto& entry : grp.maps) {
                    std::vector<int> inMap;
                    for (int idx : filtered)
                        if (MapData::NormalizeMapId(g_Macros[idx].mapId) == entry.id)
                            inMap.push_back(idx);
                    if (inMap.empty()) continue;

                    ImGui::PushID((int)entry.id);
                    ImGui::TextDisabled("%s", entry.name);
                    ImGui::SameLine();
                    if (ImGui::SmallButton("select all"))
                        for (int idx : inMap) s_CopyTargets[idx] = 1;
                    for (int idx : inMap) renderMacroCheckbox(idx);
                    ImGui::PopID();
                }
                ImGui::Unindent(12.0f);
            }
            ImGui::PopID();
        }

        // Macros whose map isn't in MapData (unknown / modded).
        std::vector<int> unknown;
        for (int idx : filtered) {
            bool found = false;
            for (const auto& grp : MapData::GetMapGroups())
                for (const auto& e : grp.maps)
                    if (MapData::NormalizeMapId(g_Macros[idx].mapId) == e.id) { found = true; break; }
            if (!found) unknown.push_back(idx);
        }
        if (!unknown.empty() && ImGui::CollapsingHeader("Unknown Map", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Indent(12.0f);
            if (ImGui::SmallButton("select all##unknown"))
                for (int idx : unknown) s_CopyTargets[idx] = 1;
            for (int idx : unknown) renderMacroCheckbox(idx);
            ImGui::Unindent(12.0f);
        }
        ImGui::EndChild();
    }

    ImGui::Separator();

    int selCount = 0;
    for (char v : s_CopyTargets) if (v) ++selCount;

    bool noSelection = (selCount == 0);
    if (noSelection) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
    char btnLabel[48];
    snprintf(btnLabel, sizeof(btnLabel), "Copy to %d selected", selCount);
    bool copyClicked = ImGui::Button(btnLabel) && !noSelection;
    if (noSelection) ImGui::PopStyleVar();

    if (copyClicked) {
        // Commit the source editor state first (mirrors Save, minus closing the editor).
        s_EditorMacro.name = s_EditorNameBuf;
        g_Macros[s_EditorIndex] = s_EditorMacro;

        // Copy action-only fields onto each selected target.
        int applied = 0;
        for (int i = 0; i < (int)g_Macros.size(); ++i) {
            if (i == s_EditorIndex) continue;
            if (i >= (int)s_CopyTargets.size() || !s_CopyTargets[i]) continue;
            g_Macros[i].clicks          = s_EditorMacro.clicks;
            g_Macros[i].repeatCount     = s_EditorMacro.repeatCount;
            g_Macros[i].initialDelayMs  = s_EditorMacro.initialDelayMs;
            g_Macros[i].interactTrigger = s_EditorMacro.interactTrigger;
            ++applied;
        }

        SA_SaveMacros();

        char msg[48];
        snprintf(msg, sizeof(msg), "Copied to %d macro%s.", applied, applied == 1 ? "" : "s");
        s_CopyConfirmMsg  = msg;
        s_CopyConfirmTime = ImGui::GetTime();
        s_CopyPickerOpen  = false;
    }

    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        s_CopyPickerOpen = false;

    ImGui::End();
}

static void UI_RenderClickOverlay()
{
    if (!s_EditorOpen || s_EditorIndex < 0 || s_EditorIndex >= (int)g_Macros.size())
        return;
    int n = (int)s_EditorMacro.clicks.size();
    if (n == 0) return;

    ImGuiIO& io = ImGui::GetIO();
    float dw = io.DisplaySize.x, dh = io.DisplaySize.y;

    // Guard against DisplaySize being zero
    if (dw < 1.0f || dh < 1.0f) return;

    // Compute screen positions for all clicks
    std::vector<ImVec2> pts(n);
    for (int ci = 0; ci < n; ++ci)
        pts[ci] = { s_EditorMacro.clicks[ci].relX * dw,
                    s_EditorMacro.clicks[ci].relY * dh };

    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // 2. Invisible drag window + InvisibleButton per circle (must be before editor window)
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##ClickDragOverlay", nullptr,
        ImGuiWindowFlags_NoDecoration        | ImGuiWindowFlags_NoNav           |
        ImGuiWindowFlags_NoMove              | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing);

    for (int ci = 0; ci < n; ++ci) {
        ImGui::SetCursorScreenPos(ImVec2(pts[ci].x - 18.0f, pts[ci].y - 18.0f));
        ImGui::PushID(ci);
        ImGui::InvisibleButton("##marker", ImVec2(36.0f, 36.0f));
        bool hovered = ImGui::IsItemHovered();
        bool active  = ImGui::IsItemActive();
        if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            auto& c = s_EditorMacro.clicks[ci];
            c.relX = std::clamp(io.MousePos.x / dw, 0.0f, 1.0f);
            c.relY = std::clamp(io.MousePos.y / dh, 0.0f, 1.0f);
            pts[ci] = { c.relX * dw, c.relY * dh };
        }
        if (hovered || active)
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        ImGui::PopID();
    }
    ImGui::End();

    // 1. Marching ants lines between consecutive circles (after drag processing)
    float offset = 16.0f - fmodf((float)ImGui::GetTime() * 40.0f, 16.0f); // period = 10+6
    for (int ci = 0; ci < n - 1; ++ci)
        DrawDashedLine(dl, pts[ci], pts[ci + 1], IM_COL32(255, 255, 255, 140),
                       10.0f, 6.0f, offset);

    // 3. Circles and numbers on foreground DrawList (always renders on top)
    constexpr float kR = 18.0f;
    for (int ci = 0; ci < n; ++ci) {
        ImU32 col  = kClickColours[ci % kNumClickColours];
        ImU32 fill = (col & 0x00FFFFFFu) | (80u << 24);
        dl->AddCircleFilled(pts[ci], kR, fill, 32);
        dl->AddCircle(pts[ci], kR, col, 32, 2.0f);
        dl->AddCircle(pts[ci], kR + 1.5f, IM_COL32(255, 255, 255, 100), 32, 1.0f);
        char buf[4];
        snprintf(buf, sizeof(buf), "%d", ci + 1);
        ImVec2 tsz = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(pts[ci].x - tsz.x * 0.5f, pts[ci].y - tsz.y * 0.5f),
                    IM_COL32(255, 255, 255, 255), buf);
    }
}

void UI_RenderOverlay()
{
    ThemeGuard themeGuard;
    UI_RenderClickOverlay();
    UI_RenderMacroEditor();
    UI_RenderCopyPicker();

    // ---- Click sparkles (visual confirmation of each synthetic click during playback) ----
    MacroPlayer_DrainSparks(s_ActiveSparks);
    if (!s_ActiveSparks.empty()) {
        constexpr float kDur = 0.5f;
        float now = std::chrono::duration<float>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        ImDrawList* fdl = ImGui::GetForegroundDrawList();
        s_ActiveSparks.erase(
            std::remove_if(s_ActiveSparks.begin(), s_ActiveSparks.end(),
                [&](const SparkEntry& s) {
                    // t was recorded using steady_clock epoch from MacroPlayer;
                    // compute age via the same epoch offset stored there.
                    // Simplest: store absolute since_epoch seconds in SparkEntry.
                    float age = now - s.t;
                    if (age >= kDur) return true;
                    float frac  = age / kDur;
                    float alpha = (1.0f - frac) * 255.0f;
                    float ring  = frac * 32.0f;
                    ImU32 col   = IM_COL32(255, 220, 60, (int)alpha);
                    fdl->AddCircle(ImVec2(s.x, s.y), std::max(1.0f, ring), col, 16, 2.0f);
                    fdl->AddCircleFilled(ImVec2(s.x, s.y), std::max(1.0f, 5.0f*(1.0f-frac)), col, 8);
                    return false;
                }),
            s_ActiveSparks.end());
    }

    // ---- Compass widget (shown when navigating OR when unlocked for repositioning) ----
    if (Navigator_IsActive() || !g_Config.compassWinLocked) {
        constexpr float kSize   = 150.0f;
        constexpr float kRadius = 58.0f;

        ImGuiIO& io = ImGui::GetIO();
        float cx = g_Config.compassWinX;
        float cy = g_Config.compassWinY;

        cx = std::max(0.0f, std::min(cx, io.DisplaySize.x - kSize));
        cy = std::max(0.0f, std::min(cy, io.DisplaySize.y - (kSize + 28.0f)));

        if (g_Config.compassWinLocked || s_ForceCompassPos)
            ImGui::SetNextWindowPos(ImVec2(cx, cy), ImGuiCond_Always);
        else
            ImGui::SetNextWindowPos(ImVec2(cx, cy), ImGuiCond_Appearing);
        s_ForceCompassPos = false;

        ImGui::SetNextWindowSize(ImVec2(kSize, kSize + 28.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(Navigator_IsActive() ? 0.80f : 0.40f);

        ImGuiWindowFlags compassFlags = ImGuiWindowFlags_NoDecoration |
                                        ImGuiWindowFlags_NoSavedSettings;
        if (g_Config.compassWinLocked) compassFlags |= ImGuiWindowFlags_NoMove;

        if (ImGui::Begin("##SkipCompass", nullptr, compassFlags)) {
            if (!g_Config.compassWinLocked) {
                ImVec2 wp = ImGui::GetWindowPos();
                if (fabsf(wp.x - cx) > 0.5f || fabsf(wp.y - cy) > 0.5f) {
                    g_Config.compassWinX = wp.x;
                    g_Config.compassWinY = wp.y;
                    SA_SaveConfig();
                }
            }

            ImVec2 winPos = ImGui::GetWindowPos();
            ImVec2 centre = ImVec2(winPos.x + kSize * 0.5f, winPos.y + kSize * 0.5f);
            ImDrawList* dl = ImGui::GetWindowDrawList();

            if (!Navigator_IsActive()) {
                // Reposition dummy — show faint circle and label
                dl->AddCircle(centre, kRadius, IM_COL32(100, 100, 100, 80), 64, 1.5f);
                const char* hint = "Drag to reposition";
                ImGui::SetCursorPosY(kSize * 0.5f - 8.0f - ImGui::GetStyle().WindowPadding.y);
                ImGui::SetCursorPosX((kSize - ImGui::CalcTextSize(hint).x) * 0.5f);
                ImGui::TextDisabled("%s", hint);
            } else if (!Navigator_OnCorrectMap()) {
                dl->AddCircle(centre, kRadius, IM_COL32(120, 120, 120, 160), 64, 1.5f);
                ImGui::SetCursorPosY(kSize * 0.5f - 8.0f - ImGui::GetStyle().WindowPadding.y);
                ImGui::SetCursorPosX((kSize - ImGui::CalcTextSize("Wrong map").x) * 0.5f);
                ImGui::TextDisabled("Wrong map");
            } else if (!g_MumbleLink) {
                dl->AddCircle(centre, kRadius, IM_COL32(120, 120, 120, 160), 64, 1.5f);
            } else {
                int tIdx = Navigator_TargetIndex();
                if (tIdx < 0 || tIdx >= (int)g_Macros.size()) {
                    Navigator_Stop();
                } else {
                    const Vector3& tPos   = g_Macros[tIdx].position;
                    const Vector3& pPos   = g_MumbleLink->AvatarPosition;
                    const Vector3& camFwd = g_MumbleLink->CameraFront;

                    float toX = tPos.X - pPos.X;
                    float toZ = tPos.Z - pPos.Z;
                    float len = sqrtf(toX*toX + toZ*toZ);
                    if (len > 0.001f) { toX /= len; toZ /= len; }

                    float camX = camFwd.X;
                    float camZ = camFwd.Z;
                    float camLen = sqrtf(camX*camX + camZ*camZ);
                    if (camLen > 0.001f) { camX /= camLen; camZ /= camLen; }

                    float dot   =  camX*toX + camZ*toZ;
                    float cross =  camZ*toX - camX*toZ; // negated: GW2 Z-axis handedness
                    float angle = atan2f(cross, dot);

                    float ar    = kRadius * 0.82f;
                    float tipX  = centre.x + sinf(angle) * ar;
                    float tipY  = centre.y - cosf(angle) * ar;
                    float tailX = centre.x - sinf(angle) * ar * 0.45f;
                    float tailY = centre.y + cosf(angle) * ar * 0.45f;
                    float perpX = cosf(angle) * 7.0f;
                    float perpY = sinf(angle) * 7.0f;

                    dl->AddCircle(centre, kRadius, IM_COL32(200, 200, 200, 200), 64, 1.5f);
                    dl->AddCircleFilled(ImVec2(centre.x, centre.y - kRadius + 6.0f), 3.0f,
                                        IM_COL32(180, 180, 180, 200));
                    dl->AddLine(ImVec2(tailX, tailY),
                                ImVec2(tipX - sinf(angle)*13.0f, tipY + cosf(angle)*13.0f),
                                IM_COL32(255, 200, 50, 255), 2.5f);
                    dl->AddTriangleFilled(
                        ImVec2(tipX, tipY),
                        ImVec2(tipX - sinf(angle)*13.0f - perpX, tipY + cosf(angle)*13.0f - perpY),
                        ImVec2(tipX - sinf(angle)*13.0f + perpX, tipY + cosf(angle)*13.0f + perpY),
                        IM_COL32(255, 200, 50, 255));

                    // Distance label — 2D horizontal distance in MumbleLink metres
                    float dist = sqrtf((tPos.X - pPos.X)*(tPos.X - pPos.X) +
                                       (tPos.Z - pPos.Z)*(tPos.Z - pPos.Z));
                    char distBuf[16];
                    snprintf(distBuf, sizeof(distBuf), "%.1f m", dist);
                    ImVec2 distSz = ImGui::CalcTextSize(distBuf);
                    dl->AddText(ImVec2(centre.x - distSz.x * 0.5f,
                                       centre.y + kRadius - distSz.y - 4.0f),
                                IM_COL32(255, 220, 100, 220), distBuf);
                }
            }

            // Cancel button only shown when actually navigating
            if (Navigator_IsActive()) {
                ImGui::SetCursorPosY(kSize + 4.0f);
                float btnW = 80.0f;
                ImGui::SetCursorPosX((kSize - btnW) * 0.5f);
                if (ImGui::Button("Cancel##nav", ImVec2(btnW, 0)))
                    Navigator_Stop();
            }
        }
        ImGui::End();
    }
    // ---- End compass widget ----

    // In-world NPC marker (drawn when navigator is active and on correct map)
    if (Navigator_IsActive() && Navigator_OnCorrectMap() && g_MumbleLink) {
        int    tIdx  = Navigator_TargetIndex();
        if (tIdx >= 0 && tIdx < (int)g_Macros.size()) {
            Vector3 markerPos = g_Macros[tIdx].position;
            markerPos.Y += 2.5f; // float above ground level

            ImGuiIO& io = ImGui::GetIO();
            ImVec2   screen;
            if (WorldToScreen(markerPos, *g_MumbleLink, g_CameraFOV.load(std::memory_order_relaxed),
                              io.DisplaySize.x, io.DisplaySize.y, screen))
            {
                const float margin = 60.0f;
                if (screen.x >= -margin && screen.x <= io.DisplaySize.x + margin &&
                    screen.y >= -margin && screen.y <= io.DisplaySize.y + margin)
                {
                    ImDrawList* dl = ImGui::GetBackgroundDrawList();

                    // Pulsing scale
                    float t     = fmodf((float)ImGui::GetTime() * 2.0f, 1.0f);
                    float pulse = 0.75f + 0.25f * sinf(t * 3.14159f * 2.0f);
                    float s     = 14.0f * pulse;

                    ImU32 fill    = IM_COL32(255, 200,  50, 210);
                    ImU32 outline = IM_COL32(255, 255, 255, 240);
                    ImU32 stem    = IM_COL32(255, 200,  50, 160);

                    // Diamond fill
                    dl->AddQuadFilled(
                        ImVec2(screen.x,     screen.y - s),
                        ImVec2(screen.x + s, screen.y    ),
                        ImVec2(screen.x,     screen.y + s),
                        ImVec2(screen.x - s, screen.y    ),
                        fill);

                    // Diamond outline
                    dl->AddQuad(
                        ImVec2(screen.x,     screen.y - s),
                        ImVec2(screen.x + s, screen.y    ),
                        ImVec2(screen.x,     screen.y + s),
                        ImVec2(screen.x - s, screen.y    ),
                        outline, 1.5f);

                    // Vertical stem from marker down to ground position (drawn after diamond)
                    Vector3 groundWorld = g_Macros[tIdx].position;
                    ImVec2  groundPos;
                    if (WorldToScreen(groundWorld, *g_MumbleLink, g_CameraFOV.load(std::memory_order_relaxed),
                                      io.DisplaySize.x, io.DisplaySize.y, groundPos))
                    {
                        dl->AddLine(ImVec2(screen.x, screen.y + s),
                                    ImVec2(groundPos.x, groundPos.y),
                                    stem, 1.5f);
                    }

                    // Macro name label below diamond
                    const char* label = g_Macros[tIdx].name.c_str();
                    ImVec2 textSz = ImGui::CalcTextSize(label);
                    dl->AddText(
                        ImVec2(screen.x - textSz.x * 0.5f, screen.y + s + 5.0f),
                        IM_COL32(255, 255, 255, 220),
                        label);
                }
            }
        }
    }

    ProximityMonitor_Tick();

    ImGuiIO& io       = ImGui::GetIO();
    bool isPlaying    = MacroPlayer_IsPlaying();
    int  idx          = ProximityMonitor_TriggeredIndex();
    bool hasTriggered = (idx >= 0 && idx < (int)g_Macros.size());

    // Forge-style playback bar: only when playing without a proximity trigger active
    if (isPlaying && !hasTriggered) {
        float w = 320.0f;
        ImGui::SetNextWindowPos(
            ImVec2((io.DisplaySize.x - w) * 0.5f, io.DisplaySize.y - 50.0f - 60.0f),
            ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(w, 50.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.85f);

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_NoMove        |
                                 ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("##SkipPlayback", nullptr, flags)) {
            int cur   = MacroPlayer_CurrentRepeat();
            int total = MacroPlayer_TotalRepeats();
            if (total > 1)
                ImGui::Text("Playing... %d / %d", cur, total);
            else
                ImGui::Text("Playing macro...");
            ImGui::SameLine();
            if (ImGui::Button("Stop")) MacroPlayer_Stop();
        }
        ImGui::End();
        return;
    }

    // Auto-dismiss the proximity window when macro playback finishes
    static bool s_WasPlayingForProximity = false;
    if (s_WasPlayingForProximity && !isPlaying && hasTriggered) {
        ProximityMonitor_Dismiss(idx);
        hasTriggered = false;
    }
    s_WasPlayingForProximity = isPlaying && hasTriggered;

    // Proximity prompt (shown when triggered OR when unlocked for repositioning)
    if (!hasTriggered && g_Config.proximityWinLocked) return;

    float pw = 240.0f;

    float px = (g_Config.proximityWinX < 0.0f)
        ? (io.DisplaySize.x - pw) * 0.5f
        : g_Config.proximityWinX;
    float py = (g_Config.proximityWinY < 0.0f)
        ? io.DisplaySize.y * 0.60f  // below the character, well clear of the hotbars
        : g_Config.proximityWinY;

    // Keep the window fully on-screen (e.g. after switching to a shorter monitor).
    px = std::max(0.0f, std::min(px, io.DisplaySize.x - pw));
    py = std::max(0.0f, std::min(py, io.DisplaySize.y - s_ProximityLastH));

    if (g_Config.proximityWinLocked || s_ForceProximityPos)
        ImGui::SetNextWindowPos(ImVec2(px, py), ImGuiCond_Always);
    else
        ImGui::SetNextWindowPos(ImVec2(px, py), ImGuiCond_Appearing);
    s_ForceProximityPos = false;

    ImGui::SetNextWindowSize(ImVec2(pw, 0), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(hasTriggered ? 0.88f : 0.40f);

    ImGuiWindowFlags promptFlags = ImGuiWindowFlags_NoDecoration  |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_AlwaysAutoResize;
    if (g_Config.proximityWinLocked) promptFlags |= ImGuiWindowFlags_NoMove;

    if (ImGui::Begin("##SkipPrompt", nullptr, promptFlags)) {
        s_ProximityLastH = ImGui::GetWindowSize().y;
        if (!g_Config.proximityWinLocked) {
            ImVec2 wp = ImGui::GetWindowPos();
            if (fabsf(wp.x - px) > 0.5f || fabsf(wp.y - py) > 0.5f) {
                g_Config.proximityWinX = wp.x;
                g_Config.proximityWinY = wp.y;
                SA_SaveConfig();
            }
        }

        if (!hasTriggered) {
            ImGui::TextDisabled("Drag to reposition");
        } else if (isPlaying) {
            // Running state
            Macro& m = g_Macros[idx];
            ImGui::TextColored(ImVec4(0.9f, 0.8f, 0.3f, 1.0f), "%s", m.name.c_str());
            ImGui::Separator();
            ImGui::Spacing();

            const char* runText = "Running Macro...";
            ImGui::SetWindowFontScale(1.2f);
            float textW = ImGui::CalcTextSize(runText).x;
            ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - textW) * 0.5f);
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.45f, 1.0f), "%s", runText);
            ImGui::SetWindowFontScale(1.0f);

            ImGui::Spacing();
            if (ImGui::Button("Stop", ImVec2(-1, 0)))
                MacroPlayer_Stop();
        } else {
            // Normal state
            Macro& m = g_Macros[idx];
            ImGui::TextColored(ImVec4(0.9f, 0.8f, 0.3f, 1.0f), "%s", m.name.c_str());
            if (Navigator_IsActive() && Navigator_TargetIndex() == idx) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), " [Nav]");
            }
            ImGui::Separator();
            ImGui::Spacing();

            // Repeat count spinner
            {
                float bw      = ImGui::GetContentRegionAvail().x;
                float btnW    = ImGui::GetFrameHeight();
                float numW    = 36.0f;
                float totalW  = btnW + numW + btnW + ImGui::GetStyle().ItemSpacing.x * 2;
                float labelW  = ImGui::CalcTextSize("Repeats:").x;
                float rowW    = labelW + ImGui::GetStyle().ItemSpacing.x + totalW;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (bw - rowW) * 0.5f);
                ImGui::TextDisabled("Repeats:");
                ImGui::SameLine();
                ImGui::PushButtonRepeat(true);
                if (ImGui::Button("-##rep", ImVec2(btnW, 0)) && m.repeatCount > 1) {
                    m.repeatCount--;
                    SA_SaveMacros();
                }
                ImGui::SameLine();
                ImGui::Text("%d", m.repeatCount);
                ImGui::SameLine();
                if (ImGui::Button("+##rep", ImVec2(btnW, 0)) && m.repeatCount < 99) {
                    m.repeatCount++;
                    SA_SaveMacros();
                }
                ImGui::PopButtonRepeat();
            }

            ImGui::Spacing();

            if (m.interactTrigger) {
                // Banner
                float bw = ImGui::GetContentRegionAvail().x;
                float bh = ImGui::GetFrameHeight();
                ImVec2 bMin = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddRectFilled(
                    bMin, ImVec2(bMin.x + bw, bMin.y + bh),
                    IM_COL32(80, 65, 15, 200), 4.0f);
                const char* bannerText = "Macro will run upon interact";
                float tw = ImGui::CalcTextSize(bannerText).x;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (bw - tw) * 0.5f);
                ImGui::TextColored(ImVec4(0.95f, 0.82f, 0.35f, 1.0f), "%s", bannerText);
            } else {
                if (ImGui::Button("Run macro", ImVec2(-1, 0)))
                    MacroPlayer_Play(m);
            }

            ImGui::Spacing();
            if (ImGui::Button("Interact normally", ImVec2(-1, 0)))
                ProximityMonitor_Dismiss(idx);

            ImGui::Spacing();
            if (ImGui::Button("Disable macro for this NPC", ImVec2(-1, 0))) {
                m.enabled = false;
                ProximityMonitor_Dismiss(idx);
                SA_SaveMacros();
            }
        }
    }
    ImGui::End();
}
