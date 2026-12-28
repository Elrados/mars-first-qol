#include "symmetry.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include "node.h"
#include "newparts.h"

namespace {

const float kNear = 0.05f;      // the game's own tolerance for attachment points
Il2CppClass* cFilter;
bool (*partSoFind)(int id, void** so, void*);

bool same(Vec3 p, Vec3 q, float tolerance) { return len(p - q) < tolerance; }

// Vertices of a part as the editor shows it, in the space of the part.
std::vector<Vec3> verticesOf(void* so) {
    std::vector<Vec3> out;
    void* prefab = fld<void*>(so, SO_EDITOR_PREFAB);
    if (!unity::alive(prefab)) return out;
    void* root = transformOf(prefab);
    void* found = unity::go_components(prefab, il2cpp_type_get_object(il2cpp_class_get_type(cFilter)), true, true, true, false, nullptr);
    for (int i = 0; i < arrLen(found); i++) {
        void *filter = arrAt<void*>(found, i), *mesh = unity::alive(filter) ? unity::mf_mesh(filter) : nullptr;
        if (!unity::alive(mesh)) continue;
        void *t = transformOf(unity::comp_go(filter)), *v = unity::mesh_read(mesh, 0 /* position */, 0 /* float */, 3);
        for (int k = 0; k < arrLen(v); k++) {
            Vec3 p = arrAt<Vec3>(v, k), world, local;
            unity::tr_toWorld(t, &p, &world);
            unity::tr_toLocal(root, &world, &local);
            out.push_back(local);
        }
    }
    return out;
}

// Tells how much of a shape changes when it is turned or reflected.
struct Cloud {
    std::vector<Vec3> v;
    std::unordered_map<int64_t, std::vector<Vec3>> cells;
    static int64_t key(int x, int y, int z) { return ((int64_t)(x + 4096) << 40) | ((int64_t)(y + 4096) << 20) | (z + 4096); }
    static int cell(float x) { return (int)floorf(x / kNear); }
    explicit Cloud(std::vector<Vec3> all) : v(std::move(all)) {
        for (Vec3 p : v) {
            auto& c = cells[key(cell(p.x), cell(p.y), cell(p.z))];
            if (std::none_of(c.begin(), c.end(), [&](Vec3 q) { return same(p, q, 1e-3f); })) c.push_back(p);
        }
    }
    bool has(Vec3 p) const {
        for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) {
            auto c = cells.find(key(cell(p.x) + x, cell(p.y) + y, cell(p.z) + z));
            if (c != cells.end()) for (Vec3 q : c->second) if (same(p, q, kNear * 0.8f)) return true;
        }
        return false;
    }
    float change(const Iso& m) const {
        const size_t step = v.size() / 400 + 1;
        int missed = 0, tested = 0;
        for (size_t i = 0; i < v.size(); i += step) { tested++; missed += !has(m(v[i])); }
        return tested ? (float)missed / tested : 0;
    }
};

void findSymmetries(PartShape& s) {
    std::vector<Vec3> all = verticesOf(s.so);
    Vec3 lo = {1e9f, 1e9f, 1e9f}, hi = lo * -1;
    for (Vec3 p : all) {
        lo = {fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)};
        hi = {fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)};
    }
    std::vector<Vec3> centres = {s.centre};
    if (!all.empty()) centres.push_back((lo + hi) * 0.5f);
    const bool tilts = newPartIndex(s.so) >= 0;
    const Cloud cloud(std::move(all));
    // All 48 ways to map the axes of a cube onto each other.
    static const int order[6][3] = {{0, 1, 2}, {1, 0, 2}, {0, 2, 1}, {2, 1, 0}, {1, 2, 0}, {2, 0, 1}};
    for (auto& o : order) for (int signs = 0; signs < 8; signs++) {
        Iso m = {};
        int cost = 0;
        for (int r = 0; r < 3; r++) {
            m.a[r][o[r]] = signs >> r & 1 ? -1.f : 1.f;
            cost += (signs >> r & 1) + (o[r] != r) * 4;
        }
        if (tilts && m.a[1][1] != 1) continue;   // the tilt is up and down
        for (Vec3 c : centres) {
            m.b = {0, 0, 0};
            m.b = c - m(c);
            if (!s.fits(m)) continue;
            bool known = false;
            for (auto& k : s.symmetries) known |= samePose(k.m, m);
            if (known) continue;
            float change = cloud.change(m);
            s.symmetries.push_back({m, cost + 20 * s.reverses(m) + 100 * (int)lroundf(change * 50)});
        }
    }
    std::stable_sort(s.symmetries.begin(), s.symmetries.end(), [](auto& p, auto& q) { return p.cost < q.cost; });
}

}  // namespace

bool Iso::mirrors() const {
    Vec3 x = {a[0][0], a[1][0], a[2][0]}, y = {a[0][1], a[1][1], a[2][1]}, z = {a[0][2], a[1][2], a[2][2]};
    return dot(cross(x, y), z) < 0;
}

Iso operator*(const Iso& p, const Iso& q) {
    Iso r;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) r.a[i][k] = p.a[i][0] * q.a[0][k] + p.a[i][1] * q.a[1][k] + p.a[i][2] * q.a[2][k];
    r.b = p(q.b);
    return r;
}

Iso inverse(const Iso& p) {
    Iso r;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) r.a[i][k] = p.a[k][i];
    r.b = {0, 0, 0};
    r.b = r(p.b) * -1;
    return r;
}

Iso isoOf(Vec3 pos, Quat rot) {
    Vec3 x = rotate(rot, {1, 0, 0}), y = rotate(rot, {0, 1, 0}), z = rotate(rot, {0, 0, 1});
    return {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}, pos};
}

bool samePose(const Iso& p, const Iso& q) {
    if (!same(p.b, q.b, kNear)) return false;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) if (fabsf(p.a[i][k] - q.a[i][k]) > 0.02f) return false;
    return true;
}

bool PartShape::fits(const Iso& m) const {
    for (const Point& p : points) {
        Vec3 at = m(p.at), normal = m.turn(p.normal);
        bool found = false;
        for (const Point& q : points) found |= same(at, q.at, kNear) && dot(normal, q.normal) > 0.99f && (!movable || p.half == q.half);
        if (!found) return false;
    }
    return true;
}

int PartShape::pointAt(Vec3 at) const {
    for (size_t i = 0; i < points.size(); i++) if (same(points[i].at, at, kNear)) return (int)i;
    return -1;
}

bool PartShape::reverses(const Iso& m) const {
    if (!servo) return false;
    // The sense of rotation is kept if the axis is reversed exactly when the part is reflected.
    return (dot(m.turn(axis), axis) < 0) != m.mirrors();
}

const PartShape* partShape(int id) {
    static std::map<int, PartShape> cache;
    auto known = cache.find(id);
    if (known != cache.end()) return known->second.so ? &known->second : nullptr;
    PartShape& s = cache[id];
    s.so = nullptr;
    void* so = nullptr;
    if (!partSoFind(id, &so, nullptr) || !so) return nullptr;
    s.so = so;
    s.movable = fld<bool>(so, SO_MOVABLE);
    s.centre = {0, 0, 0};
    void* points = fld<void*>(so, SO_ATTACHMENTS);
    for (int i = 0; i < arrLen(points); i++) {
        char* p = (char*)points + 0x20 + i * POINT_SIZE;    // offset, normal, fixedToParent
        s.points.push_back({*(Vec3*)p, *(Vec3*)(p + sizeof(Vec3)), *(bool*)(p + POINT_HALF)});
        s.centre = s.centre + s.points.back().at;
    }
    if (!s.points.empty()) s.centre = s.centre * (1.f / s.points.size());
    s.servo = kindOfSO(so) == KIND_SERVO;
    if (s.servo) {  // joints turn around the x axis of their anchor
        Vec3 e = fld<Vec3>(so, SO_SERVO_AXIS) * (kPi / 180);
        s.axis = {cosf(e.y) * cosf(e.z) + sinf(e.x) * sinf(e.y) * sinf(e.z), cosf(e.x) * sinf(e.z), -sinf(e.y) * cosf(e.z) + sinf(e.x) * cosf(e.y) * sinf(e.z)};
    }
    findSymmetries(s);
#ifdef DEBUG_SERVER
    int mirrored = 0;
    for (auto& k : s.symmetries) mirrored += k.m.mirrors();
    for (auto& k : s.symmetries) if (k.m.mirrors()) { LOG("shape %d: %d symmetries, %d reflections, best cost %d", id, (int)s.symmetries.size(), mirrored, k.cost); break; }
    if (!mirrored) LOG("shape %d: no reflection", id);
#endif
    return &s;
}

#ifdef DEBUG_SERVER
float shapeChange(const PartShape* s, const Iso& m) {
    static std::map<const PartShape*, Cloud> clouds;
    auto c = clouds.find(s);
    if (c == clouds.end()) c = clouds.emplace(s, Cloud(verticesOf(s->so))).first;
    return c->second.change(m);
}
#endif

bool installSymmetry() {
    cFilter = findClass("UnityEngine", "MeshFilter");
    return cFilter && bindMethod(partSoFind, "", "PartSO", "Find", 2);
}
