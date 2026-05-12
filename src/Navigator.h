#pragma once

// Begin navigating to a recorded macro's location.
void Navigator_Start(int macroIndex);

// Cancel navigation.
void Navigator_Stop();

// True when a navigation target is set and the macro index is still valid.
bool Navigator_IsActive();

// Returns the macro index being navigated to, or -1 if inactive.
int  Navigator_TargetIndex();

// True when the player is on the same map as the navigation target.
bool Navigator_OnCorrectMap();
