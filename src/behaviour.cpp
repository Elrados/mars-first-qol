// Driving behaviour of tuned parts. Every hook falls through to the original code
// if the part has no custom settings.
#include "node.h"
#include "hook.h"
#include "behaviour.h"

namespace {

float (*getDeltaTime)();
float (*deltaAngle)(float, float, void*);

// Part

// Four bits per key. Keys of the player and signals of logic parts are stored apart, the stronger one counts.
inline int key(void* part, int i) {
    int a = fld<uint32_t>(part, PART_INPUT) >> (4 * i) & 15, b = fld<uint32_t>(part, PART_VIRTUAL_INPUT) >> (4 * i) & 15;
    return a > b ? a : b;
}
inline bool pressed(void* part, int i) { return key(part, i) > 7; }
inline void setKey(void* part, int i, int v) {
    uint32_t& in = fld<uint32_t>(part, PART_INPUT);
    in = (in & ~(15u << (4 * i))) | ((uint32_t)v << (4 * i));
    fld<uint32_t>(part, PART_VIRTUAL_INPUT) &= ~(15u << (4 * i));
}
// Analog strength of a key; a digital press gives 1.
inline float analog(void* part, int i) { int v = key(part, i); return v <= 1 ? 0.f : v / 15.f; }

// Restores the inputs after an original function ran with modified ones.
struct InputGuard {
    void* p; uint32_t saved, savedVirtual;
    explicit InputGuard(void* part) : p(part), saved(fld<uint32_t>(part, PART_INPUT)), savedVirtual(fld<uint32_t>(part, PART_VIRTUAL_INPUT)) {}
    ~InputGuard() { fld<uint32_t>(p, PART_INPUT) = saved; fld<uint32_t>(p, PART_VIRTUAL_INPUT) = savedVirtual; }
};
// Temporarily replaces a float field.
struct FloatGuard {
    float* p; float saved;
    FloatGuard(void* obj, int off, float v) : p(&fld<float>(obj, off)), saved(*p) { *p = v; }
    ~FloatGuard() { *p = saved; }
};

#ifdef DEBUG_SERVER
}
struct ForcedInput { void* node; uint32_t input; } g_forced[32];  // key states injected by the test server
namespace {
void applyForcedInput(void* part) {
    void* node = fld<void*>(part, PART_NODE);
    for (ForcedInput& f : g_forced) if (f.node == node && node) fld<uint32_t>(part, PART_INPUT) = f.input;
}
}
void debugForceInput(void* part) { applyForcedInput(part); }
namespace {
#else
inline void applyForcedInput(void*) {}
#endif

struct Tuned {
    void* node;
    PartKind kind;
    Runtime* rt;
    bool fresh;   // first call for this part object
    int get(int id) const { return nodeGet(node, kind, id); }
    float pct(int id) const { return get(id) / 100.f; }
    explicit operator bool() const { return node != nullptr; }
};

// Settings of a part, or an empty value for untuned parts. Input hooks pass forInput and see
// fresh = true exactly once per part object.
Tuned tuned(void* part, PartKind kind, bool forInput = false) {
    void* node = fld<void*>(part, PART_NODE);
    if (forInput) applyForcedInput(part);
    if (!nodeIsTuned(node)) return {nullptr, kind, nullptr, false};
    Runtime* rt = &ext(node)->rt;
    if (rt->part != part) { memset(rt, 0, sizeof *rt); rt->part = part; }
    bool fresh = forInput && !rt->started;
    if (forInput) rt->started = 1;
    return {node, kind, rt, fresh};
}

inline bool edge(uint8_t& was, bool now) { bool e = now && !was; was = now; return e; }

inline float approach(float v, float to, float step) { return v < to ? fminf(v + step, to) : fmaxf(v - step, to); }

// ---------------------------------------------------------------------------------------------
// Servo and piston share one motion controller.

struct Motion {
    float* pos;          // commanded position
    float lo, hi;        // allowed range
    bool limited;        // false: endless rotation
    float rest;
    float base;          // original speed in units per second
    float unit;          // position units per step setting unit
};


Motion servoMotion(void* p, const Tuned& t) {
    void* so = fld<void*>(p, PART_SO);
    Motion m;
    m.pos = &fld<float>(p, SV_TARGET);
    m.limited = fld<bool>(so, SO_SERVO_LIMIT);
    m.lo = m.limited ? fld<float>(so, SO_SERVO_MIN) : -1e9f;
    m.hi = m.limited ? fld<float>(so, SO_SERVO_MAX) : 1e9f;
    if (t.get(MP_LIMITS) || t.get(MP_MODE) == MODE_FOLLOW) {
        m.limited = true;
        m.lo = fmaxf(m.lo, (float)t.get(MP_LOWER));
        m.hi = fminf(m.hi, (float)t.get(MP_UPPER));
        if (m.lo > m.hi) m.lo = m.hi;
    }
    m.rest = clampf((float)t.get(MP_REST), m.lo, m.hi);
    m.base = fld<float>(so, SO_SERVO_SPEED);
    m.unit = 1;
    return m;
}

Motion pistonMotion(void* p, const Tuned& t) {
    void* so = fld<void*>(p, PART_SO);
    float mn = fld<float>(so, SO_PISTON_MIN), mx = fld<float>(so, SO_PISTON_MAX), len = mx - mn;
    int lo = t.get(MP_LOWER), hi = t.get(MP_UPPER);
    if (lo > hi) { int s = lo; lo = hi; hi = s; }
    Motion m;
    m.pos = &fld<float>(p, PI_TARGET);
    m.limited = true;
    m.lo = mn + len * lo / 100.f;
    m.hi = mn + len * hi / 100.f;
    int rest = t.get(MP_REST);
    m.rest = clampf(rest ? mn + len * rest / 100.f : clampf(0, mn, mx), m.lo, m.hi);
    m.base = fld<float>(so, SO_PISTON_SPEED);
    m.unit = len / 100.f;
    return m;
}

// Endless rotation: use the turn closest to the current position.
float nearestTurn(const Motion& m, float goal) {
    return m.limited ? goal : *m.pos + deltaAngle(*m.pos, goal, nullptr);
}

// Called once per rendered frame: turns key states into a direction or a target position.
void motionInput(void* part, const Tuned& t, const Motion& m) {
    Runtime& r = *t.rt;
    int mode = t.get(MP_MODE);
    bool autoReturn = fld<bool>(t.node, NODE_AUTO_RETURN);
    bool up = pressed(part, 0), down = pressed(part, 1);
    if (t.fresh) { r.wasDown = up; r.wasDown2 = down; }
    bool upEdge = edge(r.wasDown, up), downEdge = edge(r.wasDown2, down);
    auto goRest = [&] { r.goal = nearestTurn(m, m.rest); r.hasGoal = r.returning = 1; };
    r.level = 1;
    switch (mode) {
        case MODE_HOLD: {
            float a = analog(part, 0), b = analog(part, 1);
            bool useAnalog = t.get(MP_ANALOG);
            float d = useAnalog ? a - b : up ? 1.f : down ? -1.f : 0.f;
            r.hasGoal = r.returning = 0;
            r.dir = d > 0 ? 1.f : d < 0 ? -1.f : 0.f;
            r.level = useAnalog ? fabsf(d) : 1.f;
            if (d == 0) { r.level = 1; if (autoReturn) goRest(); }
            break;
        }
        case MODE_TOGGLE:
            if (upEdge || downEdge) {
                float d = upEdge ? 1.f : -1.f;
                r.dir = r.dir == d ? 0.f : d;
                r.hasGoal = r.returning = 0;
                if (r.dir == 0 && autoReturn) goRest();
            }
            break;
        case MODE_STEP:
            if (upEdge != downEdge) {
                float from = r.hasGoal && !r.returning ? r.goal : *m.pos;
                r.goal = clampf(from + (upEdge ? 1 : -1) * t.get(MP_STEP) * m.unit, m.lo, m.hi);
                r.hasGoal = 1;
                r.dir = 0;
            }
            break;
        case MODE_FOLLOW: {
            float a = clampf(analog(part, 0) - analog(part, 1), -1, 1);
            r.goal = m.rest + (a > 0 ? a * (m.hi - m.rest) : a * (m.rest - m.lo));
            r.hasGoal = 1;
            r.returning = a == 0;
            r.dir = 0;
            break;
        }
    }
}

// Called every physics step. Returns the distance to move the commanded position by.
float motionStep(const Tuned& t, const Motion& m, float dt) {
    Runtime& r = *t.rt;
    float speed = m.base * t.pct(r.returning ? MP_RETURN_SPEED : MP_SPEED) * r.level;
    float ramp = t.get(MP_RAMP) / 10.f;
    float accel = ramp > 0 ? m.base * t.pct(MP_SPEED) / ramp : 0;
    float want = r.dir * speed, err = 0;
    if (r.hasGoal) {
        err = r.goal - *m.pos;
        float v = fminf(speed, fabsf(err) / dt);
        if (accel > 0) v = fminf(v, sqrtf(2 * accel * fabsf(err)) + accel * dt);
        want = err > 0 ? v : -v;
    } else if (m.limited && accel > 0 && r.dir != 0) {
        float room = r.dir > 0 ? m.hi - *m.pos : *m.pos - m.lo;
        want = r.dir * fminf(speed, sqrtf(2 * accel * fmaxf(room, 0)) + accel * dt);
    }
    r.vel = accel > 0 ? approach(r.vel, want, accel * dt) : want;
    float step = r.vel * dt;
    if (r.hasGoal && fabsf(step) >= fabsf(err)) { step = err; r.vel = 0; }
    return step;
}

// Moves the commanded position. If the joint cannot keep up, restart from where it really is
// (like the original), so the command never runs away from a blocked part.
void motionApply(const Tuned& t, const Motion& m, float step, float lag, float lagLimit, bool blocked, bool* isStuck, float* stuckPos) {
    Runtime& r = *t.rt;
    if (fabsf(lag) > lagLimit || blocked) {
        *stuckPos = *m.pos;
        *isStuck = true;
        *m.pos -= lag;
    } else {
        *isStuck = false;
    }
    float before = *m.pos;
    *m.pos += step;
    if (m.limited) {
        float c = clampf(*m.pos, m.lo, m.hi);
        // A part that starts outside of its limits is moved back at normal speed.
        if (c != *m.pos && (before < m.lo || before > m.hi)) c = clampf(c, before - fabsf(step), before + fabsf(step));
        if (c != *m.pos && !r.hasGoal) { r.vel = 0; if (t.get(MP_MODE) == MODE_TOGGLE) r.dir = 0; }
        *m.pos = c;
    }
}

// Parts touching something hard are reported by the component that plays the impact sounds.
bool contactBlocked(void* part) {
    void* c = fld<void*>(part, PART_CONTACT);
    return c && fld<void*>(c, 0x10 /* still exists */) && fld<float>(c, CONTACT_SEPARATION) < -0.15f;
}

typedef void (*InputFn)(void*, void*, void*, void*);
typedef void (*FixedFn)(void*, void*, void*);

InputFn o_ServoInput;
void h_ServoInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_SERVO, true);
    if (!t) return o_ServoInput(p, g, frame, mi);
    motionInput(p, t, servoMotion(p, t));
}

float (*servoAngle)(void*, void*);
void (*servoApply)(void*, void*);
FixedFn o_ServoFixed;
void h_ServoFixed(void* p, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_SERVO);
    if (!t) return o_ServoFixed(p, frame, mi);
    fld<float>(p, SV_DIR) = 0;
    o_ServoFixed(p, frame, mi);  // only checks for breakage while the direction is zero
    Motion m = servoMotion(p, t);
    float step = motionStep(t, m, getDeltaTime());
    fld<float>(p, SV_DIR) = step > 0 ? 1.f : step < 0 ? -1.f : 0.f;
    if (step == 0) { fld<bool>(p, SV_IS_STUCK) = false; return; }
    float lag = deltaAngle(servoAngle(p, nullptr), *m.pos, nullptr);
    float lagLimit = 0.1f * m.base * fmaxf(1.f, fmaxf(t.pct(MP_SPEED), t.pct(MP_RETURN_SPEED)));
    motionApply(t, m, step, lag, lagLimit, contactBlocked(p), &fld<bool>(p, SV_IS_STUCK), &fld<float>(p, SV_STUCK_POS));
    if (!m.limited)
        for (float turn = 360; fabsf(*m.pos) > 360;) {
            float d = *m.pos > 0 ? -turn : turn;
            *m.pos += d;
            t.rt->goal += d;
        }
    fld<float>(p, SV_CUR_SPRING) = fld<float>(p, SV_SPRING);
    fld<float>(p, SV_CUR_DAMPER) = fld<float>(p, SV_DAMPER);
    servoApply(p, nullptr);
}

InputFn o_PistonInput;
void h_PistonInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_PISTON, true);
    if (!t) return o_PistonInput(p, g, frame, mi);
    motionInput(p, t, pistonMotion(p, t));
}

float (*pistonDist)(void*, void*);
void (*pistonApply)(void*, void*);
void (*pistonModel)(void*, float, void*);
FixedFn o_PistonFixed;
void h_PistonFixed(void* p, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_PISTON);
    if (!t) return o_PistonFixed(p, frame, mi);
    Motion m = pistonMotion(p, t);
    float step = motionStep(t, m, getDeltaTime());
    fld<float>(p, PI_DIR) = 0;
    if (step == 0) return o_PistonFixed(p, frame, mi);
    float lag = *m.pos - pistonDist(p, nullptr);
    float lagLimit = 0.075f * fmaxf(1.f, fmaxf(t.pct(MP_SPEED), t.pct(MP_RETURN_SPEED)));
    motionApply(t, m, step, lag, lagLimit, contactBlocked(p), &fld<bool>(p, PI_IS_STUCK), &fld<float>(p, PI_STUCK_POS));
    fld<float>(p, PI_DIR) = step > 0 ? 1.f : -1.f;
    pistonApply(p, nullptr);
    pistonModel(p, *m.pos, nullptr);
}

// Joint stiffness is read from the part definition while the part is built.
typedef void* (*InitFn)(void*, void*, void*, void*, Vec3*, void*);
InitFn o_ServoInit, o_PistonInit;
void* h_ServoInit(void* so, void* frame, void* vehicle, void* node, Vec3* offset, void* mi) {
    float k = nodeIsTuned(node) ? nodeGet(node, KIND_SERVO, MP_FORCE) / 100.f : 1.f;
    FloatGuard a(so, SO_SERVO_SPRING, fld<float>(so, SO_SERVO_SPRING) * k), b(so, SO_SERVO_DAMPER, fld<float>(so, SO_SERVO_DAMPER) * k);
    return o_ServoInit(so, frame, vehicle, node, offset, mi);
}
void* h_PistonInit(void* so, void* frame, void* vehicle, void* node, Vec3* offset, void* mi) {
    float k = nodeIsTuned(node) ? nodeGet(node, KIND_PISTON, MP_FORCE) / 100.f : 1.f;
    FloatGuard a(so, SO_PISTON_SPRING, fld<float>(so, SO_PISTON_SPRING) * k), b(so, SO_PISTON_DAMPER, fld<float>(so, SO_PISTON_DAMPER) * k);
    return o_PistonInit(so, frame, vehicle, node, offset, mi);
}

// ---------------------------------------------------------------------------------------------
// Latching parts: original behaviour toggles, "hold" makes them follow the key.

void latchInput(void* p, void* g, void* frame, void* mi, InputFn orig, const Tuned& t, int holdId, int startId, int keyIndex, bool* state, bool* wasDown) {
    bool hold = t.get(holdId);
    if (t.fresh && !hold && t.get(startId)) *state = true;
    if (hold) {
        InputGuard guard(p);
        bool down = pressed(p, keyIndex);
        *wasDown = false;
        setKey(p, keyIndex, 0);
        orig(p, g, frame, mi);
        *state = down;
        return;
    }
    orig(p, g, frame, mi);
}

InputFn o_MagnetInput, o_GravityInput;
void h_MagnetInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_MAGNET, true);
    if (!t) return o_MagnetInput(p, g, frame, mi);
    latchInput(p, g, frame, mi, o_MagnetInput, t, TP_ACTIVATION, TP_START_ON, 0, &fld<bool>(p, MAGNET_ON), &fld<bool>(p, MAGNET_WAS));
}
void h_GravityInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_GRAVITY, true);
    if (!t) return o_GravityInput(p, g, frame, mi);
    latchInput(p, g, frame, mi, o_GravityInput, t, TP_ACTIVATION, TP_START_ON, 0, &fld<bool>(p, GRAVITY_ON), &fld<bool>(p, GRAVITY_WAS));
}

// Momentary parts: "toggle" keeps the key virtually pressed.
void holdableInput(void* p, void* g, void* frame, void* mi, InputFn orig) {
    Tuned t = tuned(p, KIND_HOLDABLE, true);
    if (!t || !t.get(HP_ACTIVATION)) return orig(p, g, frame, mi);
    if (t.fresh) t.rt->wasDown = pressed(p, 0);
    if (edge(t.rt->wasDown, pressed(p, 0))) t.rt->on = !t.rt->on;
    InputGuard guard(p);
    setKey(p, 0, t.rt->on ? 15 : 0);
    orig(p, g, frame, mi);
}
InputFn o_HornInput, o_LaserInput, o_DrillInput;
void h_HornInput(void* p, void* g, void* frame, void* mi) { holdableInput(p, g, frame, mi, o_HornInput); }
void h_LaserInput(void* p, void* g, void* frame, void* mi) { holdableInput(p, g, frame, mi, o_LaserInput); }

// ---------------------------------------------------------------------------------------------
// Rocket (shares its input function with the drill)

void h_DrillInput(void* p, void* g, void* frame, void* mi) {
    if (kindOfSO(fld<void*>(p, PART_SO)) != KIND_ROCKET) return holdableInput(p, g, frame, mi, o_DrillInput);
    Tuned t = tuned(p, KIND_ROCKET, true);
    if (!t) return o_DrillInput(p, g, frame, mi);
    Runtime& r = *t.rt;
    bool down = pressed(p, 0);
    if (t.fresh) r.wasDown = down;
    bool e = edge(r.wasDown, down);
    float want;
    if (t.get(RP_ACTIVATION)) {
        if (e) r.on = !r.on;
        want = r.on;
    } else {
        want = t.get(RP_ANALOG) ? analog(p, 0) : down ? 1.f : 0.f;
    }
    float ramp = t.get(RP_RAMP) / 10.f;
    r.level = ramp > 0 ? approach(r.level, want, getDeltaTime() / ramp) : want;
    float k = t.pct(RP_THRUST) * r.level;
    void* so = fld<void*>(p, PART_SO);
    fld<float>(p, ROCKET_THRUST) = fld<float>(so, SO_ROCKET_THRUST) * k;
    fld<float>(p, ROCKET_BURN) = fld<float>(so, SO_ROCKET_BURN) * k;
    InputGuard guard(p);
    setKey(p, 0, r.level > 0.01f ? 15 : 0);
    o_DrillInput(p, g, frame, mi);
}

InputFn o_RcsInput;
void h_RcsInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_RCS, true);
    o_RcsInput(p, g, frame, mi);
    if (!t) return;
    fld<float>(p, RCS_THRUST) = fld<float>(fld<void*>(p, PART_SO), SO_RCS_THRUST) * t.pct(CP_THRUST);
    fld<float>(p, RCS_PITCH) *= t.pct(CP_PITCH);
    fld<float>(p, RCS_ROLL) *= t.pct(CP_ROLL);
    fld<float>(p, RCS_YAW) *= t.pct(CP_YAW);
}

// ---------------------------------------------------------------------------------------------
// Dispenser and grappling hook

InputFn o_DispenserInput;
void h_DispenserInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_DISPENSER, true);
    if (!t) return o_DispenserInput(p, g, frame, mi);
    float& sinceLast = fld<float>(p, DISPENSER_TIME);
    Runtime& r = *t.rt;
    float dt = getDeltaTime();
    r.timer = t.fresh ? 100.f : r.timer + dt;
    if (!pressed(p, 0)) r.on = 0;
    bool ready = r.timer >= t.get(DP_INTERVAL) / 10.f && !(t.get(DP_SINGLE) && r.on);
    sinceLast = ready ? 1.f : -1.f;  // the original waits until this exceeds 0.2 s
    o_DispenserInput(p, g, frame, mi);
    if (ready && sinceLast < 0.5f) { r.timer = 0; r.on = 1; }
}

InputFn o_HookInput;
void h_HookInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_HOOK, true);
    int state = fld<int>(p, HOOK_STATE);
    float before = fld<float>(p, HOOK_DISTANCE);
    o_HookInput(p, g, frame, mi);
    float& dist = fld<float>(p, HOOK_DISTANCE);
    if (!t || state != 3 || fld<int>(p, HOOK_STATE) != 3 || dist == before) return;
    float delta = dist - before;
    if (fabsf(delta) > 5.01f * getDeltaTime()) return;
    dist = clampf(before + delta * t.pct(GP_WINCH_SPEED), fminf(before, 2.f), fmaxf(before, 200.f));
}

// ---------------------------------------------------------------------------------------------
// Logic parts: the original decides whether the output is active; the hooked QueueVirtualInput only
// records that decision, then the filtered signal is sent.

void (*o_QueueInput)(void*, uint64_t, void*);
bool g_capture = false, g_captured = false;
void h_QueueInput(void* p, uint64_t binding, void* mi) {
    if (g_capture) { g_captured = true; return; }
    o_QueueInput(p, binding, mi);
}

bool filterSignal(const Tuned& t, bool in, float dt) {
    Runtime& r = *t.rt;
    // Delays: r.phase is the delayed input, r.timer the time since the raw input differs from it.
    if (in != (bool)r.phase) {
        r.timer += dt;
        if (r.timer >= t.get(in ? LP_ON_DELAY : LP_OFF_DELAY) / 10.f) { r.phase = in; r.timer = 0; }
    } else {
        r.timer = 0;
    }
    bool sig = r.phase, rise = edge(r.wasDown2, sig);
    float len = t.get(LP_PULSE) / 10.f;
    switch (t.get(LP_OUTPUT)) {
        case OUT_TOGGLE:
            if (rise) r.out = !r.out;
            return r.out;
        case OUT_PULSE:
            r.level = rise ? len : r.level - dt;
            return r.level > 0;
        case OUT_BLINK:
            if (!sig) { r.level = 0; return false; }
            if (!rise) r.level += dt;
            return fmodf(r.level, 2 * len) < len;
        default:
            return sig;
    }
}

template <typename F> void logicInput(void* p, void* g, void* frame, void* mi, InputFn orig, PartKind kind, int outBinding, F&& prepare) {
    Tuned t = tuned(p, kind, true);
    if (!t) return orig(p, g, frame, mi);
    InputGuard guard(p);
    prepare(t);
    g_capture = true;
    g_captured = false;
    orig(p, g, frame, mi);
    g_capture = false;
    if (!filterSignal(t, g_captured, getDeltaTime())) return;
    void* bindings = fld<void*>(t.node, NODE_BINDINGS);
    if (outBinding < arrLen(bindings)) o_QueueInput(p, arrAt<uint64_t>(bindings, outBinding), nullptr);
}

InputFn o_RelayInput, o_AndInput, o_NotInput, o_SensorInput, o_SwitchInput;
void h_RelayInput(void* p, void* g, void* f, void* mi) { logicInput(p, g, f, mi, o_RelayInput, KIND_LOGIC, 1, [](Tuned&) {}); }
void h_AndInput(void* p, void* g, void* f, void* mi) { logicInput(p, g, f, mi, o_AndInput, KIND_LOGIC, 2, [](Tuned&) {}); }
void h_NotInput(void* p, void* g, void* f, void* mi) { logicInput(p, g, f, mi, o_NotInput, KIND_LOGIC, 1, [](Tuned&) {}); }
void h_SensorInput(void* p, void* g, void* f, void* mi) { logicInput(p, g, f, mi, o_SensorInput, KIND_LOGIC, 0, [](Tuned&) {}); }
void h_SwitchInput(void* p, void* g, void* f, void* mi) {
    logicInput(p, g, f, mi, o_SwitchInput, KIND_SWITCH, 1, [p](Tuned& t) {
        bool &was = fld<bool>(p, SWITCH_WAS), &on = fld<bool>(p, SWITCH_ON);
        if (t.get(LP_SWITCH_HOLD)) { on = pressed(p, 0); was = true; }   // "was pressed" blocks the original toggle
        else if (t.fresh && t.get(LP_SWITCH_START)) on = true;
    });
}

// ---------------------------------------------------------------------------------------------
// Wheels


Il2CppClass* g_confClass;
void* conf() { return *fld<void**>(g_confClass, 0xb8); }

float forwardSpeed(void* w) {
    const Vec3 &d = fld<Vec3>(w, WH_DIR), &v = fld<Vec3>(w, WH_VEL);
    return d.x * v.x + d.y * v.y + d.z * v.z;
}

InputFn o_WheelInput;
void h_WheelInput(void* p, void* g, void* frame, void* mi) {
    Tuned t = tuned(p, KIND_WHEEL, true);
    if (!t) return o_WheelInput(p, g, frame, mi);
    Runtime& r = *t.rt;
    InputGuard guard(p);
    int fwd = key(p, 0), rev = key(p, 1), left = key(p, 2), right = key(p, 3);
    if (t.get(WP_CRUISE)) {
        // Tap a direction to keep driving, tap the opposite one to stop.
        bool f = fwd > 7, b = rev > 7;
        if (t.fresh) { r.wasDown = f; r.wasDown2 = b; }
        bool fe = edge(r.wasDown, f), be = edge(r.wasDown2, b);
        if (fe) { r.dir = r.dir < 0 ? 0.f : 1.f; r.on = r.dir != 0; }
        if (be) { r.dir = r.dir > 0 ? 0.f : -1.f; r.on = r.dir != 0; }
        if (r.dir > 0) { fwd = 15; rev = 0; }
        if (r.dir < 0) { fwd = 0; rev = 15; }
    }
    if (t.get(WP_INVERT_DRIVE)) { int s = fwd; fwd = rev; rev = s; }
    if (t.get(WP_INVERT_STEER)) { int s = left; left = right; right = s; }
    setKey(p, 0, fwd); setKey(p, 1, rev); setKey(p, 2, left); setKey(p, 3, right);

    void *so = fld<void*>(p, WH_SO), *c = conf();
    float angle = t.pct(WP_STEER_ANGLE), rate = t.pct(WP_STEER_RATE) * fmaxf(angle, 0.1f);
    FloatGuard g0(so, SO_WHEEL_THROTTLE, fld<float>(so, SO_WHEEL_THROTTLE) * t.pct(WP_THROTTLE_RATE));
    FloatGuard g1(c, CONF_MIN_ANGLE, fld<float>(c, CONF_MIN_ANGLE) * angle), g2(c, CONF_MAX_ANGLE, fld<float>(c, CONF_MAX_ANGLE) * angle);
    FloatGuard g3(c, CONF_MIN_TURN_SPEED, fld<float>(c, CONF_MIN_TURN_SPEED) * rate), g4(c, CONF_MAX_TURN_SPEED, fld<float>(c, CONF_MAX_TURN_SPEED) * rate);
    if (fld<bool>(p, WH_IS_MAGNETIC))
        latchInput(p, g, frame, mi, o_WheelInput, t, WP_MAGNET_HOLD, WP_MAGNET_START, 4, &fld<bool>(p, WH_MAGNET_ON), &fld<bool>(p, WH_MAGNET_WAS));
    else
        o_WheelInput(p, g, frame, mi);
}

void (*o_WheelForces)(void*, void*, float, void*);
void h_WheelForces(void* p, void* frame, float dt, void* mi) {
    Tuned t = tuned(p, KIND_WHEEL);
    if (!t) return o_WheelForces(p, frame, dt, mi);
    void* so = fld<void*>(p, WH_SO);
    float v = forwardSpeed(p), throttle = fld<float>(p, WH_THROTTLE);
    float limit = t.get(WP_SPEED_LIMIT) / 3.6f, brake = t.pct(WP_BRAKE);
    if (limit > 0 && throttle * v > 0) throttle *= clampf((limit - fabsf(v)) / (0.1f * limit + 0.3f), 0, 1);
    if (brake > 0 && fabsf(throttle) < 0.01f && fabsf(v) > 0.05f) throttle = -clampf(v, -1, 1) * brake;
    float grip = t.pct(WP_GRIP);
    FloatGuard g0(p, WH_THROTTLE, throttle);
    FloatGuard g1(so, SO_WHEEL_MOTOR, fld<float>(so, SO_WHEEL_MOTOR) * t.pct(WP_FORCE));
    FloatGuard g2(so, SO_WHEEL_GRIP, fld<float>(so, SO_WHEEL_GRIP) * grip);
    FloatGuard g3(so, SO_WHEEL_MAGNET_GRIP, fld<float>(so, SO_WHEEL_MAGNET_GRIP) * grip);
    o_WheelForces(p, frame, dt, mi);
}

void (*o_WheelJoint)(void*, void*);
void h_WheelJoint(void* p, void* mi) {
    Tuned t = tuned(p, KIND_WHEEL);
    if (!t) return o_WheelJoint(p, mi);
    void* so = fld<void*>(p, WH_SO);
    FloatGuard a(so, SO_WHEEL_SPRING, fld<float>(so, SO_WHEEL_SPRING) * t.pct(WP_SPRING));
    FloatGuard b(so, SO_WHEEL_DAMPER, fld<float>(so, SO_WHEEL_DAMPER) * t.pct(WP_DAMPING));
    o_WheelJoint(p, mi);
}

// The original clamps the visible steering angle to 30 degrees.
float (*o_WheelAngle)(void*, void*);
float h_WheelAngle(void* p, void* mi) {
    float a = o_WheelAngle(p, mi), real = fld<float>(p, WH_TURN);
    if (fabsf(a) > 29.9f && fabsf(real) > 30.f && tuned(p, KIND_WHEEL)) return a > 0 ? fabsf(real) : -fabsf(real);
    return a;
}

}  // namespace

float deltaTime() { return getDeltaTime(); }

void installBehaviourHooks() {
    getDeltaTime = (decltype(getDeltaTime))il2cpp_resolve_icall("UnityEngine.Time::get_deltaTime()");
    if (!getDeltaTime) { LOG("missing Time.deltaTime"); g_missing++; }
    deltaAngle = (decltype(deltaAngle))methodPtr("UnityEngine", "Mathf", "DeltaAngle", 2);
    servoAngle = (decltype(servoAngle))methodPtr("", "ServoArticulation", "CalcAngle", 0);
    servoApply = (decltype(servoApply))methodPtr("", "ServoArticulation", "UpdateTargetAngle", 0);
    pistonDist = (decltype(pistonDist))methodPtr("", "PistonArticulation", "CalcCurrDist", 0);
    pistonApply = (decltype(pistonApply))methodPtr("", "PistonArticulation", "UpdateTargetZ", 0);
    pistonModel = (decltype(pistonModel))methodPtr("", "PistonArticulation", "UpdateResizableTransform", 1);
    g_confClass = findClass("", "Conf");

    struct { const char *cls, *name; int argc; void* hook; void** orig; } hooks[] = {
        {"ServoArticulation", "HandleInput", 2, (void*)h_ServoInput, (void**)&o_ServoInput},
        {"ServoArticulation", "FixedUpdate", 1, (void*)h_ServoFixed, (void**)&o_ServoFixed},
        {"ServoSO", "Init", 4, (void*)h_ServoInit, (void**)&o_ServoInit},
        {"PistonArticulation", "HandleInput", 2, (void*)h_PistonInput, (void**)&o_PistonInput},
        {"PistonArticulation", "FixedUpdate", 1, (void*)h_PistonFixed, (void**)&o_PistonFixed},
        {"PistonSO", "Init", 4, (void*)h_PistonInit, (void**)&o_PistonInit},
        {"ElectroMagnet", "HandleInput", 2, (void*)h_MagnetInput, (void**)&o_MagnetInput},
        {"GravitySuppressor", "HandleInput", 2, (void*)h_GravityInput, (void**)&o_GravityInput},
        {"Horn", "HandleInput", 2, (void*)h_HornInput, (void**)&o_HornInput},
        {"MiningLaser", "HandleInput", 2, (void*)h_LaserInput, (void**)&o_LaserInput},
        {"Drill", "HandleInput", 2, (void*)h_DrillInput, (void**)&o_DrillInput},
        {"RCS", "HandleInput", 2, (void*)h_RcsInput, (void**)&o_RcsInput},
        {"SphereDispenser", "HandleInput", 2, (void*)h_DispenserInput, (void**)&o_DispenserInput},
        {"GrapplingHook", "HandleInput", 2, (void*)h_HookInput, (void**)&o_HookInput},
        {"Part", "QueueVirtualInput", 1, (void*)h_QueueInput, (void**)&o_QueueInput},
        {"InputRelay", "HandleInput", 2, (void*)h_RelayInput, (void**)&o_RelayInput},
        {"AndGate", "HandleInput", 2, (void*)h_AndInput, (void**)&o_AndInput},
        {"NotGate", "HandleInput", 2, (void*)h_NotInput, (void**)&o_NotInput},
        {"Sensor", "HandleInput", 2, (void*)h_SensorInput, (void**)&o_SensorInput},
        {"SwitchPart", "HandleInput", 2, (void*)h_SwitchInput, (void**)&o_SwitchInput},
        {"WheelArticulation", "HandleInput", 2, (void*)h_WheelInput, (void**)&o_WheelInput},
        {"WheelArticulation", "UpdateForces", 2, (void*)h_WheelForces, (void**)&o_WheelForces},
        {"WheelArticulation", "CreateJoint", 0, (void*)h_WheelJoint, (void**)&o_WheelJoint},
        {"WheelArticulation", "CalcTurnAngle", 0, (void*)h_WheelAngle, (void**)&o_WheelAngle},
    };
    for (auto& h : hooks)
        if (!installHook(methodPtr("", h.cls, h.name, h.argc), h.hook, h.orig)) { LOG("cannot hook %s.%s", h.cls, h.name); g_missing++; }
    if (methodPtr("", "Rocket", "HandleInput", 2) != methodPtr("", "Drill", "HandleInput", 2) || !g_confClass) {
        LOG("rocket input or configuration not where expected");
        g_missing++;
    }
}
