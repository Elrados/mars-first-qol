// Needle and digits of the speedometer part (see newparts.h).
#pragma once

const int kSpeedometer = 3;     // place in the list of new parts

void restNeedle(void* needle);          // turns the needle to the start of the scale
void speedometersUpdate(void* game);   // once per frame
bool installSpeedometer();
