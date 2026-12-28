// Mirror mode of the vehicle editor: whatever is changed on one side of a mirror plane is repeated
// on the other. F3 opens its settings.
#pragma once
#include "canvas.h"

struct Mirror {
    struct Axis { bool on; int offset; } axis[3];   // x, y, z; offset in half connector widths
    bool any() const { return axis[0].on || axis[1].on || axis[2].on; }
};
extern Mirror g_mirror;                 // kept until the game is closed

float mirrorPlane(int axis);            // position of a plane in the space of the vehicle
struct Extent { Vec3 lo, hi; };
Extent mirrorExtent();                  // of the parts of the vehicle
void mirrorMeasure(void* editor);       // brings it up to date
const char* mirrorNote();               // what could not be mirrored just now, "" = nothing

void mirrorEdit(void* editor, void* game);  // after the editor has handled the input of a frame
void mirrorBefore(void* editor);            // ... and before that
void mirrorForget(bool left);                // left: the editor was left, not just interrupted

void mirrorUpdate(void* game);          // once per frame, draws the planes
bool installMirrorEdit();
bool installMirror();
