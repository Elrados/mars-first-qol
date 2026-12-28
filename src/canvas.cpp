#include "canvas.h"
#include <initializer_list>

using namespace unity;

namespace {
enum { LAYER_UI = 5 };
struct { Il2CppClass *vec3, *color, *int32, *mesh, *material, *go, *filter, *renderer, *conf; } c;
void (*textAlign)(void*, int, void*);
void (*textWrap)(void*, bool, void*);
float (*textWidth)(void*, void*);
float (*textHeight)(void*, void*);
}  // namespace

bool Canvas::create(void* uiRoot, const char* name, int vertices) {
    void* shader = shader_find(il2cpp_string_new("Sprites/Default"));
    void* source = findChild(uiRoot, "ControlGroupOverlay/InputPrompts/PartInputPrompt/Text");
    if (!shader || !source) { LOG("%s: %s not found", name, shader ? "text" : "shader"); return false; }
    auto type = [](Il2CppClass* k) { return il2cpp_type_get_object(il2cpp_class_get_type(k)); };
    keep.clear();
    void* object = il2cpp_object_new(c.go);
    go_create(object, il2cpp_string_new(name));
    tr_setParent(go_transform(object), go_transform(uiRoot), false);
    go_setLayer(object, LAYER_UI);
    place(object, 0, 0, 20);  // behind everything else of the UI
    mesh = il2cpp_object_new(c.mesh);
    mesh_create(mesh);
    void* material = il2cpp_object_new(c.material);
    mat_create(material, shader);
    mf_setMesh(go_addComponent(object, type(c.filter)), mesh);
    void* r = go_addComponent(object, type(c.renderer));
    rend_setMaterial(r, material);
    rend_setShadows(r, 0);
    rend_setReceive(r, false);

    text = clone(source, object, "Text");
    freeLabel(text);
    label = componentOf(text, cText);
    if (!label) return false;
    go_setActive(text, true);
    textAlign(label, 513 /* middle left */, nullptr);
    textWrap(label, false, nullptr);
    const Vec2 none = {0, 0};
    rect_setSize(go_transform(text), &none);  // the text is centred on its position
    capacity = vertices;
    positions = il2cpp_array_new(c.vec3, capacity);
    colors = il2cpp_array_new(c.color, capacity);
    indices = il2cpp_array_new(c.int32, capacity);
    for (int i = 0; i < capacity; i++) arrAt<int>(indices, i) = i;
    for (void* k : {object, mesh, material, text, label, positions, colors, indices}) keep.add(k);
    go = object;
    shown[0] = 0;
    textSet(label, il2cpp_string_new(""), nullptr);
    LOG("%s created", name);
    return true;
}

void Canvas::upload() {
    mesh_clear(mesh, true);
    mesh_channel(mesh, 0, 0, 3, positions, n, 0, n, 0);
    mesh_channel(mesh, 3, 0, 4, colors, n, 0, n, 0);
    mesh_indices(mesh, 0, 0, 1, indices, 0, n, true, 0);
}

void Canvas::show() { if (!go_active(go)) go_setActive(go, true); }
void Canvas::hide() { if (alive(go) && go_active(go)) go_setActive(go, false); }

void Canvas::write(const char* s) {
    if (!strcmp(s, shown)) return;
    snprintf(shown, sizeof shown, "%s", s);
    textSet(label, il2cpp_string_new(s), nullptr);
}

Vec2 Canvas::textSize() {
    Vec3 scale;
    tr_getScale(go_transform(text), &scale);
    return {textWidth(label, nullptr) * scale.x, textHeight(label, nullptr) * scale.y};
}

void Canvas::vertex(Vec2 p, Color k) {
    arrAt<Vec3>(positions, n) = {p.x, p.y, 0};
    arrAt<Color>(colors, n++) = k;
}

void Canvas::triangle(Vec2 a, Color ka, Vec2 b, Color kb, Vec2 d, Color kd) {
    if (n + 3 > capacity) return;
    vertex(a, ka); vertex(b, kb); vertex(d, kd);
}

void Canvas::quad(Vec2 a, Vec2 b, Color k1, Vec2 d, Vec2 e, Color k2) {
    triangle(a, k1, b, k1, d, k2);
    triangle(b, k1, e, k2, d, k2);
}

void Canvas::line(Vec2 a, Vec2 b, float width, Color k) {
    Vec2 d = b - a;
    float l = len(d);
    if (l < 1e-5f) return;
    Vec2 s = {-d.y / l, d.x / l}, in = s * (width / 2), out = s * (width / 2 + pixel);
    quad(a + in, b + in, k, a - in, b - in, k);
    quad(a + in, b + in, k, a + out, b + out, fade(k, 0));
    quad(a - in, b - in, k, a - out, b - out, fade(k, 0));
}

void Canvas::sector(Vec2 at, float r, float from, float to, Color k) {
    const int steps = (int)ceilf((to - from) / (2 * kPi) * 40);
    Vec2 last = {cosf(from), sinf(from)};
    for (int i = 1; i <= steps; i++) {
        float a = from + (to - from) * i / steps;
        Vec2 next = {cosf(a), sinf(a)};
        triangle(at, k, at + last * r, k, at + next * r, k);
        quad(at + last * r, at + next * r, k, at + last * (r + pixel), at + next * (r + pixel), fade(k, 0));
        last = next;
    }
}

void Canvas::box(Vec2 a, Vec2 size, float grow, Color k) {
    Vec2 b = {a.x + size.x, a.y - size.y};
    quad({a.x - grow, a.y + grow}, {b.x + grow, a.y + grow}, k, {a.x - grow, b.y - grow}, {b.x + grow, b.y - grow}, k);
}

bool View::project(Vec3 local, Vec2* out) const {
    Vec3 world, s;
    if (scaled) tr_toWorld(scaled, &local, &world);
    else world = pos + rotate(rot, local);
    cam_toScreen(camera, &world, 2 /* mono */, &s);
    *out = {(s.x - width / 2) / height * 10, (s.y - height / 2) / height * 10};
    return s.z > 0.3f;
}

void* confObject() {
    void* conf = nullptr;
    il2cpp_field_static_get_value(il2cpp_class_get_field_from_name(c.conf, "s"), &conf);
    return alive(conf) ? conf : nullptr;
}

bool installCanvas() {
    c = {findClass("UnityEngine", "Vector3"), findClass("UnityEngine", "Color"), findClass("System", "Int32"), findClass("UnityEngine", "Mesh"),
         findClass("UnityEngine", "Material"), findClass("UnityEngine", "GameObject"), findClass("UnityEngine", "MeshFilter"),
         findClass("UnityEngine", "MeshRenderer"), findClass("", "Conf")};
    for (size_t i = 0; i < sizeof c / sizeof(void*); i++) if (!((void**)&c)[i]) { LOG("canvas: missing class %d", (int)i); return false; }
    bool ok = true;
    ok &= bindMethod(textAlign, "TMPro", "TMP_Text", "set_alignment", 1);
    ok &= bindMethod(textWrap, "TMPro", "TMP_Text", "set_enableWordWrapping", 1);
    ok &= bindMethod(textWidth, "TMPro", "TMP_Text", "get_preferredWidth", 0);
    ok &= bindMethod(textHeight, "TMPro", "TMP_Text", "get_preferredHeight", 0);
    return ok;
}
