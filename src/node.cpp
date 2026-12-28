#include "node.h"
#include "hook.h"
#include "uikit.h"
#include "newparts.h"
#include <initializer_list>

namespace {

Il2CppClass* g_nodeClass;
bool (*g_partSoFind)(int id, void** so, void* mi);

struct KindEntry { const char* name; PartKind kind; Il2CppClass* klass; };
KindEntry g_kinds[] = {
    {"ServoSO", KIND_SERVO, 0}, {"PistonSO", KIND_PISTON, 0}, {"WheelSO", KIND_WHEEL, 0}, {"RocketSO", KIND_ROCKET, 0},
    {"RCSSO", KIND_RCS, 0}, {"ElectroMagnetSO", KIND_MAGNET, 0}, {"GravitySuppressorSO", KIND_GRAVITY, 0},
    {"SwitchPartSO", KIND_SWITCH, 0}, {"DrillSO", KIND_HOLDABLE, 0}, {"MiningLaserSO", KIND_HOLDABLE, 0},
    {"HornSO", KIND_HOLDABLE, 0}, {"SphereDispenserSO", KIND_DISPENSER, 0}, {"GrapplingHookSO", KIND_HOOK, 0},
    {"InputRelaySO", KIND_LOGIC, 0}, {"AndGateSO", KIND_LOGIC, 0}, {"NotGateSO", KIND_LOGIC, 0}, {"SensorSO", KIND_LOGIC, 0},
};

}  // namespace

int g_nodeVanillaSize = 0;

bool nodeInit() {
    g_nodeClass = findClass("", "Vehicle.Node");
    if (!g_nodeClass) { LOG("missing class Vehicle.Node"); return false; }
    const int size = il2cpp_class_instance_size(g_nodeClass);
    g_nodeVanillaSize = (size + 7) & ~7;
    const int enlarged = g_nodeVanillaSize + (int)sizeof(NodeExt);
    bool ok = true;
    g_partSoFind = (decltype(g_partSoFind))methodPtr("", "PartSO", "Find", 2);
    for (KindEntry& k : g_kinds)
        if (!(k.klass = findClass("", k.name))) { LOG("missing class %s", k.name); ok = false; }
    if (!ok || !g_partSoFind) return false;

    // Locate Il2CppClass::instance_size by probing: it is the only 32-bit slot whose change is
    // reflected by il2cpp_class_instance_size().
    for (int off = 0x80; off < 0x140; off += 4) {
        int32_t& slot = fld<int32_t>(g_nodeClass, off);
        if (slot != size) continue;
        slot = enlarged;
        if (il2cpp_class_instance_size(g_nodeClass) == enlarged) {
            LOG("node storage enlarged to 0x%x (slot 0x%x)", enlarged, off);
            return true;
        }
        slot = size;
    }
    LOG("could not find instance_size slot");
    return false;
}

bool nodeIsTuned(void* node) {
    if (!node) return false;
    const NodeExt* e = ext(node);
    for (int i = 0; i < kMaxParams; i++)
        if (e->v[i]) return true;
    return false;
}

int nodeGet(void* node, PartKind kind, int id) {
    const ParamDef* d = findParam(kind, id);
    return d ? clampi(d->def + ext(node)->v[id], d->min, d->max) : 0;
}

void nodeSet(void* node, PartKind kind, int id, int value) {
    const ParamDef* d = findParam(kind, id);
    if (d) ext(node)->v[id] = (int16_t)(clampi(value, d->min, d->max) - d->def);
}

void nodeReset(void* node) { memset(ext(node)->v, 0, sizeof ext(node)->v); }

PartKind kindOfSO(void* so) {
    if (!so) return KIND_NONE;
    const int added = newPartIndex(so);
    if (added >= 0) return newPartKind(added);
    Il2CppClass* c = il2cpp_object_get_class(so);
    for (const KindEntry& k : g_kinds)
        if (k.klass == c) return k.kind;
    return KIND_NONE;
}

void* nodePartSO(void* node) {
    void* so = nullptr;
    return node && g_partSoFind(fld<int>(node, NODE_PART_ID), &so, nullptr) ? so : nullptr;
}

PartKind nodeKind(void* node) { return kindOfSO(nodePartSO(node)); }

// ---------------------------------------------------------------------------------------------
// Copying and storing settings
//
// Stored form: magic, payload length, then for every tuned node (in pre-order):
//   u16 node index, u8 count, count * { u8 parameter id, i16 value - default }
// It is appended after the original vehicle data, where the unmodified game ignores it.
// The unmodified game rejects vehicles with unknown parts, so new parts are written as horns and marked
// by an additional entry (kPartMark).

namespace {

const uint32_t kMagic = 0x31545450;  // "PTT1"

template <typename F> void walk(void* node, int& index, F&& f) {
    if (!node) return;
    f(node, index++);
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) walk(arrAt<void*>(ch, i), index, f);
}

}  // namespace

void copySettingsTree(void* from, void* to) {
    if (from && to && isNewPart(from)) makeNewPart(to, fld<int>(from, NODE_PART_ID) - kFirstNewId);
    if (!from || !to || fld<int>(from, NODE_PART_ID) != fld<int>(to, NODE_PART_ID)) return;
    memcpy(ext(to)->v, ext(from)->v, sizeof ext(to)->v);
    void *a = fld<void*>(from, NODE_CHILDREN), *b = fld<void*>(to, NODE_CHILDREN);
    int n = arrLen(a) < arrLen(b) ? arrLen(a) : arrLen(b);
    for (int i = 0; i < n; i++) copySettingsTree(arrAt<void*>(a, i), arrAt<void*>(b, i));
}

int treeToBytes(void* root, uint8_t* out, int cap) {
    int pos = 8, index = 0;
    bool overflow = false;
    walk(root, index, [&](void* node, int i) {
        if (!nodeIsTuned(node) && !isNewPart(node)) return;
        int16_t v[kMaxParams];
        memcpy(v, ext(node)->v, sizeof v);
        v[kPartMark] = (int16_t)(isNewPart(node) ? fld<int>(node, NODE_PART_ID) - kFirstNewId + 1 : 0);
        if (i > 0xFFFF || pos + 3 + 3 * kMaxParams > cap) { overflow = true; return; }
        uint16_t idx = (uint16_t)i;
        memcpy(out + pos, &idx, 2);
        uint8_t* count = out + pos + 2;
        *count = 0;
        pos += 3;
        for (int k = 0; k < kMaxParams; k++) {
            if (!v[k]) continue;
            out[pos] = (uint8_t)k;
            memcpy(out + pos + 1, &v[k], 2);
            pos += 3;
            ++*count;
        }
    });
    if (overflow) LOG("too many tuned parts, some settings were not stored");
    if (pos == 8) return 0;
    uint32_t len = (uint32_t)(pos - 8);
    memcpy(out, &kMagic, 4);
    memcpy(out + 4, &len, 4);
    return pos;
}

bool treeFromBytes(void* root, const uint8_t* d, int size) {
    uint32_t magic, len;
    if (size < 8) return false;
    memcpy(&magic, d, 4);
    memcpy(&len, d + 4, 4);
    if (magic != kMagic || len > (uint32_t)size - 8) return false;
    int pos = 8, end = 8 + (int)len, index = 0, next = -1, count = 0;
    auto readHeader = [&] {
        next = -1;
        if (pos + 3 > end) return;
        uint16_t idx;
        memcpy(&idx, d + pos, 2);
        count = d[pos + 2];
        pos += 3;
        if (pos + 3 * count <= end) next = idx;
    };
    readHeader();
    walk(root, index, [&](void* node, int i) {
        if (i != next) return;
        for (int k = 0; k < count; k++) {
            int16_t raw;
            memcpy(&raw, d + pos + 3 * k + 1, 2);
            if (d[pos + 3 * k] == kPartMark) makeNewPart(node, raw - 1);
        }
        PartKind kind = nodeKind(node);
        for (int k = 0; k < count; k++, pos += 3) {
            int16_t raw;
            memcpy(&raw, d + pos + 1, 2);
            const ParamDef* def = d[pos] < kMaxParams ? findParam(kind, d[pos]) : nullptr;
            if (def) nodeSet(node, kind, def->id, def->def + raw);
        }
        readHeader();
    });
    return true;
}

namespace {


uint8_t g_scratch[1 << 18];
void (*g_writeByte)(void* buf, uint8_t v, void* mi);

void appendTrailer(void* buf, void* root) {
    int n = treeToBytes(root, g_scratch, sizeof g_scratch);
    for (int i = 0; i < n; i++) g_writeByte(buf, g_scratch[i], nullptr);
}

int g_namedSave = 0;     // inside a function that writes "tree, name"
int g_base64 = 0;        // inside ToBase64, which writes only the tree
int g_writeDepth = 0;
void* g_pendingBuf = nullptr;
void* g_pendingRoot = nullptr;

void (*o_WriteNodeBinary)(void*, void*, void*);
void h_WriteNodeBinary(void* node, void* buf, void* mi) {
    bool added = isNewPart(node);
    int id = fld<int>(node, NODE_PART_ID);
    if (added) fld<int>(node, NODE_PART_ID) = kHornId;
    g_writeDepth++;
    o_WriteNodeBinary(node, buf, mi);
    if (added) fld<int>(node, NODE_PART_ID) = id;
    if (--g_writeDepth) return;
    if (g_base64) appendTrailer(buf, node);
    else if (g_namedSave) { g_pendingBuf = buf; g_pendingRoot = node; }
}

void (*o_WriteString)(void*, void*, void*);
void h_WriteString(void* buf, void* str, void* mi) {
    o_WriteString(buf, str, mi);
    if (!g_pendingBuf || buf != g_pendingBuf) return;
    g_pendingBuf = nullptr;
    appendTrailer(buf, g_pendingRoot);
}

// Unnamed vehicles: no string follows the tree, so the settings are added at the end.
void flushPending() {
    if (!g_pendingBuf) return;
    void* buf = g_pendingBuf;
    g_pendingBuf = nullptr;
    appendTrailer(buf, g_pendingRoot);
}

void (*o_WriteVehiclePNG)(void*, int, void*, void*, void*);
void h_WriteVehiclePNG(void* ed, int slot, void* info, void* tex, void* mi) {
    if (g_namedSave) flushPending();
    o_WriteVehiclePNG(ed, slot, info, tex, mi);
}

#define SCOPED(flag, call) do { flag++; g_writeDepth = 0; g_pendingBuf = nullptr; call; flag--; g_pendingBuf = nullptr; } while (0)

void (*o_WriteVehicleSave)(void*, void*, void*, void*);
void h_WriteVehicleSave(void* a, void* b, void* c, void* mi) { SCOPED(g_namedSave, o_WriteVehicleSave(a, b, c, mi); flushPending()); }
void (*o_SaveVehicleToSlot)(void*, int, void*);
void h_SaveVehicleToSlot(void* ed, int slot, void* mi) { SCOPED(g_namedSave, o_SaveVehicleToSlot(ed, slot, mi)); }
void (*o_ResaveVehicle)(void*, int, void*);
void h_ResaveVehicle(void* ed, int slot, void* mi) { SCOPED(g_namedSave, o_ResaveVehicle(ed, slot, mi)); }
void* (*o_ToBase64)(void*, void*);
void* h_ToBase64(void* node, void* mi) {
    void* r;
    SCOPED(g_base64, r = o_ToBase64(node, mi));
    return r;
}

void* (*o_ReadSavedVehicle)(void*, void**, void*);
void* h_ReadSavedVehicle(void* buf, void** name, void* mi) {
    void* root = o_ReadSavedVehicle(buf, name, mi);
    void* bytes = fld<void*>(buf, BUF_BYTES);
    int len = fld<int>(buf, BUF_LEN), pos = fld<int>(buf, BUF_POS);
    if (len > arrLen(bytes)) len = arrLen(bytes);
    // Without a name the original already consumed our magic number.
    for (int p : {pos, pos - 4})
        if (root && p >= 0 && p <= len && treeFromBytes(root, &arrAt<uint8_t>(bytes, 0) + p, len - p)) break;
    return root;
}

void* (*o_Copy)(void*, void*);
void* h_Copy(void* node, void* mi) {
    void* r = o_Copy(node, mi);
    copySettingsTree(node, r);
    return r;
}

void* (*o_CloneNoChildren)(void*, void*);
void* h_CloneNoChildren(void* node, void* mi) {
    void* r = o_CloneNoChildren(node, mi);
    if (r) memcpy(ext(r)->v, ext(node)->v, sizeof ext(r)->v);
    return r;
}

// The undo history serialises nodes with a formatter that knows nothing about the extra data,
// so settings are kept in a side table keyed by the history stream.
struct Snapshot { void* stream; uint8_t* data; int len; };
Snapshot g_snapshots[512];
int g_nextSnapshot = 0;

void* undoStream(void* ed, int index) {
    void* list = fld<void*>(ed, ED_UNDO);
    if (!list || index < 0 || index >= fld<int>(list, LIST_SIZE)) return nullptr;
    return arrAt<void*>(fld<void*>(list, LIST_ITEMS), index);
}

void saveSnapshot(void* stream, const uint8_t* data, int len) {
    if (!stream) return;
    Snapshot* s = nullptr;
    for (Snapshot& x : g_snapshots) if (x.stream == stream) s = &x;
    if (!s) { s = &g_snapshots[g_nextSnapshot]; g_nextSnapshot = (g_nextSnapshot + 1) % 512; }
    free(s->data);
    *s = {stream, nullptr, len};
    if (len) { s->data = (uint8_t*)malloc(len); memcpy(s->data, data, len); }
}

void applySnapshot(void* stream, void* root) {
    for (Snapshot& s : g_snapshots)
        if (stream && s.stream == stream && s.len) treeFromBytes(root, s.data, s.len);
}

void (*o_PushUndoStack)(void*, void*);
void h_PushUndoStack(void* ed, void* mi) {
    int n = treeToBytes(fld<void*>(ed, ED_TREE), g_scratch, sizeof g_scratch);
    o_PushUndoStack(ed, mi);
    saveSnapshot(undoStream(ed, fld<int>(ed, ED_UNDO_POS) - 1), g_scratch, n);
}

// Undo and redo swap the current state with one history slot.
void swapHistory(void* ed, int slot, void (*orig)(void*, void*, void*), void* g, void* mi) {
    void* target = undoStream(ed, slot);
    static uint8_t current[1 << 18];
    int n = treeToBytes(fld<void*>(ed, ED_TREE), current, sizeof current);
    void* before = fld<void*>(ed, ED_TREE);
    orig(ed, g, mi);
    void* after = fld<void*>(ed, ED_TREE);
    if (after == before) return;
    applySnapshot(target, after);
    saveSnapshot(undoStream(ed, slot), current, n);
}

void (*o_Undo)(void*, void*, void*);
void h_Undo(void* ed, void* g, void* mi) { swapHistory(ed, fld<int>(ed, ED_UNDO_POS) - 1, o_Undo, g, mi); }
void (*o_Redo)(void*, void*, void*);
void h_Redo(void* ed, void* g, void* mi) { swapHistory(ed, fld<int>(ed, ED_UNDO_POS), o_Redo, g, mi); }

}  // namespace

void installSerializationHooks() {
    g_writeByte = (decltype(g_writeByte))methodPtr("", "MemBuf", "WriteByte", 1);
#define HOOK(cls, name, argc) \
    if (!installHook(methodPtr("", cls, #name, argc), (void*)h_##name, (void**)&o_##name)) g_missing++;
    HOOK("Vehicle.Node", WriteNodeBinary, 1)
    HOOK("Vehicle.Node", WriteVehicleSave, 2)
    HOOK("Vehicle.Node", ToBase64, 0)
    HOOK("Vehicle.Node", ReadSavedVehicle, 2)
    HOOK("Vehicle.Node", Copy, 0)
    HOOK("Vehicle.Node", CloneNoChildren, 0)
    HOOK("MemBuf", WriteString, 1)
    HOOK("VehicleEditor", SaveVehicleToSlot, 1)
    HOOK("VehicleEditor", ResaveVehicle, 1)
    HOOK("VehicleEditor", WriteVehiclePNG, 3)
    HOOK("VehicleEditor", PushUndoStack, 0)
    HOOK("VehicleEditor", Undo, 1)
    HOOK("VehicleEditor", Redo, 1)
#undef HOOK
}
