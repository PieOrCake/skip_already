#pragma once
#include <windows.h>

/// WndProc callback — intercepts input events for macro recording.
UINT Recorder_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
