// Speedometer: turns the needle and shows the speed in digits.
//
// The dial itself is part of the model. While the speedometer is on, a dark disc, glowing copies of
// the scale and of the needle and three digits are drawn on top, so it can be read from a distance.
#include "speedometer.h"
#include <initializer_list>
#include "newparts.h"
#include "speedhud.h"
#include "uikit.h"

using namespace unity;

namespace {

const float kPi = 3.14159265f;
const float kSweep = 120;               // the needle moves from -120 to +120 degrees, see models/parts.mjs
const float kRedZone = 0.75f;           // this part of the scale is red
const float kFace = -0.124f;            // z of the dark disc, just in front of the dial (relative to the pivot)
const float kDigitHeight = 0.38f, kDigitWidth = 0.20f, kDigitStep = 0.275f, kDigitY = -0.48f, kStroke = 0.056f;
const float kDialRadius = 0.822f;
const int kMinus = 10, kBlank = -1;

const float kPerMetre[] = {3.6f, 2.236936f, 1};
const char* const kUnits[] = {"km/h", "mph", "m/s"};

const Color kColors[] = {
    {1.00f, 0.90f, 0.62f, 1}, {0.97f, 0.98f, 1.00f, 1}, {0.55f, 0.80f, 1.00f, 1}, {0.60f, 1.00f, 0.62f, 1}, {1.00f, 0.45f, 0.38f, 1},
};
const Color kDark = {0.085f, 0.075f, 0.125f, 1}, kRed = {1.00f, 0.30f, 0.24f, 1}, kNeedle = {1.00f, 0.66f, 0.22f, 1};

Il2CppClass* g_filter;
void (*vehicleVelocity)(Vec3* out, void* vehicle, void*);   // of the smoothed movement on the screen, in metres per second

// --- digits ------------------------------------------------------------------------------------------

// Seven segment digits, seen from the front (-Z) with x to the right.
void* digitMesh(int digit) {
    static const uint8_t segments[11] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x40};
    Vertex v[7 * 6];
    int idx[7 * 12], n = 0, m = 0;
    const float w = kDigitWidth / 2, h = kDigitHeight / 2, t = kStroke / 2, gap = 0.006f;
    auto segment = [&](Vec2 a, Vec2 b) {    // a pointed bar from a to b
        Vec2 d = {b.x - a.x, b.y - a.y};
        float l = sqrtf(d.x * d.x + d.y * d.y);
        d = {d.x / l, d.y / l};
        const Vec2 side = {-d.y * t, d.x * t};
        auto at = [&](float along, float s) { return Vec3{a.x + d.x * along + side.x * s, a.y + d.y * along + side.y * s, 0}; };
        const Vec3 p[6] = {at(gap, 0), at(gap + t, 1), at(l - gap - t, 1), at(l - gap, 0), at(l - gap - t, -1), at(gap + t, -1)};
        for (int i = 1; i < 5; i++) { idx[m++] = n; idx[m++] = n + i; idx[m++] = n + i + 1; }
        for (Vec3 q : p) v[n++] = {q, {0, 0, -1}, {0, 0}};
    };
    const Vec2 corner[6] = {{-w, h}, {w, h}, {w, 0}, {w, -h}, {-w, -h}, {-w, 0}};
    const int8_t ends[7][2] = {{0, 1}, {1, 2}, {2, 3}, {4, 3}, {5, 4}, {0, 5}, {5, 2}};
    for (int s = 0; s < 7; s++) if (segments[digit] >> s & 1) segment(corner[ends[s][0]], corner[ends[s][1]]);
    return newMesh(v, n, idx, m);
}

void* digitMeshOf(int digit) {
    static void* meshes = nullptr;
    if (!meshes) {
        meshes = newKeepArray(11);
        keepForever(meshes);
        for (int i = 0; i <= kMinus; i++) {
            void* mesh = digitMesh(i);
            obj_setHideFlags(mesh, 32 /* DontUnloadUnusedAsset */);
            setItem(meshes, i, mesh);
        }
    }
    return arrAt<void*>(meshes, digit);
}

void* discMesh() {
    const int n = 48;
    Vertex v[n + 1];
    int idx[n * 3];
    v[n] = {{0, 0, kFace}, {0, 0, -1}, {0, 0}};
    for (int i = 0; i < n; i++) {
        const float a = i * 2 * kPi / n;
        v[i] = {{sinf(a) * kDialRadius, cosf(a) * kDialRadius, kFace}, {0, 0, -1}, {0, 0}};
        idx[3 * i] = n, idx[3 * i + 1] = i, idx[3 * i + 2] = (i + 1) % n;
    }
    return newMesh(v, n + 1, idx, n * 3);
}

// --- glowing pieces ----------------------------------------------------------------------------------

enum { K_ROOT, K_NEEDLE, K_MAT, K_RED, K_NEEDLE_MAT, K_DARK, K_DISC_MESH, K_SCALE_MESH, K_RED_MESH, K_NEEDLE_MESH, K_DIGIT, K_COUNT = K_DIGIT + 3 };

struct Rig {
    void* part;             // owner, null = free
    uint32_t keep;          // handle of an array with the objects above
    int color;
    int digits[3];
    bool shown, seen;
    int number;
    float refresh;          // time until the digits change again
    void *drawnHead, *drawnNeedle;  // see followDrawn
};
const int kMaxRigs = 16;
Rig g_rigs[kMaxRigs];

void freeRig(Rig& r) {
    void* arr = handleTarget(r.keep);
    for (int i = 0; i < arrLen(arr); i++) if (alive(arrAt<void*>(arr, i))) obj_destroy(arrAt<void*>(arr, i), 0);
    if (r.keep) il2cpp_gchandle_free(r.keep);
    r = {};
}

bool inRedZone(Vec3 p) { return atan2f(p.x, p.y) * 180 / kPi > -kSweep + 2 * kSweep * kRedZone; }

void buildRig(Rig& r, void* part, void* head, void* needle) {
    freeRig(r);
    void* arr = newKeepArray(K_COUNT);
    r.keep = il2cpp_gchandle_new(arr, false);
    r.part = part;
    r.drawnHead = drawnPose(head);
    r.drawnNeedle = drawnPose(needle);
    r.color = -1;
    r.shown = true;
    auto put = [&](int i, void* o) { setItem(arr, i, o); return o; };
    auto child = [&](const char* name, void* parent, void* mesh, void* material) {
        void* go = newChild(name, parent, mesh, material, kGlowLayer);
        rend_setShadows(rendererOf(go), 0);
        return go;
    };
    void* root = put(K_ROOT, newChild("-QoL Dial", head, nullptr, nullptr, kGlowLayer));
    void *mat = put(K_MAT, newUnlit()), *red = put(K_RED, newUnlit()), *needleMat = put(K_NEEDLE_MAT, newUnlit()), *dark = put(K_DARK, newUnlit());
    setColor(dark, kDark);
    setColor(red, kRed);
    setColor(needleMat, kNeedle);
    child("-Disc", root, put(K_DISC_MESH, discMesh()), dark);
    child("-Scale", root, put(K_SCALE_MESH, glowMesh(kSpeedometer, PIECE_HEAD, PALETTE_LENS, [](Vec3 p) { return !inRedZone(p); })), mat);
    child("-Red", root, put(K_RED_MESH, glowMesh(kSpeedometer, PIECE_HEAD, PALETTE_LENS, inRedZone)), red);
    put(K_NEEDLE, child("-Glow", needle, put(K_NEEDLE_MESH, glowMesh(kSpeedometer, PIECE_NEEDLE, PALETTE_ACCENT)), needleMat));
    for (int i = 0; i < 3; i++) {
        void* go = put(K_DIGIT + i, child("-Digit", root, digitMeshOf(0), mat));
        const Vec3 at = {(i - 1) * kDigitStep, kDigitY, kFace - 0.01f};
        tr_setPos(go_transform(go), &at);
        go_setActive(go, false);
        r.digits[i] = kBlank;
    }
}

void showRig(Rig& r, bool on) {
    if (r.shown == on) return;
    void* arr = handleTarget(r.keep);
    for (int i : {K_ROOT, K_NEEDLE}) if (alive(arrAt<void*>(arr, i))) go_setActive(arrAt<void*>(arr, i), on);
    r.shown = on;
}

void showNumber(Rig& r, int value) {
    void* arr = handleTarget(r.keep);
    const bool minus = value < 0;
    value = clampi(abs(value), 0, minus ? 99 : 999);
    int digits[3] = {value >= 100 ? value / 100 : kBlank, value >= 10 ? value / 10 % 10 : kBlank, value % 10};
    if (minus) digits[value >= 10 ? 0 : 1] = kMinus;
    for (int i = 0; i < 3; i++) {
        if (digits[i] == r.digits[i]) continue;
        void* go = arrAt<void*>(arr, K_DIGIT + i);
        if (digits[i] != kBlank) mf_setMesh(componentOf(go, g_filter), digitMeshOf(digits[i]));
        go_setActive(go, digits[i] != kBlank);
        r.digits[i] = digits[i];
    }
}

void turnNeedle(void* needle, float share) {
    float a = -(-kSweep + 2 * kSweep * share) * kPi / 360;  // clockwise from the front
    const Quat q = {0, 0, sinf(a), cosf(a)};
    tr_setRot(go_transform(needle), &q);
}

// --- speed -------------------------------------------------------------------------------------------

float measure(Vec3 v, int what) {
    if (what == MEASURE_CLIMB) return v.y;
    if (what == MEASURE_GROUND) v.y = 0;
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

}  // namespace

void restNeedle(void* needle) { turnNeedle(needle, 0); }

void speedometersUpdate(void* game) {
    const float dt = clampf(unscaledDeltaTime(), 0, 0.1f);
    void* vehicle = drivenVehicle(game);
    for (Rig& r : g_rigs) r.seen = false;
    SpeedReading onScreen = {};         // of the first one that is on
    eachDrivenPart(game, kSpeedometer, 1, [&](void* node, void* part, void* head) {
        void* needle = childNamed(head, "Needle");
        if (!needle) return;
        auto get = [&](int id) { return nodeGet(node, KIND_GAUGE, id); };
        bool pressed;
        Runtime& state = readKey(node, part, get(SM_START_ON), &pressed);
        if (pressed) state.on = !state.on;

        Rig* r = nullptr;
        for (Rig& x : g_rigs) if (x.part == part && alive(arrAt<void*>(handleTarget(x.keep), K_ROOT))) r = &x;
        float value = 0;
        if (state.on) {
            const bool fresh = !r || !r->shown;
            if (!r) for (Rig& x : g_rigs) if (!x.part || x.part == part) { r = &x; buildRig(*r, part, head, needle); break; }
            if (!r) return;
            r->seen = true;
            showRig(*r, true);
            Vec3 velocity = {};
            vehicleVelocity(&velocity, vehicle, nullptr);
            value = measure(velocity, get(SM_MEASURE)) * kPerMetre[get(SM_UNIT)];
            if (r->color != get(SM_COLOR)) {
                r->color = get(SM_COLOR);
                setColor(arrAt<void*>(handleTarget(r->keep), K_MAT), kColors[r->color]);
            }
            if (fresh) state.vel = value, r->refresh = 0;
        }
        state.vel += (value - state.vel) * (1 - expf(-dt * 12));    // hides the jitter of the physics
        const float goal = clampf(fabsf(state.vel) / get(SM_SCALE), 0, 1);
        state.level += (goal - state.level) * (1 - expf(-dt * 10));
        turnNeedle(needle, state.level);
        if (state.on) {
            void* arr = handleTarget(r->keep);
            followDrawn(arrAt<void*>(arr, K_ROOT), r->drawnHead);
            followDrawn(arrAt<void*>(arr, K_NEEDLE), r->drawnNeedle);
        }
        if (state.on && (r->refresh -= dt) <= 0) {
            r->refresh = 0.12f;
            showNumber(*r, r->number = (int)lroundf(state.vel));
        }
        if (state.on && !onScreen.unit && get(SM_ON_SCREEN)) onScreen = {r->number, state.level, get(SM_SCALE), kUnits[get(SM_UNIT)]};
    });
    speedHudUpdate(game, onScreen.unit ? &onScreen : nullptr);
    for (Rig& r : g_rigs) {
        if (!r.part || r.seen) continue;
        if (!alive(arrAt<void*>(handleTarget(r.keep), K_ROOT))) freeRig(r);   // the vehicle is gone
        else showRig(r, false);
    }
}

bool installSpeedometer() {
    g_filter = findClass("UnityEngine", "MeshFilter");
    return g_filter && bindMethod(vehicleVelocity, "", "Vehicle", "GetInterpolateVelocity", 0);
}
