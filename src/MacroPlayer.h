#pragma once
#include "Macro.h"

/// Play back the given macro.
void MacroPlayer_Play(const Macro& macro);

/// Stop any currently-playing macro.
void MacroPlayer_Stop();

/// Returns true if a macro is currently playing.
bool MacroPlayer_IsPlaying();
