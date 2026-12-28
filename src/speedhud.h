// Speed on the screen: a sibling of the fuel gauge in the bottom left corner.
#pragma once

struct SpeedReading {
    int number;             // as shown on the part, in its unit
    float share;            // position of the needle, 0 to 1
    int scale;              // speed at the end of the scale
    const char* unit;
};

void speedHudUpdate(void* game, const SpeedReading* reading);   // once per frame, null = no speedometer is on
bool installSpeedHud();
