#include "params.h"

namespace {

#define ALWAYS -1, 0
#define BIT(n) (1 << (n))

const ParamDef kServo[] = {
    {MP_MODE, PT_CHOICE, 0, 3, 1, 0, 1, "", "Control mode", "Hold|Toggle|Step|Follow input", ALWAYS},
    {MP_SPEED, PT_SLIDER, 5, 400, 5, 100, 1, " %", "Speed", nullptr, ALWAYS},
    {MP_STEP, PT_SLIDER, 1, 180, 1, 15, 1, "°", "Step size", nullptr, MP_MODE, BIT(MODE_STEP)},
    {MP_RAMP, PT_SLIDER, 0, 30, 1, 0, 10, " s", "Soft start / stop", nullptr, ALWAYS},
    {MP_ANALOG, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Analog speed (gamepad)", nullptr, MP_MODE, BIT(MODE_HOLD)},
    {MP_LIMITS, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Limit angle", nullptr, MP_MODE, BIT(MODE_HOLD) | BIT(MODE_TOGGLE) | BIT(MODE_STEP)},
    {MP_LOWER, PT_SLIDER, -180, 0, 5, -90, 1, "°", "Smallest angle", nullptr, ALWAYS},
    {MP_UPPER, PT_SLIDER, 0, 180, 5, 90, 1, "°", "Largest angle", nullptr, ALWAYS},
    {MP_REST, PT_SLIDER, -180, 180, 5, 0, 1, "°", "Rest angle", nullptr, ALWAYS},
    {MP_RETURN_SPEED, PT_SLIDER, 5, 400, 5, 100, 1, " %", "Return speed", nullptr, ALWAYS},
    {MP_FORCE, PT_SLIDER, 10, 400, 10, 100, 1, " %", "Force", nullptr, ALWAYS},
};

const ParamDef kPiston[] = {
    {MP_MODE, PT_CHOICE, 0, 3, 1, 0, 1, "", "Control mode", "Hold|Toggle|Step|Follow input", ALWAYS},
    {MP_SPEED, PT_SLIDER, 5, 400, 5, 100, 1, " %", "Speed", nullptr, ALWAYS},
    {MP_STEP, PT_SLIDER, 1, 100, 1, 10, 1, " %", "Step size", nullptr, MP_MODE, BIT(MODE_STEP)},
    {MP_RAMP, PT_SLIDER, 0, 30, 1, 0, 10, " s", "Soft start / stop", nullptr, ALWAYS},
    {MP_ANALOG, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Analog speed (gamepad)", nullptr, MP_MODE, BIT(MODE_HOLD)},
    {MP_LOWER, PT_SLIDER, 0, 100, 5, 0, 1, " %", "Shortest length", nullptr, ALWAYS},
    {MP_UPPER, PT_SLIDER, 0, 100, 5, 100, 1, " %", "Longest length", nullptr, ALWAYS},
    {MP_REST, PT_SLIDER, 0, 100, 5, 0, 1, " %", "Rest length", nullptr, ALWAYS},
    {MP_RETURN_SPEED, PT_SLIDER, 5, 400, 5, 100, 1, " %", "Return speed", nullptr, ALWAYS},
    {MP_FORCE, PT_SLIDER, 10, 400, 10, 100, 1, " %", "Force", nullptr, ALWAYS},
};

const ParamDef kWheel[] = {
    {WP_FORCE, PT_SLIDER, 0, 300, 10, 100, 1, " %", "Motor power", nullptr, ALWAYS},
    {WP_SPEED_LIMIT, PT_SLIDER, 0, 200, 5, 0, 1, " km/h", "Speed limit", nullptr, ALWAYS},
    {WP_THROTTLE_RATE, PT_SLIDER, 10, 500, 10, 100, 1, " %", "Throttle response", nullptr, ALWAYS},
    {WP_BRAKE, PT_SLIDER, 0, 100, 10, 0, 1, " %", "Extra brake (no throttle)", nullptr, ALWAYS},
    {WP_STEER_ANGLE, PT_SLIDER, 0, 200, 10, 100, 1, " %", "Steering angle", nullptr, ALWAYS},
    {WP_STEER_RATE, PT_SLIDER, 10, 400, 10, 100, 1, " %", "Steering speed", nullptr, ALWAYS},
    {WP_GRIP, PT_SLIDER, 10, 300, 10, 100, 1, " %", "Side grip", nullptr, ALWAYS},
    {WP_SPRING, PT_SLIDER, 20, 400, 10, 100, 1, " %", "Suspension stiffness", nullptr, ALWAYS},
    {WP_DAMPING, PT_SLIDER, 20, 400, 10, 100, 1, " %", "Suspension damping", nullptr, ALWAYS},
    {WP_CRUISE, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Lock throttle (cruise)", nullptr, ALWAYS},
    {WP_INVERT_DRIVE, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Invert drive", nullptr, ALWAYS},
    {WP_INVERT_STEER, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Invert steering", nullptr, ALWAYS},
    {WP_MAGNET_HOLD, PT_CHOICE, 0, 1, 1, 0, 1, "", "Magnet key", "Toggle|Hold", ALWAYS},
    {WP_MAGNET_START, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Magnet on at start", nullptr, ALWAYS},
};

const ParamDef kRocket[] = {
    {RP_ACTIVATION, PT_CHOICE, 0, 1, 1, 0, 1, "", "Control mode", "Hold|Toggle", ALWAYS},
    {RP_THRUST, PT_SLIDER, 5, 300, 5, 100, 1, " %", "Thrust (and fuel use)", nullptr, ALWAYS},
    {RP_RAMP, PT_SLIDER, 0, 30, 1, 0, 10, " s", "Soft start / stop", nullptr, ALWAYS},
    {RP_ANALOG, PT_TOGGLE, 0, 1, 1, 0, 1, "", "Analog thrust (gamepad)", nullptr, RP_ACTIVATION, BIT(0)},
};

const ParamDef kRcs[] = {
    {CP_THRUST, PT_SLIDER, 10, 300, 10, 100, 1, " %", "Thrust", nullptr, ALWAYS},
    {CP_PITCH, PT_SLIDER, 0, 200, 10, 100, 1, " %", "Pitch strength", nullptr, ALWAYS},
    {CP_ROLL, PT_SLIDER, 0, 200, 10, 100, 1, " %", "Roll strength", nullptr, ALWAYS},
    {CP_YAW, PT_SLIDER, 0, 200, 10, 100, 1, " %", "Yaw strength", nullptr, ALWAYS},
};

const ParamDef kLatching[] = {
    {TP_ACTIVATION, PT_CHOICE, 0, 1, 1, 0, 1, "", "Control mode", "Toggle|Hold", ALWAYS},
    {TP_START_ON, PT_TOGGLE, 0, 1, 1, 0, 1, "", "On at start", nullptr, TP_ACTIVATION, BIT(0)},
};

const ParamDef kHoldable[] = {
    {HP_ACTIVATION, PT_CHOICE, 0, 1, 1, 0, 1, "", "Control mode", "Hold|Toggle", ALWAYS},
};

const ParamDef kDispenser[] = {
    {DP_INTERVAL, PT_SLIDER, 1, 50, 1, 2, 10, " s", "Interval", nullptr, ALWAYS},
    {DP_SINGLE, PT_TOGGLE, 0, 1, 1, 0, 1, "", "One per key press", nullptr, ALWAYS},
};

const ParamDef kHook[] = {
    {GP_WINCH_SPEED, PT_SLIDER, 10, 400, 10, 100, 1, " %", "Winch speed", nullptr, ALWAYS},
};

#define LOGIC_ROWS \
    {LP_OUTPUT, PT_CHOICE, 0, 3, 1, 0, 1, "", "Output", "Normal|Toggle|Single pulse|Blink", ALWAYS}, \
    {LP_PULSE, PT_SLIDER, 1, 100, 1, 5, 10, " s", "Pulse length", nullptr, LP_OUTPUT, BIT(OUT_PULSE) | BIT(OUT_BLINK)}, \
    {LP_ON_DELAY, PT_SLIDER, 0, 100, 1, 0, 10, " s", "Switch-on delay", nullptr, ALWAYS}, \
    {LP_OFF_DELAY, PT_SLIDER, 0, 100, 1, 0, 10, " s", "Switch-off delay", nullptr, ALWAYS}

const ParamDef kLogic[] = {LOGIC_ROWS};

const ParamDef kSwitch[] = {
    {LP_SWITCH_HOLD, PT_CHOICE, 0, 1, 1, 0, 1, "", "Control mode", "Toggle|Hold", ALWAYS},
    {LP_SWITCH_START, PT_TOGGLE, 0, 1, 1, 0, 1, "", "On at start", nullptr, LP_SWITCH_HOLD, BIT(0)},
    LOGIC_ROWS,
};

const ParamDef kLight[] = {
    {LT_ACTIVATION, PT_CHOICE, 0, 2, 1, 0, 1, "", "Control mode", "Toggle|Hold|On at night", ALWAYS},
    {LT_START_ON, PT_TOGGLE, 0, 1, 1, 0, 1, "", "On at start", nullptr, LT_ACTIVATION, BIT(LIGHT_TOGGLE)},
    {LT_TILT, PT_SLIDER, -90, 90, 5, 0, 1, "°", "Tilt", nullptr, ALWAYS},
    {LT_BRIGHTNESS, PT_SLIDER, 25, 250, 25, 100, 1, " %", "Brightness", nullptr, ALWAYS},
    {LT_RANGE, PT_SLIDER, 25, 200, 5, 100, 1, " %", "Range", nullptr, ALWAYS},
    {LT_WIDTH, PT_SLIDER, 40, 160, 5, 100, 1, " %", "Beam width", nullptr, ALWAYS},
    {LT_COLOR, PT_CHOICE, 0, 4, 1, 0, 1, "", "Colour", "Warm|White|Blue|Green|Red", ALWAYS},
};

const ParamDef kGauge[] = {
    {SM_START_ON, PT_TOGGLE, 0, 1, 1, 1, 1, "", "On at start", nullptr, ALWAYS},
    {SM_TILT, PT_SLIDER, -90, 90, 5, 0, 1, "°", "Tilt", nullptr, ALWAYS},
    {SM_MEASURE, PT_CHOICE, 0, 2, 1, 0, 1, "", "Display", "Speed|Ground speed|Climb rate", ALWAYS},
    {SM_UNIT, PT_CHOICE, 0, 2, 1, 0, 1, "", "Unit", "km/h|mph|m/s", ALWAYS},
    {SM_SCALE, PT_SLIDER, 20, 500, 20, 200, 1, "", "End of scale", nullptr, ALWAYS},
    {SM_COLOR, PT_CHOICE, 0, 4, 1, 0, 1, "", "Colour", "Warm|White|Blue|Green|Red", ALWAYS},
    {SM_ON_SCREEN, PT_TOGGLE, 0, 1, 1, 1, 1, "", "Show on screen", nullptr, ALWAYS},
};

}  // namespace

const ParamDef* paramDefs(PartKind kind, int* count) {
#define TABLE(k, t) case k: *count = (int)(sizeof(t) / sizeof(t[0])); return t;
    switch (kind) {
        TABLE(KIND_SERVO, kServo)
        TABLE(KIND_PISTON, kPiston)
        TABLE(KIND_WHEEL, kWheel)
        TABLE(KIND_ROCKET, kRocket)
        TABLE(KIND_RCS, kRcs)
        TABLE(KIND_MAGNET, kLatching)
        TABLE(KIND_GRAVITY, kLatching)
        TABLE(KIND_SWITCH, kSwitch)
        TABLE(KIND_HOLDABLE, kHoldable)
        TABLE(KIND_DISPENSER, kDispenser)
        TABLE(KIND_HOOK, kHook)
        TABLE(KIND_LOGIC, kLogic)
        TABLE(KIND_LIGHT, kLight)
        TABLE(KIND_GAUGE, kGauge)
        default: *count = 0; return nullptr;
    }
#undef TABLE
}

const ParamDef* findParam(PartKind kind, int id) {
    int n;
    const ParamDef* d = paramDefs(kind, &n);
    for (int i = 0; i < n; i++)
        if (d[i].id == id) return &d[i];
    return nullptr;
}
