#include "UI.h"
#include "imgui.h"
#include "Macro.h"
#include "Recorder.h"
#include "ProximityMonitor.h"
#include "MacroPlayer.h"
#include "Shared.h"
#include <cstring>

static char s_NewName[128]  = {};
static int  s_EditIndex     = -1;
static char s_EditName[128] = {};

void UI_RenderSettings()
{
    ImGui::TextColored(ImVec4(0.8f, 0.7f, 0.2f, 1.0f), "SkipAlready — NPC Macro Manager");
    ImGui::Separator();

    // ---- Recording section ----
    if (MacroPlayer_IsPlaying()) {
        ImGui::TextDisabled("Recording unavailable during playback.");
    } else if (!Recorder_IsActive()) {
        ImGui::InputText("New macro name", s_NewName, sizeof(s_NewName));
        ImGui::SameLine();
        if (ImGui::Button("Start Recording")) {
            if (s_NewName[0] != '\0') {
                Recorder_Start(std::string(s_NewName));
                s_NewName[0] = '\0';
            }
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

    for (int i = 0; i < (int)g_Macros.size(); ++i) {
        auto& m = g_Macros[i];
        ImGui::PushID(i);

        if (ImGui::Checkbox("##en", &m.enabled)) SA_SaveMacros();
        ImGui::SameLine();

        if (s_EditIndex == i) {
            // Inline edit mode
            ImGui::SetNextItemWidth(160.0f);
            ImGui::InputText("##name", s_EditName, sizeof(s_EditName));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70.0f);
            ImGui::InputFloat("Radius", &m.proximityRadius, 10.0f, 50.0f, "%.0f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(50.0f);
            ImGui::InputInt("Repeat", &m.repeatCount);
            m.repeatCount = std::max(1, m.repeatCount);
            ImGui::SameLine();
            if (ImGui::Button("Save")) {
                m.name      = s_EditName;
                s_EditIndex = -1;
                SA_SaveMacros();
            }
        } else {
            ImGui::Text("%s  (%.0f units, x%d, %d clicks)",
                m.name.c_str(), m.proximityRadius, m.repeatCount, (int)m.clicks.size());
            ImGui::SameLine();
            if (ImGui::SmallButton("Edit")) {
                s_EditIndex = i;
                strncpy(s_EditName, m.name.c_str(), sizeof(s_EditName) - 1);
                s_EditName[sizeof(s_EditName) - 1] = '\0';
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Delete")) {
                ProximityMonitor_OnMacroDeleted(i);
                g_Macros.erase(g_Macros.begin() + i);
                SA_SaveMacros();
                if (s_EditIndex == i)
                    s_EditIndex = -1;
                else if (s_EditIndex > i)
                    --s_EditIndex;
                else if (s_EditIndex >= (int)g_Macros.size())
                    s_EditIndex = -1;
                --i;
            }
        }

        ImGui::PopID();
    }
}

void UI_RenderOverlay()
{
    ProximityMonitor_Tick();

    ImGuiIO& io = ImGui::GetIO();
    float w = 320.0f;

    // Playback progress bar
    if (MacroPlayer_IsPlaying()) {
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
        return; // don't show proximity prompt while playing
    }

    // Proximity prompt
    int idx = ProximityMonitor_TriggeredIndex();
    if (idx < 0 || idx >= (int)g_Macros.size()) return;

    Macro& m = g_Macros[idx];

    ImGui::SetNextWindowPos(
        ImVec2((io.DisplaySize.x - w) * 0.5f, io.DisplaySize.y - 80.0f - 60.0f),
        ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, 80.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.85f);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove        |
                             ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##SkipPrompt", nullptr, flags)) {
        ImGui::Text("Skip: %s", m.name.c_str());
        ImGui::Spacing();
        if (ImGui::Button("Run macro")) {
            MacroPlayer_Play(m);
            ProximityMonitor_Dismiss(idx);
        }
        ImGui::SameLine();
        if (ImGui::Button("Skip this time")) {
            ProximityMonitor_Dismiss(idx);
        }
        ImGui::SameLine();
        if (ImGui::Button("Disable")) {
            m.enabled = false;
            ProximityMonitor_Dismiss(idx);
            SA_SaveMacros();
        }
    }
    ImGui::End();
}
