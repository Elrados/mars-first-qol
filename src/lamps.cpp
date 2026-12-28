// Lamps: draws the light of the three new lamp parts.
//
// The game paints its picture in a post process that ignores Unity lights. A lamp therefore draws
// nested light volumes on the layer that is rendered after that step. Each volume brightens the
// surfaces inside it a little, which adds up to a soft falloff. Every volume needs two draws:
// one marks the surfaces inside (stencil, counted behind the surface, so the camera may be inside
// the volume), one brightens the marked pixels and clears the mark.
#include "lamps.h"
#include "newparts.h"
#include "unity.h"

namespace {

using namespace unity;

const float kPi = 3.14159265f;

// --- the three lamps ------------------------------------------------------------------------------

struct LampDef {
    Vec2 lens, spread;      // half size of the lens, widening per unit of distance (tan of the half angle)
    float lensZ;            // front of the lens, relative to the pivot
    float corner;           // shape of the lens: 2 = ellipse, higher = rectangle
    float range, power;
};

const LampDef kLamps[kLampCount] = {
    {{0.25f, 0.25f}, {0.40f, 0.40f}, -0.34f, 2, 30, 1.10f},   // small headlight
    {{0.50f, 0.50f}, {0.32f, 0.32f}, -0.57f, 2, 72, 1.00f},   // large headlight
    {{0.88f, 0.40f}, {1.25f, 0.80f}, -0.28f, 8, 28, 1.60f},   // floodlight
};

// How much a lamp brightens each colour channel. The night picture is mostly violet, so these values
// lean towards green to look neutral there. The lens is drawn in the colour the lamp should appear to have.
struct LightColor { Vec3 light, lens; };
const LightColor kColors[] = {
    {{0.40f, 0.42f, 0.12f}, {1.00f, 0.90f, 0.62f}},  // warm
    {{0.38f, 0.44f, 0.26f}, {0.97f, 0.98f, 1.00f}},  // white
    {{0.05f, 0.36f, 0.46f}, {0.55f, 0.80f, 1.00f}},  // blue
    {{0.05f, 0.50f, 0.02f}, {0.60f, 1.00f, 0.62f}},  // green
    {{0.48f, 0.08f, 0.00f}, {1.00f, 0.45f, 0.38f}},  // red
};

const int kMaxSteps = 32, kMinSteps = 6, kStepBudget = 128;
const int kFirstQueue = 3000;

void *g_additive, *g_dodge;          // shaders
int g_ztest, g_stId, g_stComp, g_stPass, g_stRead, g_stWrite;

// --- light volumes --------------------------------------------------------------------------------------------

struct Rig {
    void* part;                 // owner, null = free
    uint32_t keep;              // handle of an array: root, glow mesh and material, then mesh and two materials per volume
    void* drawn;                // see followDrawn
    int steps, queue;
    uint32_t shape, color;      // settings the volumes were built for
    bool shown, seen;
};
const int kMaxRigs = 48;
Rig g_rigs[kMaxRigs];


void freeRig(Rig& r) {
    void* arr = handleTarget(r.keep);
    for (int i = 0; i < arrLen(arr); i++) if (alive(arrAt<void*>(arr, i))) obj_destroy(arrAt<void*>(arr, i), 0);
    if (r.keep) il2cpp_gchandle_free(r.keep);
    r = {};
}

// A tube from the lens to the given distance with a rounded end.
void* volumeMesh(const LampDef& d, float lensScale, Vec2 spread, float length, float k) {
    const int seg = 48, rings = 6;
    static Vertex v[seg * rings + 2];
    static int idx[seg * rings * 6];
    Vec2 end = {(d.lens.x + spread.x * length) * k, (d.lens.y + spread.y * length) * k};
    float cap = 0.3f * (end.x < end.y ? end.x : end.y);
    int n = 0, m = 0;
    for (int r = 0; r < rings; r++) {
        float a = r < 2 ? 0 : (r - 1) * kPi / 2 / (rings - 1);
        Vec2 size = r ? Vec2{end.x * cosf(a), end.y * cosf(a)} : Vec2{d.lens.x * lensScale, d.lens.y * lensScale};
        float z = d.lensZ - (r ? length + cap * sinf(a) : 0);
        float e = 2 / (r ? fminf(d.corner, 3.f) : d.corner);
        for (int s = 0; s < seg; s++) {
            float w = s * 2 * kPi / seg, cs = cosf(w), sn = sinf(w);
            v[n++] = {{size.x * copysignf(powf(fabsf(cs), e), cs), size.y * copysignf(powf(fabsf(sn), e), sn), z}, {0, 0, 1}, {0, 0}};
        }
    }
    int first = n, last = n + 1;
    v[n++] = {{0, 0, d.lensZ}, {0, 0, 1}, {0, 0}};
    v[n++] = {{0, 0, d.lensZ - length - cap}, {0, 0, 1}, {0, 0}};
    auto tri = [&](int a, int b, int e) { idx[m++] = a; idx[m++] = b; idx[m++] = e; };
    for (int s = 0; s < seg; s++) {
        int q = (s + 1) % seg;
        tri(first, q, s);
        for (int r = 0; r + 1 < rings; r++) {
            int a = r * seg + s, b = r * seg + q;
            tri(a, b, a + seg);
            tri(b, b + seg, a + seg);
        }
        tri(last, (rings - 1) * seg + s, (rings - 1) * seg + q);
    }
    return newMesh(v, n, idx, m);
}

void* volumeMaterial(bool mark) {
    void* m = newMaterial(mark ? g_additive : g_dodge);
    auto set = [&](int id, float x) { mat_setFloat(m, id, x); };
    set(g_stRead, 255); set(g_stWrite, 255);
    set(g_ztest, mark ? 7 : 8);                  // behind the surface | always
    set(g_stId, mark ? 64 : 255);
    set(g_stComp, mark ? 8 : 3);                 // always | equal
    set(g_stPass, mark ? 5 : 1);                 // invert | clear
    const Color black = {0, 0, 0, 1};
    if (mark) setColor(m, black);
    return m;
}

void buildRig(Rig& r, void* part, void* head, const LampDef& d, int steps, float range, float width) {
    freeRig(r);
    void* root = newChild("-QoL Light", head, nullptr, nullptr, kGlowLayer);
    void* arr = newKeepArray(3 + 3 * steps);
    r.keep = il2cpp_gchandle_new(arr, false);
    r.part = part;
    r.drawn = drawnPose(head);
    r.steps = steps;
    r.queue = -1;
    r.color = 0;
    r.shown = true;
    setItem(arr, 0, root);
    void *glow = glowMesh((int)(&d - kLamps), PIECE_HEAD, PALETTE_LENS), *glowMat = newUnlit();
    setItem(arr, 1, glow);
    setItem(arr, 2, glowMat);
    mat_setQueue(glowMat, kFirstQueue - 1);
    rend_setShadows(rendererOf(newChild("-Glow", root, glow, glowMat, kGlowLayer)), 0);
    // Widen by angle, not by tangent, so that large values stay below 180 degrees.
    auto widen = [&](float x) { return tanf(fminf(atanf(x) * width, 1.3f)); };
    Vec2 spread = {widen(d.spread.x), widen(d.spread.y)};
    for (int i = 0; i < steps; i++) {
        float k = (i + 1.f) / steps;
        void* mesh = volumeMesh(d, 0.3f + 0.7f * k, spread, d.range * range * (0.3f + 0.7f * k), k);
        setItem(arr, 3 + 3 * i, mesh);
        for (int pass = 0; pass < 2; pass++) {
            void* mat = volumeMaterial(pass == 0);
            setItem(arr, 4 + 3 * i + pass, mat);
            void* rend = rendererOf(newChild("-Volume", root, mesh, mat, kGlowLayer));
            rend_setShadows(rend, 0);
            rend_setReceive(rend, false);
        }
    }
}

void colorRig(Rig& r, const LightColor& c, float power) {
    void* arr = handleTarget(r.keep);
    auto part = [&](float x) { return 1 - powf(1 - x, power / r.steps); };  // same brightness in the middle for any step count
    const Color s = {part(c.light.x), part(c.light.y), part(c.light.z), 1};
    const Color glow = {c.lens.x, c.lens.y, c.lens.z, 1};
    setColor(arrAt<void*>(arr, 2), glow);
    for (int i = 0; i < r.steps; i++) setColor(arrAt<void*>(arr, 5 + 3 * i), s);
}

void queueRig(Rig& r, int first) {
    void* arr = handleTarget(r.keep);
    for (int i = 0; i < r.steps; i++)
        for (int pass = 0; pass < 2; pass++) mat_setQueue(arrAt<void*>(arr, 4 + 3 * i + pass), kFirstQueue + 2 * (first + i) + pass);
}

// 0 at day, 1 at night, with a short dusk and dawn.
float darkness(void* game) {
    void* time = fld<void*>(game, GAME_TIME);
    float d = time ? (float)fld<double>(time, TIME_OF_DAY) : 0;
    d -= floorf(d);
    float up = clampf((0.07f - d) / 0.04f, 0, 1), down = clampf((d - 0.60f) / 0.04f, 0, 1);
    return up > down ? up : down;
}

// Key handling; returns whether the lamp is on.
bool lampState(void* node, void* part, bool dark) {
    auto get = [&](int id) { return nodeGet(node, KIND_LIGHT, id); };
    int mode = get(LT_ACTIVATION);
    bool pressed;
    Runtime& r = readKey(node, part, mode == LIGHT_TOGGLE && get(LT_START_ON), &pressed);
    if (mode == LIGHT_HOLD) { r.on = r.wasDown; return r.on; }
    if (mode == LIGHT_AUTO && r.phase != dark + 1) { r.phase = dark + 1; r.on = dark; }
    if (pressed) r.on = !r.on;
    return r.on;
}

}  // namespace

void lampsUpdate(void* game) {
    static bool searched = false;
    if (!searched) {
        searched = true;
        g_additive = findShader("Shapes/Cone Additive");
        g_dodge = findShader("Shapes/Cone ColorDodge");
        auto id = [](const char* name) { return shader_id(il2cpp_string_new(name)); };
        g_ztest = id("_ZTest"); g_stId = id("_StencilID"); g_stComp = id("_StencilComp"); g_stPass = id("_StencilOpPass");
        g_stRead = id("_StencilReadMask"); g_stWrite = id("_StencilWriteMask");
    }

    // Which lamps are on?
    struct Active { void *node, *part, *head; Rig* rig; } on[kMaxRigs];
    int count = 0;
    float dark = darkness(game);
    eachDrivenPart(game, 0, kLampCount, [&](void* node, void* part, void* head) {
        bool lit = lampState(node, part, dark > 0.5f);
        if (lit && count < kMaxRigs) on[count++] = {node, part, head, nullptr};
    });

    for (Rig& r : g_rigs) r.seen = false;
    for (int i = 0; i < count; i++)
        for (Rig& r : g_rigs) if (r.part == on[i].part) { r.seen = true; on[i].rig = &r; break; }
    for (Rig& r : g_rigs) {
        if (!r.part || r.seen) continue;
        void* root = arrAt<void*>(handleTarget(r.keep), 0);
        if (!alive(root)) freeRig(r);  // the vehicle is gone
        else if (r.shown) { go_setActive(root, false); r.shown = false; }
    }

    if (!g_additive || !g_dodge) return;
    float crowd = 1 / (1 + 0.18f * (count - 1));  // overlapping lamps would burn out to plain white
    int steps = count ? clampi(kStepBudget / count, kMinSteps, kMaxSteps) : 0, slot = 0;
    for (int i = 0; i < count; i++) {
        Active& a = on[i];
        if (!a.rig) for (Rig& r : g_rigs) if (!r.part) { a.rig = &r; break; }
        if (!a.rig) for (Rig& r : g_rigs) if (!r.seen) { a.rig = &r; break; }
        if (!a.rig) break;
        Rig& r = *a.rig;
        r.seen = true;
        const LampDef& d = kLamps[fld<int>(a.node, NODE_PART_ID) - kFirstNewId];
        auto get = [&](int id) { return nodeGet(a.node, KIND_LIGHT, id); };
        uint32_t shape = 1u + get(LT_RANGE) * 1000u + get(LT_WIDTH);
        if (r.part != a.part || r.steps != steps || r.shape != shape || !alive(arrAt<void*>(handleTarget(r.keep), 0))) {
            buildRig(r, a.part, a.head, d, steps, get(LT_RANGE) / 100.f, get(LT_WIDTH) / 100.f);
            r.shape = shape;
        }
        if (!r.shown) { go_setActive(arrAt<void*>(handleTarget(r.keep), 0), true); r.shown = true; }
        followDrawn(arrAt<void*>(handleTarget(r.keep), 0), r.drawn);
        int shade = (int)lroundf(dark * 32);  // lamps look weaker in sunlight
        uint32_t color = 1u + shade + 40u * (get(LT_COLOR) + 8u * (get(LT_BRIGHTNESS) + 256u * count));
        if (r.color != color) {
            colorRig(r, kColors[get(LT_COLOR)], d.power * get(LT_BRIGHTNESS) / 100.f * (0.45f + 0.55f * shade / 32.f) * crowd);
            r.color = color;
        }
        if (r.queue != slot) { queueRig(r, slot); r.queue = slot; }
        slot += steps;
    }
}
