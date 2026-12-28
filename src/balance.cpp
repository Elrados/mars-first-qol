// Balance overlay: shows the centre of mass and the thrust of the vehicle, both while driving and
// in the vehicle editor.
//
// All positions are kept in the space of the root part. The markers are flat shapes that are
// projected onto the UI layer, so they stay readable at any distance and in front of the vehicle.
#include "balance.h"
#include "canvas.h"
#include "node.h"
#include <initializer_list>
#include <stdarg.h>
#include "unity.h"

namespace {

using namespace unity;

const int kKey = 65;                    // F2
const float kFuelWeight = 1.25f;        // Vehicle.fuelWeight
const float kGoodOffset = 0.03f, kFairOffset = 0.1f;  // distance between centre of mass and thrust axis

enum { STATE_DRIVING = 1, STATE_EDITOR = 2 };
enum { ARRAY_DATA = 0x20 };
enum { LAYER_DEFAULT = 0, LAYER_UI = 5, LAYER_VEHICLE = 8, LAYER_PARCEL = 9, LAYER_TERRAIN = 11 };

struct { Il2CppClass *collider, *box, *sphere, *capsule; } c;
void (*interpolate)(void* behaviour, void*);
bool (*getKeyDown)(int key, bool evenIfFrozen, void*);

bool g_on = false;

// --- measuring ----------------------------------------------------------------------------------------

struct Mass {
    float m = 0;
    Vec3 sum = {0, 0, 0};
    void add(float mass, Vec3 at) { m += mass; sum = sum + at * mass; }
    Vec3 centre() const { return m > 0 ? sum * (1 / m) : sum; }
};

#ifdef DEBUG_SERVER
int g_logMass = 0;
#define DEBUG_MASS(id, m, at) do { if (g_logMass) LOG("mass %d %.3f at %.3f %.3f %.3f", id, m, (at).x, (at).y, (at).z); } while (0)
#else
#define DEBUG_MASS(id, m, at) do {} while (0)
#endif

struct Thruster { Vec3 at, dir; float force; bool firing, steering; };  // steering: RCS, not part of the total

const int kMaxThrusters = 128;
struct Balance {
    Mass vehicle, cargo;
    Thruster thrusters[kMaxThrusters];
    int count;
    bool active;            // only the firing thrusters are added up
    float force;            // of all counted thrusters together
    Vec3 dir, at;           // thrust axis: direction and the centre of the thrusters, moved onto the axis
    Vec3 nearest;           // point of the axis that is closest to the centre of mass
    bool hasAxis;
    Vec3 total() const { Mass t = vehicle; t.m += cargo.m; t.sum = t.sum + cargo.sum; return t.centre(); }
};

void* listItem(void* list, int i) { return arrAt<void*>(fld<void*>(list, LIST_ITEMS), i); }
int listSize(void* list) { return list ? fld<int>(list, LIST_SIZE) : 0; }

Vec3 toLocal(void* root, Vec3 world) { Vec3 r; tr_toLocal(root, &world, &r); return r; }

Vec3 thrustDirection(void* so, void* thruster, void* root) {
    // Forward, turned by the Euler angles of the part (the roll does not change it).
    Vec3 e = fld<Vec3>(so, SO_ROCKET_ROTATION) * (kPi / 180), world, r;
    Vec3 d = {cosf(e.x) * sinf(e.y), -sinf(e.x), cosf(e.x) * cosf(e.y)};
    tr_dirToWorld(thruster, &d, &world);
    tr_dirToLocal(root, &world, &r);
    return r;
}

float configuredThrust(void* node, void* so) {
    return fld<float>(so, SO_ROCKET_THRUST) * nodeGet(node, KIND_ROCKET, RP_THRUST) / 100.f;
}

void addThruster(Balance& b, const Thruster& t) { if (b.count < kMaxThrusters) b.thrusters[b.count++] = t; }

// Centre and mass of a moving part, including everything that is fixed to it.
void movableMass(void* part, Vec3* localCentre, float* mass) {
    static struct { Il2CppClass* k; MethodInfo* m; } cache[8];
    Il2CppClass* k = il2cpp_object_get_class(part);
    MethodInfo* m = nullptr;
    for (auto& e : cache) {
        if (!e.k) e = {k, findMethod(k, "GetCenterOfMassLocalAndMass", 2)};
        if (e.k == k) { m = e.m; break; }
    }
    if (!m) m = findMethod(k, "GetCenterOfMassLocalAndMass", 2);
    ((void (*)(void*, Vec3*, float*, void*))m->ptr)(part, localCentre, mass, m);
}

void measureDriving(Balance& b, void* vehicle, void* root) {
    void* movables = fld<void*>(vehicle, VEH_MOVABLES);
    for (int i = 0; i < listSize(movables); i++) {
        void *part = listItem(movables, i), *go = part ? fld<void*>(part, PART_GO) : nullptr;
        if (!alive(go)) continue;
        Vec3 local, world;
        float mass = 0;
        movableMass(part, &local, &mass);
        tr_toWorld(go_transform(go), &local, &world);
        b.vehicle.add(mass, toLocal(root, world));
        DEBUG_MASS(fld<int>(fld<void*>(part, PART_NODE), NODE_PART_ID), mass, local);
    }
    void* rockets = fld<void*>(vehicle, VEH_ROCKETS);
    for (int i = 0; i < listSize(rockets); i++) {
        void *part = listItem(rockets, i), *go = fld<void*>(part, PART_GO);
        if (!alive(go)) continue;
        void *so = fld<void*>(part, PART_SO), *t = go_transform(go);
        bool firing = fld<bool>(part, ROCKET_FIRING);
        Vec3 world;
        tr_worldPos(t, &world);
        addThruster(b, {toLocal(root, world), thrustDirection(so, t, root), firing ? fld<float>(part, ROCKET_THRUST) : configuredThrust(fld<void*>(part, PART_NODE), so), firing, false});
        b.active |= firing;
    }
    void* rcs = fld<void*>(vehicle, VEH_RCS);
    for (int i = 0; i < listSize(rcs); i++) {
        void *part = listItem(rcs, i), *go = fld<void*>(part, PART_GO);
        if (!alive(go) || !fld<bool>(part, RCS_FIRING)) continue;
        Vec3 force = fld<Vec3>(part, RCS_VECTOR), world, dir;
        float n = len(force);
        if (n < 1e-4f) continue;
        force = force * (1 / n);
        tr_dirToLocal(root, &force, &dir);
        tr_worldPos(go_transform(go), &world);
        addThruster(b, {toLocal(root, world), dir, n * fld<float>(part, RCS_THRUST), true, true});
    }
}

// Volume and centre of the colliders of a part, in its own space. The physics engine puts the centre
// of mass of a body into the middle of its colliders, no matter how heavy the parts are.
Mass measureVolume(void* root, void* go) {
    Mass r;
    void* found = go_components(go, il2cpp_type_get_object(il2cpp_class_get_type(c.collider)), true, true, false, false, nullptr);
    for (int i = 0; i < arrLen(found); i++) {
        void* a = arrAt<void*>(found, i);
        if (!alive(a) || !col_enabled(a) || col_trigger(a)) continue;
        void* t = go_transform(comp_go(a));
        const Vec3 corners[] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        Vec3 w[4], centre = {0, 0, 0};
        for (int k = 0; k < 4; k++) tr_toWorld(t, &corners[k], &w[k]);
        const float scale[3] = {len(w[1] - w[0]), len(w[2] - w[0]), len(w[3] - w[0])};
        Il2CppClass* k = il2cpp_object_get_class(a);
        float volume = 0;
        if (k == c.box) {
            Vec3 size;
            box_size(a, &size);
            box_centre(a, &centre);
            volume = fabsf(size.x * size.y * size.z) * scale[0] * scale[1] * scale[2];
        } else if (k == c.sphere) {
            sphere_centre(a, &centre);
            float radius = sphere_radius(a) * fmaxf(scale[0], fmaxf(scale[1], scale[2]));
            volume = 4 / 3.f * kPi * radius * radius * radius;
        } else if (k == c.capsule) {
            capsule_centre(a, &centre);
            int axis = capsule_axis(a);
            float radius = capsule_radius(a) * fmaxf(scale[(axis + 1) % 3], scale[(axis + 2) % 3]);
            float middle = fmaxf(0, capsule_height(a) * scale[axis] - 2 * radius);
            volume = kPi * radius * radius * (4 / 3.f * radius + middle);
        }
        Vec3 world;
        tr_toWorld(t, &centre, &world);
        r.add(volume, toLocal(root, world));
    }
    return r;
}

// Moving parts consist of two halves. The one that is attached to the rest of the vehicle belongs
// to the body it is attached to.
struct Volumes { Mass fixed, moving, rest; };

Volumes measureVolumes(void* so) {
    Volumes v;
    void* prefab = fld<void*>(so, SO_PREFAB);
    if (!alive(prefab)) return v;
    void* root = go_transform(prefab);
    v.rest = measureVolume(root, prefab);
    if (!fld<bool>(so, SO_MOVABLE)) return v;
    const struct { const char* name; Mass* half; } halves[] = {{"Fixed", &v.fixed}, {"Moving", &v.moving}};
    for (auto& h : halves)
        if (void* go = findChild(prefab, h.name)) {
            *h.half = measureVolume(root, go);
            v.rest.m -= h.half->m;
            v.rest.sum = v.rest.sum - h.half->sum;
        }
    return v;
}

const Volumes& partVolumes(int id, void* so) {
    static struct { bool known; Volumes v; } cache[512];
    static Volumes other;
    if (id < 0 || id >= 512) return other = measureVolumes(so);
    if (!cache[id].known) cache[id] = {true, measureVolumes(so)};
    return cache[id].v;
}

struct Group {
    float mass, tank;
    Mass volume;
#ifdef DEBUG_SERVER
    int id;
    void* go;
#endif
};  // a moving part with everything that is fixed to it
const int kMaxGroups = 512;

struct EditorWalk {
    Balance& b;
    void* root;
    Group* groups;
    int count;
    // Which half of a moving part an attachment point sits on.
    static bool half(void* node, int point) {
        void* points = fld<void*>(node, NODE_ATTACHMENTS);
        return point >= 0 && point < arrLen(points) && *(bool*)((char*)points + ARRAY_DATA + point * POINT_SIZE + POINT_HALF);
    }
    void addVolume(int group, const Mass& volume, void* part) {
        if (volume.m <= 0) return;
        Vec3 centre = volume.centre(), world;
        tr_toWorld(part, &centre, &world);
        groups[group].volume.add(volume.m, toLocal(root, world));
    }
    // The weight of a fixed part counts for the last moving part before it in the tree (weight), but
    // it moves together with the half it is attached to (body).
    void visit(void* node, int weight, int body) {
        void *so = nodePartSO(node), *go = fld<void*>(node, NODE_GO);
        if (!so) return;
        const int id = fld<int>(node, NODE_PART_ID), parentBody = body;
        const bool first = weight < 0, movable = (first || fld<bool>(so, SO_MOVABLE)) && count < kMaxGroups;
        const bool ownHalf = half(node, fld<int>(node, NODE_POINT));
        if (movable) {
            weight = body = count++;
            groups[body] = {};
#ifdef DEBUG_SERVER
            groups[body].id = id;
            groups[body].go = go;
#endif
        }
        if (alive(go)) {
            void* t = go_transform(go);
            const Volumes& v = partVolumes(id, so);
            addVolume(first || !ownHalf ? body : parentBody, v.fixed, t);
            addVolume(first || ownHalf ? body : parentBody, v.moving, t);
            addVolume(body, v.rest, t);
            groups[weight].mass += fld<float>(so, SO_MASS);
            groups[weight].tank += fld<float>(so, SO_FUEL);
            if (kindOfSO(so) == KIND_ROCKET) {
                Vec3 world;
                tr_worldPos(t, &world);
                addThruster(b, {toLocal(root, world), thrustDirection(so, t, root), configuredThrust(node, so), false, false});
            }
        }
        void* ch = fld<void*>(node, NODE_CHILDREN);
        for (int i = 0; i < arrLen(ch); i++)
            if (void* child = arrAt<void*>(ch, i)) visit(child, weight, movable && !first && half(node, i) == ownHalf ? parentBody : body);
    }
};

void measureEditor(Balance& b, void* tree, void* root, float fuel) {
    static Group groups[kMaxGroups];
    EditorWalk w = {b, root, groups, 0};
    w.visit(tree, -1, -1);
    float tank = 0;
    for (int i = 0; i < w.count; i++) tank += groups[i].tank;
    if (fuel > tank) fuel = tank;
    for (int i = 0; i < w.count; i++) {
        Group& g = groups[i];
        Vec3 at = g.volume.centre();
        DEBUG_MASS(g.id, g.mass + (tank > 0 ? g.tank / tank * fuel * kFuelWeight : 0), ([&] { Vec3 w, l; tr_toWorld(root, &at, &w); return tr_toLocal(go_transform(g.go), &w, &l), l; }()));
        b.vehicle.add(g.mass + (tank > 0 ? g.tank / tank * fuel * kFuelWeight : 0), at);
    }
}

void findAxis(Balance& b) {
    Vec3 force = {0, 0, 0}, torque = {0, 0, 0}, centre = {0, 0, 0}, com = b.total();
    float sum = 0;
    for (int i = 0; i < b.count; i++) {
        const Thruster& t = b.thrusters[i];
        if (t.steering || (b.active && !t.firing)) continue;
        Vec3 f = t.dir * t.force;
        force = force + f;
        torque = torque + cross(t.at - com, f);
        centre = centre + t.at * t.force;
        sum += t.force;
    }
    b.force = len(force);
    b.hasAxis = sum > 0 && b.force > 0.05f * sum;  // otherwise the thrusters push against each other
    if (!b.hasAxis) return;
    b.dir = force * (1 / b.force);
    b.nearest = com + cross(force, torque) * (1 / (b.force * b.force));
    centre = centre * (1 / sum);
    b.at = b.nearest + b.dir * dot(centre - b.nearest, b.dir);
}

// --- cargo ----------------------------------------------------------------------------------------------
// Cargo is every parcel that rests on the vehicle, directly or on other cargo, and does not touch the ground.

const int kMaxCargo = 128;
uint32_t g_hits = 0;            // reusable array for physics queries
void* g_cargo[kMaxCargo];       // parcels; only compared with the parcels of the game, never read
int g_cargoCount = 0;

bool touching(void* a, void* b) {
    Vec3 pa, pb, dir;
    Quat ra, rb;
    float dist;
    void *ta = go_transform(comp_go(a)), *tb = go_transform(comp_go(b));
    tr_worldPos(ta, &pa); tr_worldRot(ta, &ra);
    tr_worldPos(tb, &pb); tr_worldRot(tb, &rb);
    const float s = 0.05f;
    const Vec3 shifts[] = {{0, 0, 0}, {0, -s, 0}, {0, s, 0}, {-s, 0, 0}, {s, 0, 0}, {0, 0, -s}, {0, 0, s}};
    for (Vec3 d : shifts) {
        Vec3 p = pa + d;
        if (phys_penetration(a, &p, &ra, b, &pb, &rb, &dir, &dist)) return true;
    }
    return false;
}

void findCargo(void* game, void* vehicle, Vec3 around) {
    struct Item { void *parcel, *body; bool onVehicle, grounded, carried; };
    static Item items[kMaxCargo];
    static uint8_t link[kMaxCargo][kMaxCargo];
    g_cargoCount = 0;
    void* parcels = fld<void*>(game, GAME_PARCELS);
    void* list = parcels ? fld<void*>(parcels, PARCELS_LIST) : nullptr;
    void* master = go_transform(fld<void*>(vehicle, VEH_MASTER));
    int n = 0;
    for (int i = 0; i < listSize(list) && n < kMaxCargo; i++) {
        void *p = listItem(list, i), *spawned = p ? fld<void*>(p, PARCEL_SPAWNED) : nullptr;
        void* body = spawned && !fld<bool>(p, PARCEL_STATIC) ? fld<void*>(spawned, SPAWNED_BODY) : nullptr;
        if (!alive(body) || rb_kinematic(body)) continue;
        Vec3 at;
        rb_centre(body, &at);
        if (len(at - around) < 40) items[n++] = {p, body, false, false, false};
    }
    if (!n) return;
    memset(link, 0, sizeof link);
    void* hits = il2cpp_gchandle_get_target(g_hits);
    const Quat none = {0, 0, 0, 1};
    int scene = 0;
    phys_scene(&scene);
    void* colliderType = il2cpp_type_get_object(il2cpp_class_get_type(c.collider));
    const int ground = 1 << LAYER_DEFAULT | 1 << LAYER_TERRAIN, mask = ground | 1 << LAYER_VEHICLE | 1 << LAYER_PARCEL;
    auto indexOf = [&](void* body) { for (int k = 0; k < n; k++) if (items[k].body == body) return k; return -1; };
    for (int i = 0; i < n; i++) {
        Item& it = items[i];
        void* spawned = fld<void*>(it.parcel, PARCEL_SPAWNED);
        void* own = go_components(fld<void*>(spawned, SPAWNED_GO), colliderType, true, true, false, false, nullptr);
        for (int k = 0; k < arrLen(own); k++) {
            void* a = arrAt<void*>(own, k);
            if (!alive(a) || !col_enabled(a) || col_trigger(a)) continue;
            Vec3 box[2];
            col_bounds(a, box);
            box[1] = box[1] + Vec3{0.06f, 0.06f, 0.06f};
            int m = phys_overlapBox(&scene, &box[0], &box[1], hits, &none, mask, 1 /* no triggers */);
            for (int h = 0; h < m && h < arrLen(hits); h++) {
                void *o = arrAt<void*>(hits, h), *body = col_body(o);
                if (body == it.body) continue;
                int other = body ? indexOf(body) : -1;
                if (other >= 0) {
                    if (!link[i][other] && touching(a, o)) link[i][other] = link[other][i] = 1;
                    continue;
                }
                void* go = comp_go(o);
                int layer = go_getLayer(go);
                if (layer == LAYER_VEHICLE) {
                    if (!it.onVehicle && tr_root(go_transform(go)) == tr_root(master) && touching(a, o)) it.onVehicle = true;
                } else if (!it.grounded && (ground >> layer & 1) && touching(a, o)) it.grounded = true;
            }
        }
        void* joints = fld<void*>(spawned, SPAWNED_JOINTS);
        for (int k = 0; k < arrLen(joints); k++) {
            void* joint = arrAt<void*>(joints, k);
            int other = alive(joint) ? indexOf(joint_body(joint)) : -1;
            if (other >= 0) link[i][other] = link[other][i] = 1;
        }
    }
    static int queue[kMaxCargo];
    int end = 0;
    auto carry = [&](int k) { if (!items[k].carried && !items[k].grounded) { items[k].carried = true; queue[end++] = k; } };
    for (int i = 0; i < n; i++) if (items[i].onVehicle) carry(i);
    for (int q = 0; q < end; q++)
        for (int k = 0; k < n; k++) if (link[queue[q]][k]) carry(k);
    for (int q = 0; q < end; q++) g_cargo[g_cargoCount++] = items[queue[q]].parcel;
}

void measureCargo(Balance& b, void* game, void* root) {
    if (!g_cargoCount) return;
    void* list = fld<void*>(fld<void*>(game, GAME_PARCELS), PARCELS_LIST);
    for (int i = 0; i < listSize(list); i++) {
        void* p = listItem(list, i);
        bool carried = false;
        for (int k = 0; k < g_cargoCount && !carried; k++) carried = g_cargo[k] == p;
        void* spawned = carried ? fld<void*>(p, PARCEL_SPAWNED) : nullptr;
        void* body = spawned ? fld<void*>(spawned, SPAWNED_BODY) : nullptr;
        if (!alive(body)) continue;
        Vec3 at;
        rb_centre(body, &at);
        b.cargo.add(rb_mass(body), toLocal(root, at));
    }
}

// --- drawing --------------------------------------------------------------------------------------------
const Color kThrust = {1.00f, 0.56f, 0.13f, 1},
            kIdle = {0.72f, 0.70f, 0.78f, 1}, kGood = {0.30f, 0.78f, 0.36f, 1}, kFair = {0.98f, 0.76f, 0.18f, 1}, kBad = {0.93f, 0.27f, 0.25f, 1};

Canvas o;

void arrow(Vec2 a, Vec2 b, float width, Color k) {
    Vec2 d = b - a;
    float l = len(d), head = width * 3.2f;
    if (l > 1e-4f) {  // seen from the front there is only the dot at its start
        d = d * (1 / l);
        if (head > l * 0.7f) head = l * 0.7f;
        Vec2 s = {-d.y, d.x}, neck = b - d * head;
        const float e = 0.02f;
        o.line(a, neck, width + 2 * e, kDark);
        float w = head * 0.62f;
        Vec2 tip = b + d * (e * 2), l1 = neck + s * (w + e * 1.6f) - d * e, l2 = neck - s * (w + e * 1.6f) - d * e;
        o.triangle(tip, kDark, l1, kDark, l2, kDark);
        o.line(a, neck + d * (head * 0.2f), width, k);
        o.triangle(b, k, neck + s * w, k, neck - s * w, k);
    }
}

void massSymbol(Vec2 at, float r) {
    o.disc(at, r + 0.03f, kWhite);
    o.disc(at, r, kDark);
    float in = r - 0.022f;
    o.sector(at, in, 0, kPi / 2, kWhite);
    o.sector(at, in, kPi, kPi * 1.5f, kWhite);
}
void emptySymbol(Vec2 at, float r) {
    o.disc(at, r + 0.025f, kDark);
    o.disc(at, r, kWhite);
    o.disc(at, r * 0.45f, kDark);
}
void thrustSymbol(Vec2 at, float r) {
    o.disc(at, r + 0.025f, kDark);
    o.disc(at, r, kThrust);
    o.disc(at, r * 0.4f, kDark);
}

void drawVehicle(const Balance& b, const View& v) {
    Vec2 p, q;
    Vec3 com = b.total();
    // thrust axis
    if (b.hasAxis) {
        const float half = 7, dash = 0.45f;
        for (float s = -half; s < half; s += 2 * dash)
            if (v.project(b.at + b.dir * s, &p) && v.project(b.at + b.dir * (s + dash), &q)) {
                o.line(p, q, 0.045f, kDark);
                o.line(p, q, 0.022f, kThrust);
            }
    }
    for (int i = 0; i < b.count; i++) {
        const Thruster& t = b.thrusters[i];
        bool counted = t.steering || !b.active || t.firing;
        float l = fmaxf(0.5f, 2.6f * sqrtf(t.force / 2500));
        if (!v.project(t.at, &p) || !v.project(t.at + t.dir * l, &q)) continue;
        Color k = counted ? kThrust : kIdle;
        arrow(p, q, 0.05f, k);
        o.disc(p, 0.065f, kDark);
        o.disc(p, 0.045f, k);
    }
    if (b.hasAxis && v.project(com, &p) && v.project(b.nearest, &q)) {
        float off = len(com - b.nearest);
        o.line(p, q, 0.085f, kDark);
        o.line(p, q, 0.05f, off <= kGoodOffset ? kGood : off <= kFairOffset ? kFair : kBad);
        o.disc(q, 0.05f, kDark);
    }
    if (b.hasAxis && v.project(b.at, &p)) thrustSymbol(p, 0.105f);
    if (b.cargo.m > 0 && v.project(b.vehicle.centre(), &p)) emptySymbol(p, 0.075f);
    if (v.project(com, &p)) massSymbol(p, 0.15f);
}

// --- panel ----------------------------------------------------------------------------------------------

struct Writer {
    char* p; char* end;
    void add(const char* fmt, ...) __attribute__((format(gnu_printf, 2, 3))) {
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(p, end - p, fmt, ap);
        va_end(ap);
        if (n > 0) p += n < end - p ? n : end - p - 1;
    }
    void number(float v, int digits) {
        char* from = p;
        add("%.*f", digits, v);
        localNumber(from);
    }
};

// Icon column of the panel, one entry per line.
enum Icon { ICON_NONE, ICON_MASS, ICON_EMPTY, ICON_THRUST, ICON_STATUS };

struct Panel { char text[512]; Icon icons[8]; int lines; Color status; };

void writePanel(const Balance& b, float gravity, Panel& out) {
    Writer w = {out.text, out.text + sizeof out.text};
    out.lines = 0;
    auto line = [&](Icon icon) { if (out.lines) w.add("\n"); out.icons[out.lines++] = icon; };
    line(ICON_MASS);
    w.add("%s ", tr("Mass"));
    w.number(b.vehicle.m + b.cargo.m, 1);
    if (b.cargo.m > 0) {
        line(ICON_EMPTY);
        w.add("%s ", tr("Without cargo"));
        w.number(b.vehicle.m, 1);
    }
    bool any = false;
    for (int i = 0; i < b.count; i++) any |= !b.thrusters[i].steering;
    if (!any) return;
    line(ICON_THRUST);
    if (!b.hasAxis) { w.add("%s", tr("Thrusters cancel out")); return; }
    if (b.dir.y > 0.5f) {  // the mass that the thrust can hold up while the vehicle is level
        w.add("%s ", b.active ? tr("Active thrust lifts") : tr("Thrust lifts"));
        w.number(b.force * b.dir.y / gravity, 1);
    } else {
        w.add("%s", b.active ? tr("Active thrust") : tr("Total thrust"));
    }
    line(ICON_STATUS);
    Vec3 d = b.total() - b.nearest;
    float off = len(d);
    out.status = off <= kGoodOffset ? kGood : off <= kFairOffset ? kFair : kBad;
    if (off <= kGoodOffset) { w.add("%s", tr("Balanced")); return; }
    w.add("%s ", tr("Center of mass"));
    const struct { float v; const char *plus, *minus; } axes[] = {
        {d.x, "right", "left"},
        {d.z, "front", "back"},
        {d.y, "up", "down"}};
    bool first = true;
    for (auto& a : axes) {
        if (fabsf(a.v) < 0.015f) continue;
        if (!first) w.add(", ");
        first = false;
        w.number(fabsf(a.v), 2);
        w.add(" %s", tr(a.v > 0 ? a.plus : a.minus));
    }
}

const float kTextLeft = 0.52f, kMargin = 0.08f, kRow = 0.447f;  // kRow: line spacing of the text

void drawPanel(const Panel& p, Vec2 topLeft, Vec2 size) {
    Vec2 a = topLeft;
    o.box(a, size, 0.025f, kDark);
    o.box(a, size, 0, kCream);
    for (int i = 0; i < p.lines; i++) {
        Vec2 at = {a.x + 0.27f, a.y - size.y / 2 + kRow * ((p.lines - 1) / 2.f - i)};
        if (p.icons[i] == ICON_MASS) massSymbol(at, 0.095f);
        if (p.icons[i] == ICON_EMPTY) emptySymbol(at, 0.065f);
        if (p.icons[i] == ICON_THRUST) thrustSymbol(at, 0.085f);
        if (p.icons[i] == ICON_STATUS) { o.disc(at, 0.095f, kDark); o.disc(at, 0.07f, p.status); }
    }
}

}  // namespace

static void update(void* game) {
    int state = fld<int>(game, GAME_STATE);
    void *player = fld<void*>(game, GAME_PLAYER), *vehicle = player ? fld<void*>(player, PLAYER_VEHICLE) : nullptr;
    bool driving = state == STATE_DRIVING, editing = state == STATE_EDITOR;
    if ((!driving && !editing) || !vehicle) return o.hide();
    if (getKeyDown(kKey, false, nullptr)) {
        g_on = !g_on;
#ifdef DEBUG_SERVER
        g_logMass = 1;
        LOG("state %d", state);
#endif
        g_on ? playSubmit(nullptr) : playBack(nullptr);
    }
    if (!g_on) return o.hide();

    void* editor = fld<void*>(game, GAME_EDITOR);
    void* tree = driving ? fld<void*>(vehicle, VEH_ROOT) : editor ? fld<void*>(editor, ED_TREE) : nullptr;
    void* part = tree && driving ? fld<void*>(tree, NODE_PART) : nullptr;
    void* rootGo = driving ? (part ? fld<void*>(part, PART_GO) : nullptr) : tree ? fld<void*>(tree, NODE_GO) : nullptr;
    if (!alive(rootGo)) return o.hide();
    void* root = go_transform(rootGo);

    void* conf = confObject();
    if (!conf) return;
    static bool failed = false;
    if (failed) return;
    if (!alive(o.go) && !o.create(fld<void*>(conf, CONF_UI_ROOT), "QoL Balance", 24000)) { failed = true; return; }

    static Balance b;
    static float wait = 0;
    static void* measured = nullptr;
    wait -= unscaledDeltaTime();
    bool refresh = wait <= 0 || root != measured || !go_active(o.go);
    if (refresh) wait = 0.15f;
    measured = root;
    if (driving || refresh) {
        b.vehicle = b.cargo = {};
        b.count = 0;
        b.active = false;
    }
    if (driving) {
        measureDriving(b, vehicle, root);
        if (refresh) {
            Vec3 at;
            tr_worldPos(root, &at);
            findCargo(game, vehicle, at);
        }
        measureCargo(b, game, root);
    } else if (refresh) {
        measureEditor(b, tree, root, fld<float>(vehicle, VEH_FUEL));
    }
    if (b.vehicle.m <= 0) return o.hide();
    findAxis(b);
#ifdef DEBUG_SERVER
    if (g_logMass) {
        Vec3 t = b.vehicle.centre();
        if (b.vehicle.m > 0) LOG("total %.3f at %.3f %.3f %.3f, cargo %.3f, axis %.3f %.3f %.3f through %.3f %.3f %.3f", b.vehicle.m, t.x, t.y, t.z, b.cargo.m, b.dir.x, b.dir.y, b.dir.z, b.nearest.x, b.nearest.y, b.nearest.z);
        g_logMass = 0;
    }
#endif
    View v = {};
    void* camera = fld<void*>(conf, driving ? CONF_MAIN_CAMERA : CONF_EDITOR_CAMERA);
    if (!alive(camera)) return o.hide();
    v.setCamera(camera);
    void* smooth = driving ? fld<void*>(vehicle, VEH_INTERPOLATE) : nullptr;
    if (alive(smooth)) {  // the picture shows the vehicle between two physics steps
        interpolate(smooth, nullptr);
        v.pos = fld<Vec3>(smooth, INTERP_POS);
        v.rot = fld<Quat>(smooth, INTERP_ROT);
    } else v.scaled = root;

    static Panel panel;
    Vec3 g;
    phys_gravity(&g);
    if (refresh || !o.shown[0]) writePanel(b, fmaxf(len(g), 0.1f), panel);
    o.show();
    float right = 5 * v.width / v.height - 0.35f, top = 4.65f;
    o.write(panel.text);
    Vec2 text = o.textSize(), size = {kTextLeft + text.x + 0.2f, text.y + 2 * kMargin};
    place(o.text, right - size.x + kTextLeft, top - size.y / 2, -1);

    o.begin(v.height);
    drawVehicle(b, v);
    drawPanel(panel, {right - size.x, top}, size);
    o.upload();
}

void balanceUpdate(void* game) {
#ifdef DEBUG_SERVER
    LARGE_INTEGER a, z, f;
    QueryPerformanceCounter(&a);
    update(game);
    QueryPerformanceCounter(&z);
    QueryPerformanceFrequency(&f);
    static double sum = 0, worst = 0;
    static int frames = 0;
    double ms = (z.QuadPart - a.QuadPart) * 1000. / f.QuadPart;
    sum += ms;
    if (ms > worst) worst = ms;
    if (++frames == 120) { if (g_on) LOG("time avg %.3f ms, worst %.3f ms, vertices %d", sum / frames, worst, o.n); sum = worst = 0, frames = 0; }
#else
    update(game);
#endif
}

bool installBalance() {
    c = {findClass("UnityEngine", "Collider"), findClass("UnityEngine", "BoxCollider"), findClass("UnityEngine", "SphereCollider"), findClass("UnityEngine", "CapsuleCollider")};
    for (size_t i = 0; i < sizeof c / sizeof(void*); i++) if (!((void**)&c)[i]) { LOG("balance: missing class %d", (int)i); return false; }
    bool ok = true;
    ok &= bindMethod(interpolate, "", "InterpolateBehaviour", "UpdateInterpPosRot", 0);
    ok &= bindMethod(getKeyDown, "", "Control", "GetKeyDown", 2);
    if (ok) g_hits = il2cpp_gchandle_new(il2cpp_array_new(c.collider, 256), false);
    return ok;
}
