// One-line explanations shown at the bottom of the screen for the selected setting.
#include "params.h"

namespace {
struct Hint { PartKind kind; int8_t id; int8_t value; const char* text; };  // value -1 = any

#define MOTION(kind) \
    {kind, MP_MODE, MODE_HOLD, "Hold: moves while the key is held down"}, \
    {kind, MP_MODE, MODE_TOGGLE, "Toggle: one tap starts the movement, the next tap stops it"}, \
    {kind, MP_MODE, MODE_STEP, "Step: every tap moves by one fixed step"}, \
    {kind, MP_MODE, MODE_FOLLOW, "Follow input: goes to the end position while held, then back to rest"}, \
    {kind, MP_SPEED, -1, "100 % is the original speed"}, \
    {kind, MP_RAMP, -1, "Time to reach full speed and to slow down again"}, \
    {kind, MP_ANALOG, -1, "Trigger or stick position sets the speed"}, \
    {kind, MP_REST, -1, "Position used by auto return and follow input"}, \
    {kind, MP_RETURN_SPEED, -1, "Speed on the way back to the rest position"}, \
    {kind, MP_FORCE, -1, "How firmly the joint holds and pushes"}

const Hint kHints[] = {
    MOTION(KIND_SERVO),
    MOTION(KIND_PISTON),
    {KIND_SERVO, MP_LIMITS, -1, "The servo stops at the two chosen angles"},
    {KIND_WHEEL, WP_FORCE, -1, "100 % is the original motor, 0 % lets the wheel roll freely"},
    {KIND_WHEEL, WP_SPEED_LIMIT, -1, "The motor stops pushing above this speed"},
    {KIND_WHEEL, WP_THROTTLE_RATE, -1, "How quickly the motor reaches full power"},
    {KIND_WHEEL, WP_BRAKE, -1, "Brakes harder than usual when no drive key is pressed"},
    {KIND_WHEEL, WP_STEER_ANGLE, -1, "0 % turns steering off for this wheel"},
    {KIND_WHEEL, WP_GRIP, -1, "Low values let the wheel drift sideways"},
    {KIND_WHEEL, WP_SPRING, -1, "Higher values carry heavier loads"},
    {KIND_WHEEL, WP_DAMPING, -1, "Higher values reduce bouncing"},
    {KIND_WHEEL, WP_CRUISE, -1, "Tap to keep driving, tap the opposite key to stop"},
    {KIND_ROCKET, RP_THRUST, -1, "More thrust also burns more fuel"},
    {KIND_ROCKET, RP_ANALOG, -1, "Trigger or stick position sets the thrust"},
    {KIND_DISPENSER, DP_INTERVAL, -1, "Time between two balls while the key is held"},
    {KIND_HOOK, GP_WINCH_SPEED, -1, "Speed for reeling the rope in and out"},
#define LOGIC(kind) \
    {kind, LP_OUTPUT, OUT_NORMAL, "Normal: works like the original part"}, \
    {kind, LP_OUTPUT, OUT_TOGGLE, "Toggle: every new signal switches the output on or off"}, \
    {kind, LP_OUTPUT, OUT_PULSE, "Single pulse: every new signal gives one short output"}, \
    {kind, LP_OUTPUT, OUT_BLINK, "Blink: switches on and off while the signal lasts"}, \
    {kind, LP_ON_DELAY, -1, "The signal has to last this long before the output reacts"}, \
    {kind, LP_OFF_DELAY, -1, "The output stays on for this long after the signal ends"}
    LOGIC(KIND_LOGIC),
    LOGIC(KIND_SWITCH),
    {KIND_LIGHT, LT_ACTIVATION, LIGHT_TOGGLE, "Toggle: each press switches the light on or off"},
    {KIND_LIGHT, LT_ACTIVATION, LIGHT_HOLD, "Hold: the light is on while the key is pressed"},
    {KIND_LIGHT, LT_ACTIVATION, LIGHT_AUTO, "On at night: switches by itself, the key overrides it"},
    {KIND_LIGHT, LT_TILT, -1, "Tilts the lamp in its bracket"},
    {KIND_LIGHT, LT_BRIGHTNESS, -1, "Lamps look weaker in daylight"},
    {KIND_GAUGE, SM_START_ON, -1, "The key switches the display on and off while driving"},
    {KIND_GAUGE, SM_TILT, -1, "Tilts the dial in its bracket"},
    {KIND_GAUGE, SM_MEASURE, 0, "Speed: in any direction, also up and down"},
    {KIND_GAUGE, SM_MEASURE, 1, "Ground speed: ignores climbing and falling"},
    {KIND_GAUGE, SM_MEASURE, 2, "Climb rate: how fast the vehicle rises or falls"},
    {KIND_GAUGE, SM_SCALE, -1, "Speed at which the needle reaches its end stop"},
    {KIND_GAUGE, SM_ON_SCREEN, -1, "Also shows the speed in the corner of the screen while driving"},
};

const char* const kGeneral = "Changes apply to this part only and are saved with the vehicle";
}  // namespace

const char* paramHint(PartKind kind, int id, int value) {
    for (const Hint& h : kHints)
        if (h.kind == kind && h.id == id && (h.value < 0 || h.value == value)) return h.text;
    return kGeneral;
}
