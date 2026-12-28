// Mirror mode, the part the player sees: the settings (F3), the mirror planes and a short summary.
#include "mirror.h"
#include <initializer_list>
#include "hook.h"
#include "node.h"
#include "ui.h"

using namespace unity;

namespace {

enum { STATE_EDITOR = 2, KEY_F3 = 66, ACTION_ZOOM_IN = 0x49, ACTION_ZOOM_OUT = 0x4a };
const int kMaxOffset = 20;      // in half connector widths
const float kWidth = 8.0f, kHeight = 4.375f, kLeft = -8.45f, kTop = 2.2f, kRow = 0.75f;

const Color kAxis[3] = {{0.93f, 0.27f, 0.25f, 1}, {0.30f, 0.74f, 0.36f, 1}, {0.24f, 0.52f, 0.96f, 1}};
const int kOrder[3] = {0, 2, 1};        // left/right is needed most, up/down least

bool (*getKeyDown)(int key, bool evenIfFrozen, void*);
bool (*pointerHeld)(int button, void*);
bool (*pointerPressed)(int button, void*);
Vec2 (*pointerMoved)(bool, void*);
Vec3 (*pointerInUi)(bool, void*);
float (*relativeAxis)(int action, float speed, void*);
void (*clearHover)(void* ed, void*);
void (*moveCamera)(void* camera, void* master, Vec2 turn, float zoom, Vec2 pan, void*);

const char* axisName(int i) {
    static const char* names[3] = {"Left / right", "Up / down", "Front / back"};
    return tr(names[i]);
}

void offsetText(int offset, char* out, int cap) {
    snprintf(out, cap, "%+.1f", offset * 0.5);
    if (!offset) snprintf(out, cap, "0");
    localNumber(out);
}

// --- settings -------------------------------------------------------------------------------------------

struct Panel {
    void *go = nullptr, *title, *back;
    void* editor = nullptr;
    struct { void *tick, *label, *slider, *value; float shown; } row[3];
    bool open = false, turning = false;
    const char* hint = nullptr;
    Handles keep;
} p;

Canvas g_planes;

void buildPanel(void* ed) {
    void* popup = fld<void*>(ed, ED_POPUP);
    bool wasOn = go_active(popup);
    go_setActive(popup, false);     // nothing in the copy may start before it is complete
    void* go = clone(popup, comp_go(tr_parent(transformOf(popup))), "QoL Mirror");
    go_setActive(popup, wasOn);
    void *title = child(go, "Title"), *bg = child(go, "BG");
    void* t = transformOf(go);
    for (int i = tr_count(t) - 1; i >= 0; i--) {
        void* part = comp_go(tr_child(t, i));
        if (part != title && part != bg) discard(part);
    }
    freeLabel(title);
    resize(bg, kWidth, kHeight);
    Vec3 at;
    tr_getPos(transformOf(bg), &at);
    place(bg, 0, 0, at.z);
    place(go, kLeft + kWidth / 2, kTop - kHeight / 2, -25);
    const float top = kHeight / 2, left = -kWidth / 2;
    place(title, 0, top - 0.5f, -1);
    p.keep.clear();
    for (int r = 0; r < 3; r++) {
        const float y = top - 1.375f - r * kRow;
        void* tick = clone(comp_go(fld<void*>(ed, ED_AUTO_RETURN)), go, "Axis");
        discard(child(tick, "Label"));
        place(tick, left + 0.6f, y, 0);
        place(child(tick, "BG"), 0, 0, 0);
        place(child(tick, "Check"), 0, 0, -1);
        p.row[r].label = labelFor(ed, tick, "Label", "Label", 0.45f, -0.117f);
        p.row[r].tick = initElement(tick, cTick);
        void* slider = clone(settingsSlider(ed), go, "Offset");
        discard(child(slider, "Label"));
        place(slider, left + 5.4f, y, 0);
        resize(child(slider, "BG"), 2.5f, 0.125f);
        place(child(slider, "BG"), 0, 0, 0);
        place(child(slider, "Slider"), 0, 0, -1);
        p.row[r].value = labelFor(ed, slider, "ValueText", "Label", 1.5f, -0.117f);
        p.row[r].slider = initElement(slider, cSlider);
        go_setActive(tick, true);
        go_setActive(slider, true);
        for (void* o : {p.row[r].label, p.row[r].tick, p.row[r].value, p.row[r].slider}) p.keep.add(o);
    }
    p.back = makeButton(ed, go, "BackButton", 0, -top + 0.5f, 2.25f);
    p.title = title;
    for (void* o : {go, title, p.back}) p.keep.add(o);
    p.go = go;
    LOG("mirror settings created");
}

void refreshRow(int r, bool moveKnob) {
    const Mirror::Axis& a = g_mirror.axis[kOrder[r]];
    p.row[r].shown = (float)(a.offset + kMaxOffset) / (2 * kMaxOffset);
    if (moveKnob) sliderSet(p.row[r].slider, p.row[r].shown, nullptr);
    char s[16];
    offsetText(a.offset, s, sizeof s);
    setText(p.row[r].value, s);
}

void showHint(void* game, const char* s) {
    if (s == p.hint) return;
    p.hint = s;
    showPrompt(fld<void*>(game, GAME_PROMPT), il2cpp_string_new(s), 0, nullptr);
}

void openPanel(void* ed, void* game) {
    if (!alive(p.go)) buildPanel(ed);
    p.editor = ed;
    p.hint = nullptr;
    p.turning = false;
    go_setActive(p.go, true);
    setText(p.title, tr("Mirror"));
    setText(child(p.back, "Label"), tr("Back"));
    for (int r = 0; r < 3; r++) {
        setText(p.row[r].label, axisName(kOrder[r]));
        tickSet(p.row[r].tick, g_mirror.axis[kOrder[r]].on, nullptr);
        refreshRow(r, true);
    }
    pushModal(transformOf(p.go), nullptr);
    focusTopLeft(nullptr);
    p.open = true;
    void* cursor = fld<void*>(ed, ED_CURSOR);
    if (alive(cursor)) go_setActive(cursor, false);
    clearHover(ed, nullptr);
    mirrorBefore(ed);
    mirrorMeasure(ed);
    playSubmit(nullptr);
}

void closePanel() {
    p.open = false;
    popModal(nullptr);
    go_setActive(p.go, false);
    focusTopLeft(nullptr);
    playBack(nullptr);
}

// The vehicle can still be turned while the settings are open.
void updateCamera(void* ed) {
    Vec3 at = pointerInUi(false, nullptr);
    bool outside = at.x < kLeft || at.x > kLeft + kWidth || at.y > kTop || at.y < kTop - kHeight;
    if (pointerPressed(0, nullptr)) p.turning = outside;
    if (!pointerHeld(0, nullptr)) p.turning = false;
    Vec2 turn = {0, 0};
    if (p.turning) turn = pointerMoved(false, nullptr);
    float speed = fld<float>(ed, ED_ZOOM_SPEED);
    float zoom = relativeAxis(ACTION_ZOOM_IN, speed, nullptr) - relativeAxis(ACTION_ZOOM_OUT, speed, nullptr);
    moveCamera(fld<void*>(ed, ED_CAMERA), fld<void*>(ed, ED_MASTER_GO), turn, zoom, fld<Vec2>(ed, ED_PAN), nullptr);
}

void updatePanel(void* ed, void* game) {
    if (getKeyDown(KEY_F3, false, nullptr) || getButtonUp(ACTION_CANCEL, false, nullptr) ||
        buttonPressed(componentOf(p.back, cButton), false, nullptr)) return closePanel();
    bool onSlider = false;
    for (int r = 0; r < 3; r++) {
        Mirror::Axis& a = g_mirror.axis[kOrder[r]];
        bool on;
        if (tickChanged(p.row[r].tick, &on, nullptr)) {
            a.on = on;
            playSubmit(nullptr);
        }
        void* slider = p.row[r].slider;
        onSlider |= hasFocus(slider, nullptr);
        float f;
        if (!sliderChanged(slider, &f, nullptr)) continue;
        const bool dragging = fld<bool>(slider, SLIDER_DRAGGING);
        int v = (int)lroundf(f * 2 * kMaxOffset) - kMaxOffset;
        // Keyboard and gamepad move in steps of their own.
        if (!dragging) v = clampi(a.offset + (f > p.row[r].shown ? 1 : f < p.row[r].shown ? -1 : 0), -kMaxOffset, kMaxOffset);
        if (v != a.offset) { a.offset = v; a.on = true; tickSet(p.row[r].tick, true, nullptr); }
        refreshRow(r, !dragging);
    }
    showHint(game, onSlider ? tr("Moves the mirror plane away from the middle of the CPU")
                            : tr("Repeats every change on the other side while there are enough parts"));
    updateCamera(ed);
}

// --- planes ---------------------------------------------------------------------------------------------

float component(Vec3 v, int i) { return (&v.x)[i]; }

void drawPlane(const View& v, int axis, const Extent& e) {
    const int u = (axis + 1) % 3, w = (axis + 2) % 3;
    const float margin = 1.5f;
    float lo[2] = {floorf(component(e.lo, u) - margin), floorf(component(e.lo, w) - margin)}, hi[2] = {ceilf(component(e.hi, u) + margin), ceilf(component(e.hi, w) + margin)};
    auto at = [&](float a, float b, Vec2* out) {
        Vec3 q;
        (&q.x)[axis] = mirrorPlane(axis);
        (&q.x)[u] = a;
        (&q.x)[w] = b;
        return v.project(q, out);
    };
    Vec2 c[4], a, b;
    if (!at(lo[0], lo[1], &c[0]) || !at(hi[0], lo[1], &c[1]) || !at(lo[0], hi[1], &c[2]) || !at(hi[0], hi[1], &c[3])) return;
    const Color k = kAxis[axis];
    g_planes.quad(c[0], c[1], fade(k, 0.08f), c[2], c[3], fade(k, 0.08f));
    for (float s = lo[0] + 1; s < hi[0]; s++) if (at(s, lo[1], &a) && at(s, hi[1], &b)) g_planes.line(a, b, 0.008f, fade(k, 0.35f));
    for (float s = lo[1] + 1; s < hi[1]; s++) if (at(lo[0], s, &a) && at(hi[0], s, &b)) g_planes.line(a, b, 0.008f, fade(k, 0.35f));
    const int edge[4][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}};
    for (auto& s : edge) g_planes.line(c[s[0]], c[s[1]], 0.035f, k);
}

const float kLine = 0.447f;     // line spacing of the text

void drawSummary(float right) {
    char s[400], value[16];
    Color dots[5];
    int lines = 1, n = snprintf(s, sizeof s, "%s", tr("Mirror (F3)"));
    for (int i : kOrder) {
        const Mirror::Axis& a = g_mirror.axis[i];
        if (!a.on) continue;
        n += snprintf(s + n, sizeof s - n, "\n%s", axisName(i));
        offsetText(a.offset, value, sizeof value);
        if (a.offset) n += snprintf(s + n, sizeof s - n, "  %s", value);
        dots[lines++] = kAxis[i];
    }
    const int axes = lines;
    if (*mirrorNote()) {
        snprintf(s + n, sizeof s - n, "\n%s", mirrorNote());
        lines += strchr(mirrorNote(), '\n') ? 2 : 1;
    }
    g_planes.write(s);
    Vec2 text = g_planes.textSize(), size = {0.45f + text.x + 0.2f, text.y + 0.16f}, at = {-right + 0.55f, 2.2f};
    g_planes.box(at, size, 0.025f, kDark);
    g_planes.box(at, size, 0, kCream);
    for (int i = 1; i < lines; i++) {
        Vec2 d = {at.x + 0.24f, at.y - size.y / 2 + kLine * ((lines - 1) / 2.f - i)};
        g_planes.disc(d, 0.1f, kDark);
        g_planes.disc(d, 0.075f, i < axes ? dots[i] : Color{0.98f, 0.76f, 0.18f, 1});
    }
    place(g_planes.text, at.x + 0.45f, at.y - size.y / 2, -1);
}

#ifdef DEBUG_SERVER
}
float g_mirrorTime;     // milliseconds spent in mirrorEdit
int g_mirrorFrames;
namespace {
#endif
bool (*o_Update)(void*, void*, void*);
bool h_Update(void* ed, void* game, void* mi) {
    if (p.open && (!alive(p.go) || p.editor != ed || !go_activeAll(p.go))) p.open = false;
    if (p.open) {
        updatePanel(ed, game);
        return false;
    }
    if (!fld<void*>(ed, ED_NODE) && fld<int>(ed, ED_EXPANDED_TOOL) == -1 && !fld<bool>(ed, ED_ANIMATING) && getKeyDown(KEY_F3, false, nullptr)) {
        openPanel(ed, game);
        return false;
    }
    mirrorBefore(ed);
    bool leave = o_Update(ed, game, mi);
#ifdef DEBUG_SERVER
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
#endif
    if (!leave) mirrorEdit(ed, game);
#ifdef DEBUG_SERVER
    QueryPerformanceCounter(&b);
    g_mirrorTime += (float)((b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart), g_mirrorFrames++;
#endif
    return leave;
}

}  // namespace

void mirrorUpdate(void* game) {
    static bool failed = false;
    void* ed = fld<int>(game, GAME_STATE) == STATE_EDITOR ? fld<void*>(game, GAME_EDITOR) : nullptr;
    if (!ed) {
        if (p.open) closePanel();
        mirrorForget(true);
        return g_planes.hide();
    }
    void* conf = confObject();
    void* camera = conf ? fld<void*>(conf, CONF_EDITOR_CAMERA) : nullptr;
    if (!g_mirror.any() || !alive(camera) || failed || fld<int>(ed, ED_EXPANDED_TOOL) != -1) return g_planes.hide();
    if (!alive(g_planes.go) && !g_planes.create(fld<void*>(conf, CONF_UI_ROOT), "QoL Mirror Planes", 9000)) { failed = true; return; }
    View v = {};
    v.setCamera(camera);
    v.scaled = fld<void*>(ed, ED_MASTER);
    g_planes.begin(v.height);
    g_planes.show();
    const Extent e = mirrorExtent();
    for (int i = 0; i < 3; i++) if (g_mirror.axis[i].on) drawPlane(v, i, e);
    go_setActive(g_planes.text, !p.open);
    if (!p.open) drawSummary(5 * v.width / v.height);
    g_planes.upload();
}

bool installMirror() {
    bool ok = installMirrorEdit();
    ok &= bindMethod(getKeyDown, "", "Control", "GetKeyDown", 2);
    ok &= bindMethod(pointerHeld, "", "Control", "GetPointerButton", 1);
    ok &= bindMethod(pointerPressed, "", "Control", "GetPointerButtonDown", 1);
    ok &= bindMethod(pointerMoved, "", "Control", "GetPointerPosDelta", 1);
    ok &= bindMethod(pointerInUi, "", "Control", "GetPointerPosUI", 1);
    ok &= bindMethod(relativeAxis, "", "Control", "GetAxisRelative", 2);
    ok &= bindMethod(clearHover, "", "VehicleEditor", "ClearHoverNodeSelection", 0);
    ok &= bindMethod(moveCamera, "", "VehicleEditorCamera", "Update", 4);
    ok &= installHook(methodPtr("", "VehicleEditor", "Update", 1), (void*)h_Update, (void**)&o_Update);
    return ok;
}
