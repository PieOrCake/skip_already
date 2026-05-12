#pragma once
#include "Macro.h"
#include <vector>

struct SparkEntry { float x, y, t; }; // client coords + timestamp (seconds, steady_clock)

// Begin playing a macro (non-blocking — spawns a thread).
// initialDelayMs: optional delay before the first click (e.g. wait for NPC dialog to open).
void MacroPlayer_Play(const Macro& macro, int initialDelayMs = 0);

// Request early stop; safe to call from any thread
void MacroPlayer_Stop();

// True while playback thread is running
bool MacroPlayer_IsPlaying();

// Current repeat iteration (1-based) and total — for UI display
int  MacroPlayer_CurrentRepeat();
int  MacroPlayer_TotalRepeats();

// Signal stop and block until playback thread finishes (call from AddonUnload)
void MacroPlayer_WaitStop();

// Drain pending click sparkles into out (call from render thread each frame)
void MacroPlayer_DrainSparks(std::vector<SparkEntry>& out);
