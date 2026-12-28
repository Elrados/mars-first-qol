// New vehicle parts: registers them in the game and holds what they have in common.
#include "newparts.h"
#include "hook.h"
#include "lamps.h"
#include "speedometer.h"
#include "uikit.h"

using namespace unity;

namespace {

struct PartDef {
    const char *title, *info;               // English, see i18n.h
    const char *actionTerm, *action;        // name of the key binding
    int key;                                // default key: 1 = A ... 26 = Z
    PartKind kind;
    int tiltParam;
    int cost;
    float mass;
    float pivot;                            // z of the tilt axis
    Vec3 boxCenter, boxSize;
};

const PartDef kParts[kNewPartCount] = {
    {"Small Headlight", "Compact, medium beam", "Actions/PTLight", "Light on / off", 12, KIND_LIGHT, LT_TILT,
     90, 0.3f, -0.07f, {0, 0, -0.1f}, {0.8f, 0.6f, 0.62f}},
    {"Large Headlight", "Narrow beam, long range", "Actions/PTLight", "Light on / off", 12, KIND_LIGHT, LT_TILT,
     240, 0.8f, -0.6f, {0, 0, -0.48f}, {1.55f, 1.15f, 1.3f}},
    {"Floodlight", "Wide beam, short range", "Actions/PTLight", "Light on / off", 12, KIND_LIGHT, LT_TILT,
     320, 1.0f, -0.42f, {0, 0, -0.2f}, {2.3f, 0.95f, 0.95f}},
    {"Speedometer", "Shows the speed of the vehicle", "Actions/PTSpeedometer", "Speedometer on / off", 20, KIND_GAUGE, SM_TILT,
     60, 0.3f, -0.76f, {0, 0, -0.34f}, {2.3f, 1.8f, 1.24f}},
};

struct Classes { Il2CppClass *mesh, *material, *texture, *go, *filter, *renderer, *box, *sphere, *vec3, *vec2, *int32, *byte, *object, *interpolate; } c;

void (*o_Setup)(void*, void*);
void* (*o_CreateNode)(void*, int, int, int, int, int, int, void*);
bool (*isPartUnlocked)(void*, int, void*);
void (*unlockPart)(void*, int, void*);
void (*initLanguages)(void*);
void (*interpolate)(void*, void*);

void* g_so[kNewPartCount];          // kept alive by handles
int g_color, g_radius, g_length;    // shader properties

void setRef(void* obj, int off, void* v) { il2cpp_gc_wbarrier_set_field(obj, (void**)((char*)obj + off), v); }

}  // namespace

void keepForever(void* o) { il2cpp_gchandle_new(o, false); }
void setItem(void* arr, int i, void* v) { setRef(arr, 0x20 + 8 * i, v); }
void* newKeepArray(int n) { return il2cpp_array_new(c.object, n); }

// --- building engine objects -------------------------------------------------------------------------

void* newMesh(const Vertex* v, int nv, const int* idx, int ni) {
    void* m = il2cpp_object_new(c.mesh);
    mesh_create(m);
    void *pos = il2cpp_array_new(c.vec3, nv), *nrm = il2cpp_array_new(c.vec3, nv), *uv = il2cpp_array_new(c.vec2, nv), *tri = il2cpp_array_new(c.int32, ni);
    for (int i = 0; i < nv; i++) { arrAt<Vec3>(pos, i) = v[i].p; arrAt<Vec3>(nrm, i) = v[i].n; arrAt<Vec2>(uv, i) = v[i].uv; }
    memcpy(&arrAt<int>(tri, 0), idx, sizeof(int) * ni);
    mesh_channel(m, 0, 0, 3, pos, nv, 0, nv, 0);
    mesh_channel(m, 1, 0, 3, nrm, nv, 0, nv, 0);
    mesh_channel(m, 4, 0, 2, uv, nv, 0, nv, 0);
    mesh_indices(m, 0, 0, 1, tri, 0, ni, true, 0);
    return m;
}

void* newChild(const char* name, void* parentGo, void* mesh, void* material, int layer) {
    void* go = il2cpp_object_new(c.go);
    go_create(go, il2cpp_string_new(name));
    if (parentGo) tr_setParent(go_transform(go), go_transform(parentGo), false);
    go_setLayer(go, layer);
    if (!mesh) return go;
    auto add = [&](Il2CppClass* k) { return go_addComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(k))); };
    mf_setMesh(add(c.filter), mesh);
    void* r = add(c.renderer);
    rend_setMaterial(r, material);
    return go;
}

namespace {
void* partMesh(const PartMesh& m, float shiftZ) {
    static Vertex v[2048];
    static int idx[8192];
    for (int i = 0; i < m.vertices; i++)
        v[i] = {{m.v[3 * i] / 1e4f, m.v[3 * i + 1] / 1e4f, m.v[3 * i + 2] / 1e4f + shiftZ},
                {m.n[3 * i] / 127.f, m.n[3 * i + 1] / 127.f, m.n[3 * i + 2] / 127.f}, {(float)m.uv[2 * i], (float)m.uv[2 * i + 1]}};
    for (int i = 0; i < m.indices; i++) idx[i] = m.i[i];
    return newMesh(v, m.vertices, idx, m.indices);
}
}  // namespace

void* glowMesh(int part, int piece, int palette, bool (*accept)(Vec3)) {
    const PartMesh& m = kPartMeshes[part][piece];
    static Vertex v[4096];
    static int idx[4096];
    int n = 0;
    for (int i = 0; i + 2 < m.indices && n + 3 <= 4096; i += 3) {
        if (m.uv[2 * m.i[i]] != palette) continue;
        Vec3 mid = {};
        for (int k = 0; k < 3; k++) {
            int j = m.i[i + k];
            Vec3 at = {m.v[3 * j] / 1e4f, m.v[3 * j + 1] / 1e4f, m.v[3 * j + 2] / 1e4f - kParts[part].pivot};
            Vec3 nr = {m.n[3 * j] / 127.f, m.n[3 * j + 1] / 127.f, m.n[3 * j + 2] / 127.f};
            v[n + k] = {at + nr * 0.004f, nr, {0, 0}};
            mid = mid + at * (1 / 3.f);
        }
        if (accept && !accept(mid)) continue;
        for (int k = 0; k < 3; k++, n++) idx[n] = n;
    }
    return newMesh(v, n, idx, n);
}

void* newMaterial(void* shader) {
    void* m = il2cpp_object_new(c.material);
    mat_create(m, shader);
    mat_setFloat(m, g_radius, 1);  // the shaders scale their mesh by these two
    mat_setFloat(m, g_length, 1);
    return m;
}

void* findShader(const char* name) {
    void* s = shader_find(il2cpp_string_new(name));
    if (s) keepForever(s);
    else LOG("new parts: shader %s not found", name);
    return s;
}

void* newUnlit() {
    static void* shader = findShader("Shapes/Cone Opaque");
    void* m = newMaterial(shader);
    mat_setQueue(m, kGlowQueue);
    return m;
}

void setColor(void* material, const Color& color) { mat_setColor(material, g_color, &color); }

// The game treats children with a "-" in front of their name as unpaintable and may add that mark itself.
void* childNamed(void* go, const char* name) {
    void* t = go ? go_transform(go) : nullptr;
    for (int i = 0, n = t ? tr_count(t) : 0; i < n; i++) {
        char s[64];
        void* child = tr_child(t, i);
        utf8(obj_name(child), s, sizeof s);
        if (!strcmp(s + (*s == '-'), name)) return comp_go(child);
    }
    return nullptr;
}

void* rendererOf(void* go) { return componentOf(go, c.renderer); }

namespace {

void* newPrefab(int index, void* holder, void* hornPrefab) {
    const PartDef& d = kParts[index];
    void* go = obj_clone(hornPrefab, go_transform(holder), false);
    char name[32];
    snprintf(name, sizeof name, "PTLamp%d", index);
    obj_setName(go, il2cpp_string_new(name));
    void* material = rend_material(rendererOf(go));
    mf_setMesh(componentOf(go, c.filter), partMesh(kPartMeshes[index][PIECE_BASE], 0));
    int layer = go_getLayer(go);
    void* box = componentOf(go, c.box);
    box_setCenter(box, &d.boxCenter);
    box_setSize(box, &d.boxSize);
    void* ball = componentOf(go, c.sphere);
    const Vec3 mount = {0, 0, 0.15f};
    sphere_setCenter(ball, &mount);
    sphere_setRadius(ball, 0.35f);

    void* head = newChild("Head", go, partMesh(kPartMeshes[index][PIECE_HEAD], -d.pivot), material, layer);
    const Vec3 pivot = {0, 0, d.pivot};
    tr_setPos(go_transform(head), &pivot);
    if (kPartMeshes[index][PIECE_NEEDLE].vertices)
        restNeedle(newChild("Needle", head, partMesh(kPartMeshes[index][PIECE_NEEDLE], -d.pivot), material, layer));
    return go;
}

void* newIcon(const PartIcon& icon) {
    void* tex = il2cpp_object_new(c.texture);
    if (!tex_create(tex, 2, 2, 1, 8 /* R8G8B8A8_UNorm */, 0, 0, nullptr, nullptr)) return nullptr;
    void* bytes = il2cpp_array_new(c.byte, icon.size);
    memcpy(&arrAt<uint8_t>(bytes, 0), icon.png, icon.size);
    return tex_load(tex, bytes, false) ? tex : nullptr;
}

// --- registration ---------------------------------------------------------------------------------------

void* partById(void* parts, int id) {
    for (int i = 0; i < arrLen(parts); i++) {
        void* so = arrAt<void*>(parts, i);
        if (so && fld<int>(so, SO_ID) == id) return so;
    }
    return nullptr;
}

bool createParts(void* parts) {
    void *plain = partById(parts, 90), *horn = partById(parts, kHornId);
    if (!plain || !horn) { LOG("new parts: template parts not found"); return false; }
    void* hornActions = fld<void*>(horn, SO_ACTIONS);
    if (arrLen(hornActions) != 1 || arrLen(fld<void*>(plain, SO_ATTACHMENTS)) != 1) { LOG("new parts: template parts have changed"); return false; }
    void* holder = newChild("QoL Prefabs", nullptr, nullptr, nullptr, 0);
    go_setActive(holder, false);
    obj_dontDestroy(holder);
    keepForever(holder);
    for (int i = 0; i < kNewPartCount; i++) {
        const PartDef& d = kParts[i];
        void* so = obj_cloneSingle(plain);
        obj_setHideFlags(so, 32 /* DontUnloadUnusedAsset */);
        keepForever(so);
        char name[64];
        snprintf(name, sizeof name, "PTLamp%d", i);
        fld<int>(so, SO_ID) = kFirstNewId + i;
        setRef(so, SO_TITLE, il2cpp_string_new(name));
        snprintf(name, sizeof name, "Parts/PTLamp%dDescription", i);
        setRef(so, SO_DESCRIPTION, il2cpp_string_new(name));
        fld<int>(so, SO_COST) = d.cost;
        fld<float>(so, SO_MASS) = d.mass;
        fld<float>(so, SO_ICON_ANGLE) = 0;
        fld<float>(so, SO_ICON_ANGLE_Y) = 180;
        void* source = arrAt<void*>(hornActions, 0);
        void* action = il2cpp_object_new(il2cpp_object_get_class(source));
        memcpy((char*)action + 0x10, (char*)source + 0x10, il2cpp_class_instance_size(il2cpp_object_get_class(source)) - 0x10);
        void* actions = il2cpp_array_new(il2cpp_object_get_class(source), 1);
        setItem(actions, 0, action);
        setRef(so, SO_ACTIONS, actions);
        setRef(so, SO_PREFAB, newPrefab(i, holder, fld<void*>(horn, SO_PREFAB)));
        void* icon = newIcon(kPartIcons[i]);
        if (icon) { obj_setHideFlags(icon, 32); setRef(so, SO_ICON, icon); }
        g_so[i] = so;
    }
    return true;
}

// Adds the parts to the part list and to the "Misc" section of the editor.
bool addParts(void* list) {
    void* parts = fld<void*>(list, LIST_PARTS);
    if (partById(parts, kFirstNewId)) return true;
    if (!alive(g_so[0]) && !createParts(parts)) return false;
    int n = arrLen(parts);
    Il2CppClass* element = il2cpp_class_get_element_class(il2cpp_object_get_class(parts));
    void* more = il2cpp_array_new(element, n + kNewPartCount);
    for (int i = 0; i < n + kNewPartCount; i++) setItem(more, i, i < n ? arrAt<void*>(parts, i) : g_so[i - n]);
    setRef(list, LIST_PARTS, more);

    Il2CppClass* order = findClass("", "PartOrder");
    il2cpp_runtime_class_init(order);
    FieldInfo* f = il2cpp_class_get_field_from_name(order, "ids");
    void* ids = nullptr;
    il2cpp_field_static_get_value(f, &ids);
    int m = arrLen(ids), at = m;
    for (int i = 0; i < m; i++) {
        if (isNewId(arrAt<int>(ids, i))) return true;
        if (arrAt<int>(ids, i) == 76) at = i + 1;  // behind the radio
    }
    void* out = il2cpp_array_new(c.int32, m + kNewPartCount);
    for (int i = 0; i < m + kNewPartCount; i++)
        arrAt<int>(out, i) = i < at ? arrAt<int>(ids, i) : i < at + kNewPartCount ? kFirstNewId + i - at : arrAt<int>(ids, i - kNewPartCount);
    il2cpp_field_static_set_value(f, out);
    return true;
}

// --- texts ------------------------------------------------------------------------------------------------

struct Texts { void* (*addTerm)(void*, void*, void*); FieldInfo* sources; int languages, code, texts; } t;

void addText(const char* term, const char* en) {
    void* list = nullptr;
    il2cpp_field_static_get_value(t.sources, &list);
    if (!list || !fld<int>(list, LIST_SIZE)) return;
    void* source = arrAt<void*>(fld<void*>(list, LIST_ITEMS), 0);
    void* data = t.addTerm(source, il2cpp_string_new(term), nullptr);
    void *texts = data ? fld<void*>(data, t.texts) : nullptr, *langs = fld<void*>(source, t.languages);
    for (int i = 0; i < arrLen(texts); i++) {
        char code[16] = "";
        if (langs && i < fld<int>(langs, LIST_SIZE)) utf8(fld<void*>(arrAt<void*>(fld<void*>(langs, LIST_ITEMS), i), t.code), code, sizeof code);
        setItem(texts, i, il2cpp_string_new(trIn(en, code)));
    }
}

void addTexts() {
    initLanguages(nullptr);
    char term[64];
    for (int i = 0; i < kNewPartCount; i++) {
        const PartDef& d = kParts[i];
        addText(d.actionTerm, d.action);
        snprintf(term, sizeof term, "Parts/PTLamp%dDescription", i);
        addText(term, d.info);
        snprintf(term, sizeof term, "Parts/PTLamp%d", i);
        addText(term, d.title);
    }
}

void nameActions() {
    for (int i = 0; i < kNewPartCount; i++) {
        void* action = arrAt<void*>(fld<void*>(g_so[i], SO_ACTIONS), 0);
        setRef(action, ACT_TERM, il2cpp_string_new(kParts[i].actionTerm));
        setRef(action, ACT_TEXT, il2cpp_string_new(tr(kParts[i].action)));
    }
}

void h_Setup(void* list, void* mi) {
    bool ok = addParts(list);
    if (ok) addTexts();
    o_Setup(list, mi);
    if (ok) nameActions();
    LOG("new parts: %s", ok ? "ready" : "not available");
}

// New parts start with their own key, because the borrowed action would share the key of the horn.
void* h_CreateNode(void* parent, int childIndex, int attachment, int angle, int partId, int group, int color, void* mi) {
    void* node = o_CreateNode(parent, childIndex, attachment, angle, partId, group, color, mi);
    if (isNewPart(node)) {
        void* keys = fld<void*>(node, NODE_BINDINGS);
        if (arrLen(keys) && !arrAt<int64_t>(keys, 0)) arrAt<int>(keys, 0) = kParts[fld<int>(node, NODE_PART_ID) - kFirstNewId].key;
    }
    return node;
}

}  // namespace

// --- driving --------------------------------------------------------------------------------------------

void* tiltHead(void* node, void* go) {
    void* head = alive(go) ? childNamed(go, "Head") : nullptr;
    if (!head) return nullptr;
    const PartDef& d = kParts[fld<int>(node, NODE_PART_ID) - kFirstNewId];
    float a = nodeGet(node, d.kind, d.tiltParam) * 3.14159265f / 360;
    const Quat q = {sinf(a), 0, 0, cosf(a)};
    tr_setRot(go_transform(head), &q);
    return head;
}

void* drivenVehicle(void* game) {
    void* player = fld<void*>(game, GAME_PLAYER);
    return player ? fld<void*>(player, PLAYER_VEHICLE) : nullptr;
}

void* drawnPose(void* go) { return componentOf(go, c.interpolate); }

void followDrawn(void* go, void* pose) {
    if (!alive(go) || !alive(pose)) return;
    interpolate(pose, nullptr);
    void* t = go_transform(go);
    tr_setWorldPos(t, &fld<Vec3>(pose, INTERP_POS));
    tr_setWorldRot(t, &fld<Quat>(pose, INTERP_ROT));
}

#ifdef DEBUG_SERVER
void debugForceInput(void* part);
#endif

Runtime& readKey(void* node, void* part, bool startOn, bool* pressed) {
    Runtime& r = ext(node)->rt;
    if (r.part != part) {
        memset(&r, 0, sizeof r);
        r.part = part;
        r.on = startOn;
    }
#ifdef DEBUG_SERVER
    debugForceInput(part);
#endif
    // The game collects key states until the part has used them, which a plain part never does.
    uint32_t &keys = fld<uint32_t>(part, PART_INPUT), &signals = fld<uint32_t>(part, PART_VIRTUAL_INPUT);
    bool now = (keys & 15) > 7 || (signals & 15) > 7;
    *pressed = now && !r.wasDown;
    keys = signals = 0;
    r.wasDown = now;
    return r;
}

// --- interface ------------------------------------------------------------------------------------------

int newPartIndex(void* so) {
    for (int i = 0; i < kNewPartCount; i++) if (so && so == g_so[i]) return i;
    return -1;
}

PartKind newPartKind(int index) { return kParts[index].kind; }

void makeNewPart(void* node, int index) {
    if (index < 0 || index >= kNewPartCount || !g_so[index] || isNewPart(node)) return;
    fld<int>(node, NODE_PART_ID) = kFirstNewId + index;
    void* old = fld<void*>(node, NODE_CHILDREN);
    if (arrLen(old) > 1) {  // the horn has a second attachment point
        void* one = il2cpp_array_new(il2cpp_class_get_element_class(il2cpp_object_get_class(old)), 1);
        setItem(one, 0, arrAt<void*>(old, 0));
        setRef(node, NODE_CHILDREN, one);
    }
    if (fld<void*>(node, NODE_ATTACHMENTS)) setRef(node, NODE_ATTACHMENTS, fld<void*>(g_so[index], SO_ATTACHMENTS));
}

void newPartsUpdate(void* game) {
    if (!g_so[0] || !fld<void*>(game, GAME_PLAYER)) return;

    // All new parts are available from the start.
    static int tick = 0;
    void* inventory = fld<void*>(game, GAME_INVENTORY);
    if (inventory && !(tick++ % 30))
        for (int i = 0; i < kNewPartCount; i++)
            if (!isPartUnlocked(inventory, kFirstNewId + i, nullptr)) unlockPart(inventory, kFirstNewId + i, nullptr);

    void* editor = fld<void*>(game, GAME_EDITOR);
    if (editor) eachNode(fld<void*>(editor, ED_TREE), [](void* node) { if (isNewPart(node)) tiltHead(node, fld<void*>(node, NODE_GO)); });
    lampsUpdate(game);
    speedometersUpdate(game);
}

bool installNewParts() {
    c = {findClass("UnityEngine", "Mesh"), findClass("UnityEngine", "Material"), findClass("UnityEngine", "Texture2D"), findClass("UnityEngine", "GameObject"),
         findClass("UnityEngine", "MeshFilter"), findClass("UnityEngine", "MeshRenderer"), findClass("UnityEngine", "BoxCollider"),
         findClass("UnityEngine", "SphereCollider"), findClass("UnityEngine", "Vector3"), findClass("UnityEngine", "Vector2"),
         findClass("System", "Int32"), findClass("System", "Byte"), findClass("UnityEngine", "Object"), findClass("", "InterpolateBehaviour")};
    for (size_t i = 0; i < sizeof c / sizeof(void*); i++) if (!((void**)&c)[i]) { LOG("new parts: missing engine class %d", (int)i); return false; }

    Il2CppClass *source = findClass("I2.Loc", "LanguageSourceData"), *language = findClass("I2.Loc", "LanguageData"),
                *term = findClass("I2.Loc", "TermData"), *manager = findClass("I2.Loc", "LocalizationManager");
    auto offset = [](Il2CppClass* k, const char* name) {
        FieldInfo* f = k ? il2cpp_class_get_field_from_name(k, name) : nullptr;
        if (!f) { LOG("new parts: missing field %s", name); g_missing++; }
        return f ? (int)il2cpp_field_get_offset(f) : 0;
    };
    t.sources = manager ? il2cpp_class_get_field_from_name(manager, "Sources") : nullptr;
    t.languages = offset(source, "mLanguages");
    t.code = offset(language, "Code");
    t.texts = offset(term, "Languages");
    bool ok = t.sources && bindMethod(t.addTerm, "I2.Loc", "LanguageSourceData", "AddTerm", 1);
    ok &= bindMethod(initLanguages, "I2.Loc", "LocalizationManager", "InitializeIfNeeded", 0);
    ok &= bindMethod(isPartUnlocked, "", "PartsInventory", "IsPartUnlocked", 1);
    ok &= bindMethod(unlockPart, "", "PartsInventory", "UnlockPart", 1);
    ok &= bindMethod(interpolate, "", "InterpolateBehaviour", "UpdateInterpPosRot", 0);
    ok &= installSpeedometer();
    if (!ok) return false;

    auto id = [](const char* name) { return shader_id(il2cpp_string_new(name)); };
    g_color = id("_Color"); g_radius = id("_Radius"); g_length = id("_Length");

    if (!installHook(methodPtr("", "PartSO", "Setup", 1), (void*)h_Setup, (void**)&o_Setup)) return false;
    return installHook(methodPtr("", "Vehicle", "CreateNode", 7), (void*)h_CreateNode, (void**)&o_CreateNode);
}
