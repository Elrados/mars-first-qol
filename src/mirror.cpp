// Mirror mode, the part that changes the vehicle.
//
// The editor has many ways to change a vehicle: placing, pasting, deleting, painting, key bindings,
// channels and the settings of this mod. Instead of following each of them, the vehicle is compared
// with its state in the previous frame, and every difference is repeated on the other side. The
// editor stores its undo step before a change, so the repetition ends up in the same step.
#include "mirror.h"
#include <algorithm>
#include "newparts.h"
#include "node.h"
#include "symmetry.h"

using namespace unity;

Mirror g_mirror;

namespace {

void (*attachedPose)(void* parent, int parentPoint, int ownPoint, int angle, int partId, bool cursor, Vec3* pos, Quat* rot, void*);
void* (*createNode)(void* parent, int parentPoint, int ownPoint, int angle, int partId, int group, int color, void*);
void (*instantiateNode)(void* node, void* parent, int parentPoint, void* master, void* conflictMaster, int order, void*);
bool (*findConflicts)(void* ed, void* prefab, const Vec3* pos, const Quat* rot, void* parent, bool* outside, void*);
void (*showConflicts)(void* ed, void*);
void (*reconnectSafe)(void* ed, void* nodes, void* disconnected, void*);
void (*refreshVehicle)(void* ed, void*);
void (*centreCamera)(void* camera, void* tree, void* master, void*);
void (*paintNode)(void* node, void*);
void (*setMaterial)(void* node, void* material, void*);
void (*resetMaterial)(void* node, void*);
int (*partsLeft)(void* inventory, int partId, void*);
void (*usePart)(void* inventory, int partId, void*);
void (*returnPart)(void* inventory, int partId, void*);

Il2CppClass *cGameObject, *cFilter, *cControl;

const int kAngles = 24;         // steps of a part around its attachment point
const int kMaxBindings = 8;
const int kPasteTree = -2;      // instead of a part id while a copied group is placed
enum { TOOL_BRUSH = 0 };

struct Binding { int key, gamepad; };

struct Part {                   // one part of the vehicle
    void* node;
    const PartShape* shape;
    int id, color, group;
    Iso pose;
    bool autoReturn;
    int bindingCount;
    Binding bindings[kMaxBindings];
    int16_t settings[kMaxParams];
};
typedef std::vector<Part> Vehicle;

struct WorldPoint { Vec3 at, normal; int part, index; };

Vehicle g_before, g_now;                // g_now is kept up to date while changes are repeated
std::vector<WorldPoint> g_points;       // attachment points of g_now
void* g_root = nullptr;                 // of g_before, null = nothing to compare with

void *g_ed, *g_game;                    // during a call of mirrorEdit
int g_missing_, g_blocked;              // parts that could not be mirrored in this frame
char g_note[128] = "";
float g_noteTime = 0;

// --- reading the vehicle --------------------------------------------------------------------------------

Part readPart(void* node) {
    Part p = {};
    p.node = node;
    p.id = fld<int>(node, NODE_PART_ID);
    p.shape = partShape(p.id);
    p.color = fld<int>(node, NODE_COLOR);
    p.group = fld<int>(node, NODE_GROUP);
    p.pose = isoOf(fld<Vec3>(node, NODE_POS), fld<Quat>(node, NODE_ROT));
    p.autoReturn = fld<bool>(node, NODE_AUTO_RETURN);
    void* b = fld<void*>(node, NODE_BINDINGS);
    p.bindingCount = arrLen(b) < kMaxBindings ? arrLen(b) : kMaxBindings;
    for (int i = 0; i < p.bindingCount; i++) p.bindings[i] = arrAt<Binding>(b, i);
    memcpy(p.settings, ext(node)->v, sizeof p.settings);
    return p;
}

void readTree(void* node, Vehicle& out) {   // parents come before their children
    if (!node) return;
    out.push_back(readPart(node));
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) readTree(arrAt<void*>(ch, i), out);
}

void addPoints(int part) {
    const Part& p = g_now[part];
    if (!p.shape) return;
    for (size_t i = 0; i < p.shape->points.size(); i++) {
        const Point& a = p.shape->points[i];
        g_points.push_back({p.pose(a.at), p.pose.turn(a.normal), part, (int)i});
    }
}

void readVehicle() {
    g_now.clear();
    g_points.clear();
    readTree(fld<void*>(g_ed, ED_TREE), g_now);
    for (size_t i = 0; i < g_now.size(); i++) addPoints((int)i);
}

bool sameSettings(const Part& p, const Part& q) {
    return p.autoReturn == q.autoReturn && p.group == q.group && p.bindingCount == q.bindingCount &&
           !memcmp(p.bindings, q.bindings, p.bindingCount * sizeof(Binding)) && !memcmp(p.settings, q.settings, sizeof p.settings);
}

// --- mirror images -----------------------------------------------------------------------------------------

// Every combination of the active planes gives one more image, up to seven.
std::vector<Iso> images() {
    std::vector<Iso> out;
    for (int set = 1; set < 8; set++) {
        Iso g = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}};
        bool valid = true;
        for (int i = 0; i < 3; i++) {
            if (!(set >> i & 1)) continue;
            valid &= g_mirror.axis[i].on;
            g.a[i][i] = -1;
            (&g.b.x)[i] = 2 * mirrorPlane(i);
        }
        if (valid) out.push_back(g);
    }
    return out;
}

// Finds the part at the mirrored place. how: the reflection within the part that is left over.
int findImage(const PartShape* shape, int id, const Iso& image, Iso* how) {
    if (!shape) return -1;
    const Vec3 centre = image(shape->centre);
    for (size_t i = 0; i < g_now.size(); i++) {
        const Part& p = g_now[i];
        if (p.id != id || len(p.pose(shape->centre) - centre) > 0.05f) continue;
        *how = inverse(image) * p.pose;
        if (shape->fits(*how)) return (int)i;
    }
    return -1;
}

// Parts across a plane that are not quite symmetric nearly coincide with their image. There is no
// room for it, and no need either.
bool coincides(const PartShape* shape, int id, const Iso& image) {
    const Vec3 middle = fld<Vec3>(shape->so, SO_BOUNDS), at = image(middle);
    return std::any_of(g_now.begin(), g_now.end(), [&](const Part& p) { return p.id == id && len(p.pose(middle) - at) < 0.6f; });
}

struct Place { int parent, parentPoint, ownPoint, angle; Iso how; Vec3 pos; Quat rot; };

bool pointIsFree(const WorldPoint& p) {
    void* node = g_now[p.part].node;
    void* ch = fld<void*>(node, NODE_CHILDREN);
    return p.index < arrLen(ch) && !arrAt<void*>(ch, p.index) && !(fld<void*>(node, NODE_PARENT) && fld<int>(node, NODE_POINT) == p.index);
}

// Where and how a part has to be attached to look like the mirror image of an existing one.
// point: attachment point that holds the original; its image is preferred.
bool findPlace(const PartShape* shape, int id, const Iso& image, int point, Place* out) {
    if (!shape) return false;
    const bool reflect = image.mirrors();
    const int n = (int)shape->points.size();
    for (auto& s : shape->symmetries) {
        if (s.m.mirrors() != reflect) continue;
        const Iso pose = image * s.m;
        const int first = point >= 0 && point < n ? shape->pointAt(inverse(s.m)(shape->points[point].at)) : -1;
        for (int k = -1; k < n; k++) {
            const int own = k < 0 ? first : k;
            if (own < 0 || (k >= 0 && k == first)) continue;
            const Vec3 at = pose(shape->points[own].at), normal = pose.turn(shape->points[own].normal);
            for (const WorldPoint& w : g_points) {
                if (len(w.at - at) > 0.05f || dot(w.normal, normal) > -0.99f || !pointIsFree(w)) continue;
                for (int angle = 0; angle < kAngles; angle++) {
                    Place p = {w.part, w.index, own, angle, s.m, {}, {}};
                    attachedPose(g_now[w.part].node, w.index, own, angle, id, false, &p.pos, &p.rot, nullptr);
                    if (samePose(isoOf(p.pos, p.rot), pose)) { *out = p; return true; }
                }
            }
        }
    }
    return false;
}

bool collides(const PartShape* shape, const Place& p) {
    void* list = fld<void*>(g_ed, ED_CONFLICT_NODES);
    const int before = fld<int>(list, LIST_SIZE);
    bool outside = false;
    findConflicts(g_ed, fld<void*>(shape->so, SO_PREFAB), &p.pos, &p.rot, g_now[p.parent].node, &outside, nullptr);
    return outside || fld<int>(list, LIST_SIZE) > before;
}

// --- repeating changes --------------------------------------------------------------------------------------

int available(int id) {
    if (fld<bool>(fld<void*>(g_game, GAME_PLAYER), PLAYER_NO_PART_COST)) return 1 << 20;
    return partsLeft(fld<void*>(g_game, GAME_INVENTORY), id, nullptr);
}

// The key a control really has: an empty override stands for the default of its action.
Binding defaultBinding(void* so, int control) {
    Binding b = {0, 0};
    void* actions = fld<void*>(so, SO_ACTIONS);
    static FieldInfo* field = il2cpp_class_get_field_from_name(cControl, "bindings");
    void* all = nullptr;
    if (field) il2cpp_field_static_get_value(field, &all);
    if (!all || control >= arrLen(actions)) return b;
    static MethodInfo* get = findMethod(il2cpp_object_get_class(all), "TryGetValue", 2);
    Binding found = {0, 0};
    if (get && ((bool (*)(void*, int, Binding*, void*))get->ptr)(all, fld<int>(arrAt<void*>(actions, control), ACT_ACTION), &found, get)) b = found;
    return b;
}

void copySettings(const Part& from, Part& to, const Iso& how) {
    void* node = to.node;
    fld<bool>(node, NODE_AUTO_RETURN) = from.autoReturn;
    fld<int>(node, NODE_GROUP) = from.group;
    memcpy(ext(node)->v, from.settings, sizeof from.settings);
    Binding keys[kMaxBindings];
    memcpy(keys, from.bindings, sizeof keys);
    if (from.shape->reverses(how) && from.bindingCount >= 2) {
        // Mirrored movement: the two directions change places.
        Binding usual[2] = {defaultBinding(from.shape->so, 0), defaultBinding(from.shape->so, 1)};
        for (int i = 0; i < 2; i++) {
            const Binding &other = from.bindings[1 - i], &own = usual[i], &otherUsual = usual[1 - i];
            keys[i] = {other.key ? other.key : otherUsual.key, other.gamepad ? other.gamepad : otherUsual.gamepad};
            if (keys[i].key == own.key) keys[i].key = 0;
            if (keys[i].gamepad == own.gamepad) keys[i].gamepad = 0;
        }
        const int lower = nodeGet(from.node, KIND_SERVO, MP_LOWER), upper = nodeGet(from.node, KIND_SERVO, MP_UPPER);
        nodeSet(node, KIND_SERVO, MP_LOWER, -upper);
        nodeSet(node, KIND_SERVO, MP_UPPER, -lower);
        nodeSet(node, KIND_SERVO, MP_REST, -nodeGet(from.node, KIND_SERVO, MP_REST));
    }
    void* b = fld<void*>(node, NODE_BINDINGS);
    for (int i = 0; i < arrLen(b) && i < from.bindingCount; i++) arrAt<Binding>(b, i) = keys[i];
    to = readPart(node);
}

enum Result { NOTHING_TO_DO, ADDED, MISSING, BLOCKED };

Result addImage(const Part from, const Iso& mirror) {   // by value, g_now grows here
    if (!from.shape) return NOTHING_TO_DO;
    const Iso image = mirror * from.pose;
    Iso how;
    if (findImage(from.shape, from.id, image, &how) >= 0) return NOTHING_TO_DO;   // there already, or the part itself
    if (coincides(from.shape, from.id, image)) return NOTHING_TO_DO;
    if (available(from.id) < 1) return MISSING;
    Place p;
    if (!findPlace(from.shape, from.id, image, fld<int>(from.node, NODE_POINT), &p) || collides(from.shape, p)) return BLOCKED;
    void* parent = g_now[p.parent].node;
    void* node = createNode(parent, p.parentPoint, p.ownPoint, p.angle, from.id, from.group, from.color, nullptr);
    Part to = readPart(node);
    copySettings(from, to, p.how);
    instantiateNode(node, parent, p.parentPoint, fld<void*>(g_ed, ED_MASTER), fld<void*>(g_ed, ED_CONFLICT_MASTER), 0, nullptr);
    usePart(fld<void*>(g_game, GAME_INVENTORY), from.id, nullptr);
    phys_sync();    // the next search for conflicts has to see the new part
    g_now.push_back(to);
    addPoints((int)g_now.size() - 1);
    return ADDED;
}

// Parts still without an image. A plane away from the CPU has nothing to hold the images until the
// vehicle reaches across it, so they are tried again whenever something is added.
struct Waiting { int id; Iso pose, mirror; Result why; };
std::vector<Waiting> g_waiting;

void addImages(const std::vector<Part>& added) {
    const std::vector<Iso> mirrors = images();
    g_waiting.erase(std::remove_if(g_waiting.begin(), g_waiting.end(), [&](const Waiting& w) {
        return std::none_of(mirrors.begin(), mirrors.end(), [&](const Iso& g) { return samePose(g, w.mirror); });
    }), g_waiting.end());
    const size_t old = g_waiting.size();
    for (auto& p : added) for (auto& g : mirrors) g_waiting.push_back({p.id, p.pose, g, BLOCKED});
    // One image can be what the next one is attached to.
    for (bool progress = true; progress;) {
        progress = false;
        for (size_t i = 0; i < g_waiting.size(); i++) {
            Waiting& w = g_waiting[i];
            if (w.id < 0) continue;
            auto from = std::find_if(g_now.begin(), g_now.end(), [&](const Part& p) { return p.id == w.id && samePose(p.pose, w.pose); });
            w.why = from == g_now.end() ? NOTHING_TO_DO : addImage(*from, w.mirror);
            progress |= w.why == ADDED;
            if (w.why == ADDED || w.why == NOTHING_TO_DO) w.id = -1;
        }
    }
    for (size_t i = old; i < g_waiting.size(); i++) if (g_waiting[i].id >= 0) (g_waiting[i].why == MISSING ? g_missing_ : g_blocked)++;
    g_waiting.erase(std::remove_if(g_waiting.begin(), g_waiting.end(), [](const Waiting& w) { return w.id < 0; }), g_waiting.end());
}

struct NodeList {               // a managed List<Vehicle.Node>
    uint32_t handle = 0;
    MethodInfo *add_, *clear_;
    void* get() { return il2cpp_gchandle_get_target(handle); }
    bool create(void* like) {
        if (handle) return true;
        Il2CppClass* k = il2cpp_object_get_class(like);
        MethodInfo* init = findMethod(k, ".ctor", 0);
        add_ = findMethod(k, "Add", 1);
        clear_ = findMethod(k, "Clear", 0);
        if (!init || !add_ || !clear_) return false;
        void* list = il2cpp_object_new(k);
        ((void (*)(void*, void*))init->ptr)(list, init);
        handle = il2cpp_gchandle_new(list, false);
        return true;
    }
    void add(void* node) { ((void (*)(void*, void*, void*))add_->ptr)(get(), node, add_); }
    void clear() { ((void (*)(void*, void*))clear_->ptr)(get(), clear_); }
} g_list;

void collect(void* node, std::vector<void*>& out) {
    if (!node || std::find(out.begin(), out.end(), node) != out.end()) return;
    out.push_back(node);
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) collect(arrAt<void*>(ch, i), out);
}

// The same steps as deleting in the editor: parts that are held in another way stay.
void removeParts(const std::vector<void*>& nodes) {
    if (!g_list.create(fld<void*>(g_ed, ED_HOVER_NODES))) return;
    g_list.clear();
    for (void* n : nodes) g_list.add(n);
    reconnectSafe(g_ed, g_list.get(), fld<void*>(g_ed, ED_DISCONNECTED), nullptr);
    std::vector<void*> gone;
    for (void* n : nodes) collect(n, gone);
    void* inventory = fld<void*>(g_game, GAME_INVENTORY);
    for (void* n : gone) returnPart(inventory, fld<int>(n, NODE_PART_ID), nullptr);
    for (void* n : nodes) {
        if (void* parent = fld<void*>(n, NODE_PARENT)) {
            void* ch = fld<void*>(parent, NODE_CHILDREN);
            int i = fld<int>(n, NODE_PARENT_INDEX);
            if (i >= 0 && i < arrLen(ch)) arrAt<void*>(ch, i) = nullptr;
            fld<void*>(n, NODE_PARENT) = nullptr;
        }
        for (int off : {NODE_GO, NODE_CONFLICT_GO})
            if (alive(fld<void*>(n, off))) obj_destroy(fld<void*>(n, off), 0);
    }
    g_list.clear();
    phys_sync();
}

void finishChanges() {
    refreshVehicle(g_ed, nullptr);
    centreCamera(fld<void*>(g_ed, ED_CAMERA), fld<void*>(g_ed, ED_TREE), fld<void*>(g_ed, ED_MASTER_GO), nullptr);
}

void repeatChanges() {
    // Parts are recognised by their node and their place.
    auto byNode = [](const Part* p, const Part* q) { return p->node < q->node; };
    std::vector<const Part*> old, now;
    for (auto& p : g_before) old.push_back(&p);
    for (auto& p : g_now) now.push_back(&p);
    std::sort(old.begin(), old.end(), byNode);
    std::sort(now.begin(), now.end(), byNode);
    auto find = [&](const std::vector<const Part*>& in, const Part& p) -> const Part* {
        auto i = std::lower_bound(in.begin(), in.end(), &p, byNode);
        return i != in.end() && (*i)->node == p.node && (*i)->id == p.id && samePose((*i)->pose, p.pose) ? *i : nullptr;
    };
    std::vector<Part> removed, added, changed;
    std::vector<bool> painted;
    for (auto& p : g_before) if (!find(now, p)) removed.push_back(p);
    for (auto& p : g_now) {
        const Part* was = find(old, p);
        if (!was) added.push_back(p);
        else if (was->color != p.color || !sameSettings(*was, p)) changed.push_back(p);
    }
    if (removed.empty() && added.empty() && changed.empty()) return;

    const std::vector<Iso> mirrors = images();
    Iso how;
    if (!removed.empty()) {
        std::vector<void*> nodes;
        for (auto& p : removed) for (auto& g : mirrors) {
            int i = findImage(p.shape, p.id, g * p.pose, &how);
            if (i > 0 && std::find(nodes.begin(), nodes.end(), g_now[i].node) == nodes.end()) nodes.push_back(g_now[i].node);
        }
        if (!nodes.empty()) {
            removeParts(nodes);
            finishChanges();
            readVehicle();
        }
    }
    if (!added.empty()) {
        const size_t count = g_now.size();
        addImages(added);
        if (g_now.size() != count) finishChanges();
    }
    for (auto& p : changed) for (auto& g : mirrors) {
        int i = findImage(p.shape, p.id, g * p.pose, &how);
        if (i < 0 || g_now[i].node == p.node) continue;
        void* node = g_now[i].node;
        // Changed on both sides at once, for example by copying settings to all parts alike.
        if (std::any_of(changed.begin(), changed.end(), [&](const Part& q) { return q.node == node; })) continue;
        if (g_now[i].color != p.color) {
            fld<int>(node, NODE_COLOR) = p.color;
            paintNode(node, nullptr);
        }
        copySettings(p, g_now[i], how);
    }
}

void updateNote() {
    if (g_noteTime > 0 && (g_noteTime -= unscaledDeltaTime()) <= 0) g_note[0] = 0;
    if (!g_missing_ && !g_blocked) return;
    char* p = g_note;
    size_t room = sizeof g_note;
    if (g_missing_) {
        int n = snprintf(p, room, g_missing_ == 1 ? tr("%d part missing") : tr("%d parts missing"), g_missing_);
        p += n, room -= n;
    }
    if (g_blocked) snprintf(p, room, "%s%s %d", g_missing_ ? "\n" : "", tr("No place yet for"), g_blocked);
    g_noteTime = 5;
}

// --- preview ------------------------------------------------------------------------------------------------
// Copies of the cursor below holders that reflect everything inside them. The materials of the game
// cope with that; the part itself is replaced by its rotated version when it is placed.

struct Ghost { uint32_t holder = 0, go = 0; } g_ghosts[7];

void* target(uint32_t handle) { void* o = handle ? il2cpp_gchandle_get_target(handle) : nullptr; return alive(o) ? o : nullptr; }

bool prepareGhost(Ghost& g, void* cursor) {
    if (target(g.holder) && target(g.go)) return true;
    if (g.holder) { il2cpp_gchandle_free(g.holder); il2cpp_gchandle_free(g.go); }
    void* holder = il2cpp_object_new(cGameObject);
    go_create(holder, il2cpp_string_new("QoL Mirror Image"));
    tr_setParent(transformOf(holder), tr_parent(transformOf(cursor)), false);
    g.holder = il2cpp_gchandle_new(holder, false);
    go_setActive(holder, false);
    void* go = clone(cursor, holder, "Cursor");
    go_setActive(go, true);
    g.go = il2cpp_gchandle_new(go, false);
    return true;
}

void showGhost(Ghost& g, void* cursor, const Iso& mirror) {
    if (!prepareGhost(g, cursor)) return;
    void *holder = transformOf(target(g.holder)), *from = transformOf(cursor), *to = transformOf(target(g.go));
    const Vec3 scale = {mirror.a[0][0], mirror.a[1][1], mirror.a[2][2]};
    tr_setPos(holder, &mirror.b);
    tr_setScale(holder, &scale);
    Vec3 v;
    Quat q;
    tr_getPos(from, &v), tr_setPos(to, &v);
    tr_getScale(from, &v), tr_setScale(to, &v);
    tr_getRot(from, &q), tr_setRot(to, &q);
    void *source = componentOf(cursor, cFilter), *filter = componentOf(target(g.go), cFilter);
    if (source && filter && mf_mesh(source) != mf_mesh(filter)) mf_setMesh(filter, mf_mesh(source));
    if (!go_active(target(g.holder))) go_setActive(target(g.holder), true);
}

void hideGhosts(int from = 0) {
    for (int i = from; i < 7; i++)
        if (void* holder = target(g_ghosts[i].holder)) if (go_active(holder)) go_setActive(holder, false);
}

// Whether a copied group can be placed this many times.
bool groupAvailable(void* tree, int copies) {
    std::vector<void*> nodes;
    collect(tree, nodes);
    std::vector<int> ids;
    for (void* n : nodes) ids.push_back(fld<int>(n, NODE_PART_ID));
    return std::all_of(ids.begin(), ids.end(), [&](int id) { return available(id) >= copies * (int)std::count(ids.begin(), ids.end(), id); });
}

int updateGhosts() {
    void* cursor = fld<void*>(g_ed, ED_CURSOR);
    const int id = fld<int>(g_ed, ED_SELECTED_PART);
    if (fld<int>(g_ed, ED_TOOL) != TOOL_BRUSH || fld<int>(g_ed, ED_EXPANDED_TOOL) != -1 || !alive(cursor) || !go_active(cursor) ||
        fld<int>(g_ed, ED_CURSOR_PARENT_POINT) < 0) return 0;
    Vec3 pos;
    Quat rot;
    tr_getPos(transformOf(cursor), &pos);
    tr_getRot(transformOf(cursor), &rot);
    const Iso pose = isoOf(pos, rot);
    const PartShape* shape = id == kPasteTree ? nullptr : partShape(id);
    int count = 0, left = shape ? available(id) - 1 : 0;
    std::vector<Vec3> shown;
    bool conflict = false;
    for (const Iso& g : images()) {
        const Iso image = g * pose;
        if (shape) {
            Iso how;
            Place p;
            const Vec3 centre = image(shape->centre);
            const Vec3 middle = fld<Vec3>(shape->so, SO_BOUNDS);
            if (len(image(middle) - pose(middle)) < 0.6f || coincides(shape, id, image)) continue;
            if (left <= 0 || shape->fits(inverse(pose) * image) || findImage(shape, id, image, &how) >= 0) continue;
            if (std::any_of(shown.begin(), shown.end(), [&](Vec3 q) { return len(q - centre) < 0.05f; })) continue;
            if (!findPlace(shape, id, image, fld<int>(g_ed, ED_CURSOR_POINT), &p)) continue;
            if (collides(shape, p)) { conflict = true; continue; }
            shown.push_back(centre);
            left--;
        } else if (samePose(image, pose) || !groupAvailable(fld<void*>(g_ed, ED_PASTE_TREE), count + 2)) continue;
        showGhost(g_ghosts[count++], cursor, g);
    }
    if (conflict) showConflicts(g_ed, nullptr);
    return count;
}

// Parts that would be deleted together with the ones under the pointer.
std::vector<uint32_t> g_marked;

void clearMarks(void* ed) {
    for (uint32_t h : g_marked) {
        void* node = il2cpp_gchandle_get_target(h);
        if (node && alive(fld<void*>(node, NODE_GO))) resetMaterial(node, nullptr);
        il2cpp_gchandle_free(h);
    }
    g_marked.clear();
}

void markImages() {
    void* set = fld<void*>(g_ed, ED_DISCONNECTED);
    if (fld<int>(g_ed, ED_TOOL) != TOOL_BRUSH || !fld<int>(fld<void*>(g_ed, ED_HOVER_NODES), LIST_SIZE) || !set) return;
    void* conf = confObject();
    void* material = conf ? fld<void*>(conf, CONF_SELECT_MATERIAL) : nullptr;
    // A HashSet<Vehicle.Node>; its fields are only known by name.
    static FieldInfo *slots = il2cpp_class_get_field_from_name(il2cpp_object_get_class(set), "_slots"),
                     *last = il2cpp_class_get_field_from_name(il2cpp_object_get_class(set), "_lastIndex");
    if (!material || !slots || !last) return;
    struct Slot { int hash, next; void* value; };
    void* items = fld<void*>(set, (int)il2cpp_field_get_offset(slots));
    const int n = fld<int>(set, (int)il2cpp_field_get_offset(last));
    const std::vector<Iso> mirrors = images();
    for (int i = 0; i < n && i < arrLen(items); i++) {
        const Slot& s = arrAt<Slot>(items, i);
        if (s.hash < 0 || !s.value) continue;
        const Part p = readPart(s.value);
        for (auto& g : mirrors) {
            Iso how;
            int k = findImage(p.shape, p.id, g * p.pose, &how);
            if (k <= 0 || g_now[k].node == p.node) continue;
            setMaterial(g_now[k].node, material, nullptr);
            g_marked.push_back(il2cpp_gchandle_new(g_now[k].node, false));
        }
    }
}

}  // namespace

float mirrorPlane(int i) {
    static float middle[3];     // the first part, the CPU, is symmetric around these
    static bool known = false;
    if (!known) if (const PartShape* s = partShape(0)) {
        known = true;
        for (int k = 0; k < 3; k++) middle[k] = roundf(fld<float>(s->so, SO_BOUNDS + 4 * k) * 2) / 2;
    }
    return middle[i] + g_mirror.axis[i].offset * 0.5f;
}

Extent mirrorExtent() {
    static Extent e;
    if (g_before.empty()) return e;     // the last known one, while the settings are open
    e = {{0, 0, 0}, {0, 0, 0}};
    for (auto& p : g_before) if (p.shape) for (auto& a : p.shape->points) {
        Vec3 v = p.pose(a.at);
        e.lo = {fminf(e.lo.x, v.x), fminf(e.lo.y, v.y), fminf(e.lo.z, v.z)};
        e.hi = {fmaxf(e.hi.x, v.x), fmaxf(e.hi.y, v.y), fmaxf(e.hi.z, v.z)};
    }
    return e;
}

void mirrorMeasure(void* ed) {
    g_ed = ed;
    readVehicle();
    g_before = g_now;
    mirrorExtent();
    mirrorForget(false);
}

const char* mirrorNote() { return g_note; }

void mirrorForget(bool left) {
    if (left) g_waiting.clear();
    g_root = nullptr;
    g_before.clear();
    g_note[0] = 0;
    g_noteTime = 0;
    hideGhosts();
}

void mirrorBefore(void* ed) { if (!g_marked.empty()) clearMarks(ed); }

void mirrorEdit(void* ed, void* game) {
    void* root = fld<void*>(ed, ED_TREE);
    if (!g_mirror.any() || !root || fld<bool>(ed, ED_ANIMATING)) return mirrorForget(false);
    g_ed = ed;
    g_game = game;
    g_missing_ = g_blocked = 0;
    readVehicle();
    // Undo, redo and loading replace the whole tree, and with it both sides at once.
    if (root == g_root) repeatChanges();
    g_root = root;
    g_before = g_now;
    updateNote();
    hideGhosts(updateGhosts());
    markImages();
}

bool installMirrorEdit() {
    cGameObject = findClass("UnityEngine", "GameObject");
    cFilter = findClass("UnityEngine", "MeshFilter");
    cControl = findClass("", "Control");
    if (!cGameObject || !cFilter || !cControl || !installSymmetry()) { LOG("mirror: missing classes"); return false; }
    bool ok = true;
    ok &= bindMethod(attachedPose, "", "Vehicle", "GetAttachmentPositionAndRotation", 8);
    ok &= bindMethod(createNode, "", "Vehicle", "CreateNode", 7);
    ok &= bindMethod(instantiateNode, "", "VehicleEditor", "InstantiateNode", 6);
    ok &= bindMethod(findConflicts, "", "VehicleEditor", "AreAttachmentConflicts", 5);
    ok &= bindMethod(showConflicts, "", "VehicleEditor", "UpdateConflictNodeMaterials", 0);
    ok &= bindMethod(reconnectSafe, "", "VehicleEditor", "ReconnectSafeChildren", 2);
    ok &= bindMethod(refreshVehicle, "", "VehicleEditor", "RefreshVehicleData", 0);
    ok &= bindMethod(centreCamera, "", "VehicleEditorCamera", "UpdateCenter", 2);
    ok &= bindMethod(paintNode, "", "VehicleEditor", "SetNodeGOColorAndSurfId", 1);
    ok &= bindMethod(setMaterial, "", "VehicleEditor", "SetNodeGameObjectMaterial", 2);
    ok &= bindMethod(resetMaterial, "", "VehicleEditor", "SetNodeDefaultMaterial", 1);
    ok &= bindMethod(partsLeft, "", "PartsInventory", "GetPartAvailableCount", 1);
    ok &= bindMethod(usePart, "", "PartsInventory", "UsePart", 1);
    ok &= bindMethod(returnPart, "", "PartsInventory", "ReturnPart", 1);
    return ok;
}

#ifdef DEBUG_SERVER
// Test commands: every part kind can be attached in a random valid way and its images checked.
static uint32_t nextRandom() { static uint32_t s = 12345; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

void mirrorDebugAxis(int i, bool on, int offset) { g_mirror.axis[i] = {on, offset}; }

// Returns the new node or null; it is mirrored in the next frame.
void* mirrorDebugAdd(void* ed, void* game, int id, bool onlyOnce) {
    g_ed = ed, g_game = game;
    readVehicle();
    const PartShape* s = partShape(id);
    if (!s || s->points.empty()) return nullptr;
    for (int tries = 0; tries < 3000; tries++) {
        const WorldPoint w = g_points[nextRandom() % g_points.size()];
        if (!pointIsFree(w)) continue;
        Place p = {w.part, w.index, (int)(nextRandom() % s->points.size()), (int)(nextRandom() % 4) * 6, {}, {}, {}};
        attachedPose(g_now[w.part].node, w.index, p.ownPoint, p.angle, id, false, &p.pos, &p.rot, nullptr);
        if (collides(s, p)) continue;
        // Only places entirely on one side of every plane.
        const Iso pose = isoOf(p.pos, p.rot);
        const Vec3 mid = fld<Vec3>(s->so, SO_BOUNDS), ext = fld<Vec3>(s->so, SO_BOUNDS + 12);
        bool clear = true;
        for (int a = 0; a < 3; a++) {
            if (!g_mirror.axis[a].on || !onlyOnce) continue;
            const Vec3 c = pose(mid);
            const float reach = fabsf(pose.a[a][0]) * ext.x + fabsf(pose.a[a][1]) * ext.y + fabsf(pose.a[a][2]) * ext.z;
            clear &= fabsf((&c.x)[a] - mirrorPlane(a)) >= reach;
        }
        if (!clear) continue;
        void* parent = g_now[w.part].node;
        void* node = createNode(parent, w.index, p.ownPoint, p.angle, id, 0, nextRandom() % 8, nullptr);
        instantiateNode(node, parent, w.index, fld<void*>(ed, ED_MASTER), fld<void*>(ed, ED_CONFLICT_MASTER), 0, nullptr);
        phys_sync();
        finishChanges();
        return node;
    }
    return nullptr;
}

void* mirrorDebugPut(void* ed, void* game, void* parent, int parentPoint, int own, int angle, int id) {
    g_ed = ed, g_game = game;
    void* node = createNode(parent, parentPoint, own, angle, id, 0, 3, nullptr);
    instantiateNode(node, parent, parentPoint, fld<void*>(ed, ED_MASTER), fld<void*>(ed, ED_CONFLICT_MASTER), 0, nullptr);
    phys_sync();
    finishChanges();
    return node;
}

// part index, id, then for each image: the index of the counterpart (-1 none) and whether servo directions differ
void mirrorDebugCheck(void* ed, void (*out)(const char*, ...)) {
    g_ed = ed;
    readVehicle();
    for (size_t i = 0; i < g_now.size(); i++) {
        const Part& p = g_now[i];
        out("%d %p %d", (int)i, p.node, p.id);
        for (const Iso& g : images()) {
            Iso how;
            int k = findImage(p.shape, p.id, g * p.pose, &how);
            out(" %d:%.2f:%d", k, k < 0 ? 0 : shapeChange(p.shape, how), k >= 0 && p.shape->reverses(how));
        }
        out("\n");
    }
    out("note %s\n", g_note);
}
#endif
