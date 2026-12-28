// Minimal x64 inline hook engine.
#pragma once
#include "common.h"

// Redirect target to detour. *original receives a callable trampoline.
// Returns false (and leaves the target untouched) if the prologue cannot be relocated.
bool installHook(void* target, void* detour, void** original);
void enableHooks();  // write all prepared hooks at once
