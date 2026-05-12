#pragma once
#include <windows.h>
#include "Macro.h"

// Returns true when actively recording
bool Recorder_IsActive();

// Begin recording — saves current MumbleLink position into a new Macro
void Recorder_Start(const std::string& name);

// Stop recording — appends completed macro to g_Macros
void Recorder_Stop();

// Discard the current recording without saving
void Recorder_Cancel();

// WndProc callback registered with Nexus — intercepts LMB clicks during recording
UINT Recorder_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
