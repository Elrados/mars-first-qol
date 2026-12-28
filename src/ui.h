// Settings panel of a part, and the building blocks for further panels in the vehicle editor.
#pragma once
#include "uikit.h"

extern bool (*sliderChanged)(void*, float*, void*);
extern void (*sliderSet)(void*, float, void*);
extern bool (*tickChanged)(void*, bool*, void*);
extern void (*tickSet)(void*, bool, void*);
extern Il2CppClass *cSlider, *cTick;

// Templates from the game and copies of them; "ed" is the VehicleEditor.
void* settingsSlider(void* ed);
void* makeButton(void* ed, void* parent, const char* name, float x, float y, float width);
void* labelFor(void* ed, void* row, const char* name, const char* source, float x, float y);

bool installUiHooks();
