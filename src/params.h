// Definition of every tunable setting, grouped by part kind.
// Values are stored per vehicle node as "value - default", so an all-zero block is vanilla.
#pragma once
#include "common.h"

enum PartKind : uint8_t {
    KIND_NONE, KIND_SERVO, KIND_PISTON, KIND_WHEEL, KIND_ROCKET, KIND_RCS, KIND_MAGNET,
    KIND_GRAVITY, KIND_SWITCH, KIND_HOLDABLE, KIND_DISPENSER, KIND_HOOK, KIND_LOGIC, KIND_LIGHT, KIND_GAUGE, KIND_COUNT
};

const int kMaxParams = 16;

// Motion parts (servo and piston share the same ids; piston values are percent of stroke).
enum { MP_MODE, MP_SPEED, MP_STEP, MP_RAMP, MP_ANALOG, MP_LIMITS, MP_LOWER, MP_UPPER, MP_REST, MP_RETURN_SPEED, MP_FORCE };
enum { MODE_HOLD, MODE_TOGGLE, MODE_STEP, MODE_FOLLOW };

enum { WP_FORCE, WP_SPEED_LIMIT, WP_THROTTLE_RATE, WP_BRAKE, WP_CRUISE, WP_INVERT_DRIVE, WP_STEER_ANGLE,
       WP_STEER_RATE, WP_INVERT_STEER, WP_GRIP, WP_SPRING, WP_DAMPING, WP_MAGNET_HOLD, WP_MAGNET_START };

enum { RP_THRUST, RP_ACTIVATION, RP_ANALOG, RP_RAMP };                       // rocket
enum { CP_THRUST, CP_PITCH, CP_ROLL, CP_YAW };                               // RCS
enum { TP_ACTIVATION, TP_START_ON };                                         // latching parts (default: toggle)
enum { HP_ACTIVATION };                                                      // momentary parts (default: hold)
enum { DP_INTERVAL, DP_SINGLE };                                             // dispenser
enum { GP_WINCH_SPEED };                                                     // grappling hook
enum { LP_OUTPUT, LP_ON_DELAY, LP_OFF_DELAY, LP_PULSE, LP_SWITCH_HOLD, LP_SWITCH_START };  // logic parts and switch
enum { OUT_NORMAL, OUT_TOGGLE, OUT_PULSE, OUT_BLINK };

enum { LT_ACTIVATION, LT_START_ON, LT_TILT, LT_BRIGHTNESS, LT_RANGE, LT_WIDTH, LT_COLOR };  // lamps
enum { LIGHT_TOGGLE, LIGHT_HOLD, LIGHT_AUTO };
enum { SM_START_ON, SM_TILT, SM_UNIT, SM_SCALE, SM_MEASURE, SM_COLOR, SM_ON_SCREEN };  // speedometer
enum { MEASURE_SPEED, MEASURE_GROUND, MEASURE_CLIMB };
const int kPartMark = kMaxParams - 1;  // only in saved data: this horn is really new part number (value - 1)

enum ParamType : uint8_t { PT_SLIDER, PT_TOGGLE, PT_CHOICE };

struct ParamDef {
    uint8_t id;
    ParamType type;
    int16_t min, max, step, def;
    int16_t scale;          // displayed value = value / scale
    const char* unit;
    const char* label;      // English, see i18n.h
    const char* choices;    // '|' separated option names for PT_CHOICE
    int8_t needParam;       // row is only shown if this parameter ...
    uint16_t needMask;      // ... has one of the values in this bit mask (-1 = always shown)
};

const ParamDef* paramDefs(PartKind kind, int* count);
const ParamDef* findParam(PartKind kind, int id);
// Explanation of a setting (or of the chosen option) in English; a general note if there is none.
const char* paramHint(PartKind kind, int id, int value);
