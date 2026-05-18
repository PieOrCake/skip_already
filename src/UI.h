#pragma once

// Must be called once after ImGui context is set up
void UI_BuildTheme();

// Registered with Nexus for the options panel
void UI_RenderSettings();

// Registered with Nexus for in-game overlay (proximity prompt + playback bar)
void UI_RenderOverlay();
