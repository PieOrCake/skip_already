#pragma once

// Called from AddonLoad / AddonUnload
void ProximityMonitor_Start();
void ProximityMonitor_Stop();

// Called each render frame from UI_RenderOverlay
void ProximityMonitor_Tick();

// Index of the macro currently triggered (-1 if none)
int  ProximityMonitor_TriggeredIndex();

// Call when the player dismisses the prompt — suppresses re-trigger until out of range
void ProximityMonitor_Dismiss(int macroIndex);

// Call immediately after erasing g_Macros[idx] — keeps state vectors in sync
void ProximityMonitor_OnMacroDeleted(int idx);
