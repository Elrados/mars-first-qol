// Settings panel. It is assembled from copies of the game's own controls, so it looks and
// behaves (mouse, keyboard, gamepad) like the rest of the vehicle editor.
#include "ui.h"
#include "behaviour.h"
#include "hook.h"
#include "node.h"
#include "uikit.h"
#include <initializer_list>

// Managed functions of the controls used only in panels, see uikit.h for the shared ones.
bool (*sliderChanged)(void*, float*, void*);
void (*sliderSet)(void*, float, void*);
bool (*tickChanged)(void*, bool*, void*);
void (*tickSet)(void*, bool, void*);
Il2CppClass *cSlider, *cTick;

void* bindingTemplate(void* ed) { return unity::comp_go(arrAt<void*>(fld<void*>(ed, ED_BINDINGS), 0)); }

void* settingsSlider(void* ed) {
    void* t = transformOf(fld<void*>(ed, ED_POPUP));
    while (void* p = unity::tr_parent(t)) t = p;
    return child(unity::comp_go(t), "Settings/Content/Controls/CameraSensitivity");
}

void* makeButton(void* ed, void* parent, const char* name, float x, float y, float width) {
    void* b = clone(unity::comp_go(fld<void*>(ed, ED_CLOSE)), parent, name);
    place(b, x, y, 0);
    void *bg = child(b, "BG"), *label = child(b, "Label");
    Vec3 old;
    Vec2 text;
    unity::tr_getScale(transformOf(bg), &old);
    unity::rect_getSize(transformOf(label), &text);
    if (old.x > 0 && width > old.x) {  // the text shrinks to fit its box, so that has to grow too
        text.x *= width / old.x;
        unity::rect_setSize(transformOf(label), &text);
    }
    resize(bg, width, 0.5f);
    freeLabel(label);
    initElement(b, cButton);
    return b;
}

void* labelFor(void* ed, void* row, const char* name, const char* source, float x, float y) {
    void* l = clone(child(bindingTemplate(ed), source), row, name);
    freeLabel(l);
    place(l, x, y, -1);
    return l;
}

namespace {


void (*pushUndo)(void*, void*);

const int kMaxRows = kMaxParams;
const float kRowHeight = 0.625f, kColumnWidth = 7.0f;
const int kRowsPerColumn = 8;
const float kPanelTop = 3.875f;  // fixed, so nothing jumps when rows appear or disappear

struct Row {
    const ParamDef* def;
    void* go;
    void* elem;       // UIButton, UISlider or UITickbox
    void* valueText;
    float shown;      // slider position matching the stored value
    bool isNew;       // slider knob not placed yet
};

struct Panel {
    void* go = nullptr;
    void *title, *bg, *resetButton, *allButton, *allText, *backButton;
    void* tuneButton = nullptr;   // sits in the original popup
    void* editor = nullptr;
    void* game = nullptr;
    const char* hint = nullptr;   // text currently shown in the prompt line
    void* node = nullptr;
    PartKind kind = KIND_NONE;
    bool open = false;
    Row rows[kMaxRows];
    int rowCount = 0;
    int undoRow = -1;             // row the latest undo step belongs to
    float messageTimer = 0;
} g_ui;

Handles g_panelHandles, g_rowHandles;

void buildPanel(void* ed) {
    void* popup = fld<void*>(ed, ED_POPUP);
    g_ui.tuneButton = makeButton(ed, popup, "TuneButton", -1.5f, -3.4375f, 2.625f);

    // The popup is inactive here, so nothing in the copy has been started yet.
    void* p = clone(popup, unity::comp_go(unity::tr_parent(transformOf(popup))), "QoL Settings");
    static const char* unwanted[] = {"BindingsHeader", "Binding1", "Binding2", "Binding3", "Binding4", "Binding5", "Binding6", "AutoReturn", "TuneButton", "CloseButton"};
    for (const char* n : unwanted) discard(child(p, n));
    char suspension[128];
    unity::utf8(unity::obj_name(fld<void*>(ed, ED_SUSPENSION)), suspension, sizeof suspension);
    discard(child(p, suspension));
    g_ui.go = p;
    g_ui.title = child(p, "Title");
    freeLabel(g_ui.title);
    g_ui.bg = child(p, "BG");
    g_ui.resetButton = makeButton(ed, p, "ResetButton", 0, 0, 2.25f);
    g_ui.allButton = makeButton(ed, p, "ApplyAllButton", 0, 0, 4.75f);
    g_ui.allText = child(g_ui.allButton, "Label");
    g_ui.backButton = makeButton(ed, p, "BackButton", 0, 0, 2.25f);
    g_panelHandles.clear();
    for (void* o : {g_ui.tuneButton, g_ui.go, g_ui.title, g_ui.bg, g_ui.resetButton, g_ui.allButton, g_ui.allText, g_ui.backButton}) g_panelHandles.add(o);
    LOG("settings panel created");
}

bool magnetic(void* node) {
    void* so = nodePartSO(node);
    return so && fld<float>(so, SO_WHEEL_MAGNET) > 0;
}

bool rowVisible(const ParamDef& d) {
    if (g_ui.kind == KIND_WHEEL && (d.id == WP_MAGNET_HOLD || d.id == WP_MAGNET_START) && !magnetic(g_ui.node)) return false;
    // The game's own switch for rigid wheels shares the field with auto return.
    if (g_ui.kind == KIND_WHEEL && (d.id == WP_SPRING || d.id == WP_DAMPING) && fld<bool>(g_ui.node, NODE_AUTO_RETURN)) return false;
    if (d.needParam >= 0) return d.needMask >> nodeGet(g_ui.node, g_ui.kind, d.needParam) & 1;
    if (g_ui.kind == KIND_SERVO && (d.id == MP_LOWER || d.id == MP_UPPER))
        return nodeGet(g_ui.node, KIND_SERVO, MP_LIMITS) || nodeGet(g_ui.node, KIND_SERVO, MP_MODE) == MODE_FOLLOW;
    if (g_ui.kind == KIND_SERVO || g_ui.kind == KIND_PISTON) {
        int mode = nodeGet(g_ui.node, g_ui.kind, MP_MODE);
        bool returns = mode == MODE_FOLLOW || (fld<bool>(g_ui.node, NODE_AUTO_RETURN) && mode != MODE_STEP);
        if (d.id == MP_REST || d.id == MP_RETURN_SPEED) return returns;
    }
    return true;
}

void formatValue(const ParamDef& d, int v, char* out, int cap) {
    if (d.type == PT_CHOICE) {
        const char* s = tr(d.choices);
        for (int i = 0; i < v && s; i++) { s = strchr(s, '|'); if (s) s++; }
        int n = s ? (int)strcspn(s, "|") : 0;
        snprintf(out, cap, "%.*s", n, s ? s : "");
    } else if (g_ui.kind == KIND_WHEEL && d.id == WP_SPEED_LIMIT && v == 0) {
        snprintf(out, cap, "%s", tr("off"));
    } else if (d.scale > 1) {
        snprintf(out, cap, "%.1f%s", (double)v / d.scale, d.unit);
        localNumber(out);
    } else {
        snprintf(out, cap, "%d%s", v, d.unit);
    }
}

void refreshRow(Row& r) {
    int v = nodeGet(g_ui.node, g_ui.kind, r.def->id);
    if (r.def->type == PT_SLIDER) {
        r.shown = (float)(v - r.def->min) / (r.def->max - r.def->min);
        if (r.isNew || fabsf(fld<float>(r.elem, SLIDER_VALUE) - r.shown) > 1e-4f) sliderSet(r.elem, r.shown, nullptr);
        r.isNew = false;
    }
    if (r.def->type == PT_TOGGLE) { tickSet(r.elem, v != 0, nullptr); return; }
    char b[96];
    formatValue(*r.def, v, b, sizeof b);
    setText(r.valueText, b);
}

void buildRows() {
    void* ed = g_ui.editor;
    for (int i = 0; i < g_ui.rowCount; i++) discard(g_ui.rows[i].go);
    g_ui.rowCount = 0;
    g_rowHandles.clear();
    int n;
    const ParamDef* defs = paramDefs(g_ui.kind, &n);
    const ParamDef* shown[kMaxRows];
    int count = 0;
    for (int i = 0; i < n && count < kMaxRows; i++)
        if (rowVisible(defs[i])) shown[count++] = &defs[i];
    int columns = count > kRowsPerColumn ? 2 : 1, perColumn = (count + columns - 1) / columns;
    float height = 2.5f + perColumn * kRowHeight, width = columns * kColumnWidth, top = height / 2;

    // Rows are assembled inside the inactive panel and wake up together with it.
    for (int i = 0; i < count; i++) {
        Row& r = g_ui.rows[i];
        const ParamDef& d = *shown[i];
        float cx = (i / perColumn - (columns - 1) / 2.f) * kColumnWidth;
        float y = top - 1.4375f - (i % perColumn) * kRowHeight;
        r = {&d, nullptr, nullptr, nullptr, 0, true};
        void* label;
        if (d.type == PT_CHOICE) {
            r.go = clone(bindingTemplate(ed), g_ui.go, "Choice");
            discard(child(r.go, "PressButtonMessage"));
            place(r.go, cx - 4.125f, y + 0.75f, 0);
            label = child(r.go, "Label");
            r.valueText = child(r.go, "Input");
            freeLabel(label);
            resize(child(r.go, "BG"), 6.5f, 0.5f);
            place(label, 1.052f, -0.867f, -1);
            place(r.valueText, 4.95f, -0.867f, -1);
            r.elem = initElement(r.go, cButton);
        } else {
            bool slider = d.type == PT_SLIDER;
            r.go = clone(slider ? settingsSlider(ed) : unity::comp_go(fld<void*>(ed, ED_AUTO_RETURN)), g_ui.go, slider ? "Slider" : "Toggle");
            discard(child(r.go, "Label"));
            place(r.go, cx, y, 0);
            label = labelFor(ed, r.go, "Label", "Label", -3.073f, -0.117f);
            if (slider) {
                resize(child(r.go, "BG"), 1.75f, 0.125f);
                place(child(r.go, "BG"), 1.325f, 0, 0);
                place(child(r.go, "Slider"), 1.325f, 0, -1);
                r.valueText = labelFor(ed, r.go, "ValueText", "Label", 2.375f, -0.117f);
                r.elem = initElement(r.go, cSlider);
            } else {
                place(child(r.go, "BG"), 2.98f, 0, 0);
                place(child(r.go, "Check"), 2.98f, 0, -1);
                r.elem = initElement(r.go, cTick);
            }
            unity::go_setActive(r.go, true);
        }
        setText(label, tr(d.label));
        for (void* o : {r.go, r.elem, r.valueText}) g_rowHandles.add(o);
        g_ui.rowCount++;
    }

    resize(g_ui.bg, width + 0.125f, height);
    place(g_ui.bg, 0, 0, 1);
    place(g_ui.go, 0, kPanelTop - top, -25);
    place(g_ui.title, 0, top - 0.6f, -1);
    float by = -top + 0.5f;
    place(g_ui.resetButton, columns == 1 ? -1.8125f : -3.875f, by, 0);
    place(g_ui.allButton, 0, by + (columns == 1 ? 0.625f : 0), 0);
    place(g_ui.backButton, columns == 1 ? 1.8125f : 3.875f, by, 0);
}

void showApplyLabel(int applied) {
    char b[96];
    if (applied < 0) snprintf(b, sizeof b, "%s", tr("Copy to all alike"));
    else snprintf(b, sizeof b, tr("Copied to %d"), applied);
    setText(g_ui.allText, b);
    g_ui.messageTimer = applied < 0 ? 0 : 2.f;
}

void refreshAll() {
    for (int i = 0; i < g_ui.rowCount; i++) refreshRow(g_ui.rows[i]);
}

void rebuildWhileOpen() {
    unity::go_setActive(g_ui.go, false);
    buildRows();
    unity::go_setActive(g_ui.go, true);
    refreshAll();
    focusTopLeft(nullptr);
}

void showHint(const char* text) {
    if (text == g_ui.hint) return;
    g_ui.hint = text;
    void* prompt = fld<void*>(g_ui.game, GAME_PROMPT);
    if (prompt) showPrompt(prompt, text ? il2cpp_string_new(text) : fld<void*>(prompt, PROMPT_SET_CONTROLS), 0, nullptr);
}

void updateHint() {
    const char* text = paramHint(KIND_NONE, 0, 0);
    for (int i = 0; i < g_ui.rowCount; i++) {
        const Row& r = g_ui.rows[i];
        if (hasFocus(r.elem, nullptr)) text = paramHint(g_ui.kind, r.def->id, nodeGet(g_ui.node, g_ui.kind, r.def->id));
    }
    showHint(tr(text));
}

void openPanel(void* ed, void* game) {
    g_ui.game = game;
    g_ui.hint = nullptr;
    g_ui.editor = ed;
    g_ui.node = fld<void*>(ed, ED_NODE);
    g_ui.kind = nodeKind(g_ui.node);
    g_ui.undoRow = -1;
    void* popup = fld<void*>(ed, ED_POPUP);
    char title[160] = "";
    if (void* t = unity::componentOf(child(popup, "Title"), cText)) unity::utf8(textGet(t, nullptr), title, 120);
    place(popup, 0, 1000, -25);  // keep it alive but out of sight
    buildRows();
    unity::go_setActive(g_ui.go, true);
    setText(g_ui.title, title);
    setText(child(g_ui.resetButton, "Label"), tr("Reset"));
    setText(child(g_ui.backButton, "Label"), tr("Back"));
    showApplyLabel(-1);
    refreshAll();
    pushModal(transformOf(g_ui.go), nullptr);
    focusTopLeft(nullptr);
    g_ui.open = true;
}

void closePanel() {
    if (!g_ui.open) return;
    g_ui.open = false;
    showHint(nullptr);
    popModal(nullptr);
    unity::go_setActive(g_ui.go, false);
    place(fld<void*>(g_ui.editor, ED_POPUP), 0, 1, -25);
    focusTopLeft(nullptr);
}

void beforeChange(int row) {
    if (g_ui.undoRow == row) return;
    g_ui.undoRow = row;
    pushUndo(g_ui.editor, nullptr);
}

int applyToAlike(void* node) {
    if (!node) return 0;
    int n = 0;
    if (node != g_ui.node && nodeKind(node) == g_ui.kind) {
        memcpy(ext(node)->v, ext(g_ui.node)->v, sizeof ext(node)->v);
        n = 1;
    }
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) n += applyToAlike(arrAt<void*>(ch, i));
    return n;
}

void updatePanel() {
    if (getButtonUp(ACTION_CANCEL, false, nullptr) || buttonPressed(unity::componentOf(g_ui.backButton, cButton), false, nullptr)) {
        playBack(nullptr);
        closePanel();
        return;
    }
    if (buttonPressed(unity::componentOf(g_ui.resetButton, cButton), false, nullptr)) {
        beforeChange(1000);
        g_ui.undoRow = -1;
        nodeReset(g_ui.node);
        playSubmit(nullptr);
        rebuildWhileOpen();
        return;
    }
    if (buttonPressed(unity::componentOf(g_ui.allButton, cButton), false, nullptr)) {
        beforeChange(1001);
        g_ui.undoRow = -1;
        showApplyLabel(applyToAlike(fld<void*>(g_ui.editor, ED_TREE)));
        playSubmit(nullptr);
    }
    updateHint();
    if (g_ui.messageTimer > 0 && (g_ui.messageTimer -= unscaledDeltaTime()) <= 0) showApplyLabel(-1);

    for (int i = 0; i < g_ui.rowCount; i++) {
        Row& r = g_ui.rows[i];
        const ParamDef& d = *r.def;
        int old = nodeGet(g_ui.node, g_ui.kind, d.id), v = old;
        if (d.type == PT_CHOICE) {
            if (buttonPressed(r.elem, false, nullptr)) v = old >= d.max ? d.min : old + 1;
        } else if (d.type == PT_TOGGLE) {
            bool b;
            if (tickChanged(r.elem, &b, nullptr)) v = b;
        } else {
            float f;
            if (sliderChanged(r.elem, &f, nullptr)) {
                int steps = (d.max - d.min) / d.step;
                v = d.min + (int)lroundf(f * steps) * d.step;
                // Keyboard and gamepad move by 5 %, which may be less than one step.
                if (v == old && !fld<bool>(r.elem, SLIDER_DRAGGING) && f != r.shown) v = clampi(old + (f > r.shown ? d.step : -d.step), d.min, d.max);
                if (v == old && !fld<bool>(r.elem, SLIDER_DRAGGING)) refreshRow(r);
            }
        }
        if (v == old) continue;
        beforeChange(i);
        nodeSet(g_ui.node, g_ui.kind, d.id, v);
        if (d.type != PT_SLIDER) playSubmit(nullptr);
        if (d.type == PT_SLIDER) { refreshRow(r); continue; }
        rebuildWhileOpen();  // other rows may appear or disappear
        return;
    }
}

// --- hooks ----------------------------------------------------------------------------------------

void (*o_Show)(void*, void*, void*, void*);
void h_Show(void* ed, void* g, void* node, void* mi) {
    if (!unity::alive(g_ui.go) || !unity::alive(g_ui.tuneButton)) {
        g_ui.open = false;
        g_ui.rowCount = 0;
        buildPanel(ed);
    }
    if (g_ui.open) {  // the editor was left while the panel was open
        g_ui.open = false;
        unity::go_setActive(g_ui.go, false);
        place(fld<void*>(ed, ED_POPUP), 0, 1, -25);
    }
    bool has = nodeKind(node) != KIND_NONE;
    unity::go_setActive(g_ui.tuneButton, has);
    place(unity::comp_go(fld<void*>(ed, ED_CLOSE)), has ? 1.5f : 0.f, -3.4375f, 0);
    o_Show(ed, g, node, mi);
    setText(child(g_ui.tuneButton, "Label"), tr("Settings"));
}

void (*o_Handle)(void*, void*, void*);
void h_Handle(void* ed, void* g, void* mi) {
    if (g_ui.open) return updatePanel();
    if (unity::alive(g_ui.tuneButton) && unity::go_active(g_ui.tuneButton) &&
        buttonPressed(unity::componentOf(g_ui.tuneButton, cButton), false, nullptr)) {
        playSubmit(nullptr);
        openPanel(ed, g);
        return;
    }
    o_Handle(ed, g, mi);
}

}  // namespace

bool installUiHooks() {
    cSlider = findClass("", "UISlider");
    cTick = findClass("", "UITickbox");
    if (!cSlider || !cTick || !uikitBind()) { LOG("missing user interface classes"); return false; }
    bool ok = true;
    ok &= bindMethod(sliderChanged, "", "UISlider", "WasChanged", 1);
    ok &= bindMethod(sliderSet, "", "UISlider", "SetValue", 1);
    ok &= bindMethod(tickChanged, "", "UITickbox", "WasChanged", 1);
    ok &= bindMethod(tickSet, "", "UITickbox", "SetValue", 1);
    ok &= bindMethod(pushUndo, "", "VehicleEditor", "PushUndoStack", 0);

    ok &= installHook(methodPtr("", "VehicleEditor", "ShowPartSetControls", 2), (void*)h_Show, (void**)&o_Show);
    ok &= installHook(methodPtr("", "VehicleEditor", "HandleSetPartControls", 1), (void*)h_Handle, (void**)&o_Handle);
    return ok;
}
