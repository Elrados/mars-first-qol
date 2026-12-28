// Speed on the screen.
//
// The panel is a copy of the game's fuel gauge, so it follows its look, including the night mode.
// It keeps the same distance to the edges of the screen and makes room for the key hints, which
// the game shows in the same corner.
#include "speedhud.h"
#include <initializer_list>
#include "hook.h"
#include "uikit.h"

using namespace unity;

namespace {

const float kPi = 3.14159265f;
const float kEmptyAngle = 150, kFullAngle = 30;     // of the needle, see FuelGauge
const float kRedZone = 0.75f;                       // same as on the part
const float kGap = 0.25f;                           // between the panel and the key hints
enum { SNAP_BOTTOM = 2, SNAP_LEFT = 1, STATE_DRIVING = 1 };

Il2CppClass *g_anchorClass, *g_disc;
int g_arcStart, g_arcEnd;

struct {
    void *go, *anchor, *needle, *value, *unit, *end;
    Handles keep;
    bool shown;
    float margin, lift;         // distance to the lower edge: always, and extra for the key hints
    int number, scale;
    const char* unitText;
} h;

bool g_overlayVisible;          // the game shows its driving overlays in this frame

void (*o_Overlay)(void*, void*, bool, void*);
void h_Overlay(void* self, void* game, bool forceHide, void* mi) {
    g_overlayVisible = !forceHide;
    o_Overlay(self, game, forceHide, mi);
}

bool build(void* game) {
    void* gauge = fld<void*>(game, GAME_FUEL_GAUGE);
    void* source = gauge ? fld<void*>(gauge, GAUGE_GO) : nullptr;
    if (!alive(source)) return false;
    h.keep.clear();
    const bool wasActive = go_active(source);
    if (wasActive) go_setActive(source, false);     // the copy has to sleep until it is finished
    h.go = clone(source, comp_go(tr_parent(go_transform(source))), "SpeedGauge");
    if (wasActive) go_setActive(source, true);

    h.anchor = componentOf(h.go, g_anchorClass);
    h.needle = child(h.go, "Needle");
    h.value = child(h.go, "Text");
    h.unit = child(h.go, "Label");
    h.end = child(h.go, "Notches/F");
    void *start = child(h.go, "Notches/E"), *arc = componentOf(child(h.go, "Notches/EmptyRed"), g_disc);
    if (!h.anchor || !h.needle || !h.value || !h.unit || !h.end || !start || !arc) {
        discard(h.go);
        h.go = nullptr;
        return false;
    }
    for (void* o : {h.go, h.anchor, h.needle, h.value, h.unit, h.end}) h.keep.add(o);
    fld<int>(h.anchor, ANCHOR_VERTICAL) = SNAP_BOTTOM;
    fld<int>(h.anchor, ANCHOR_HORIZONTAL) = SNAP_LEFT;
    h.margin = fld<float>(h.anchor, ANCHOR_MARGIN_Y);
    fld<float>(h.anchor, ANCHOR_MARGIN_X) = h.margin;

    // The red part of a speedometer is at the end of the scale.
    fld<float>(arc, g_arcStart) = kFullAngle * kPi / 180;
    fld<float>(arc, g_arcEnd) = (kEmptyAngle + (kFullAngle - kEmptyAngle) * kRedZone) * kPi / 180;
    for (void* label : {h.unit, start, h.end}) freeLabel(label);
    setText(start, "0");
    const float numbers[] = {0.17f, 0.27f};         // right edge of the number, left edge of the unit
    Vec3 at;
    int i = 0;
    for (void* label : {h.value, h.unit}) {
        tr_getPos(go_transform(label), &at);
        at.x = numbers[i++];
        tr_setPos(go_transform(label), &at);
    }
    h.shown = false;
    h.lift = 0;
    h.scale = 0;
    h.unitText = nullptr;
    return true;
}

// Height of the key hints in the corner, 0 while there are none.
float hintHeight(void* game) {
    void* prompt = fld<void*>(game, GAME_PROMPT);
    void* go = prompt ? fld<void*>(prompt, PROMPT_GO) : nullptr;
    if (!alive(go) || !go_activeAll(go)) return 0;
    void* bg = child(go, "Flasher/BG");
    if (!bg || !go_activeAll(bg)) return 0;
    Vec3 size;
    tr_getScale(go_transform(bg), &size);
    return size.y;
}

}  // namespace

void speedHudUpdate(void* game, const SpeedReading* r) {
    const bool visible = r && g_overlayVisible && fld<int>(game, GAME_STATE) == STATE_DRIVING;
    g_overlayVisible = false;
    if (!alive(h.go) && (!visible || !build(game))) return;
    const bool fresh = visible && !h.shown;
    if (visible != h.shown) go_setActive(h.go, h.shown = visible);
    if (!visible) return;

    const float dt = clampf(unscaledDeltaTime(), 0, 0.1f);
    const float hints = hintHeight(game), goal = hints > 0 ? hints + kGap : 0;
    const float lift = fresh || fabsf(goal - h.lift) < 0.002f ? goal : h.lift + (goal - h.lift) * (1 - expf(-dt * 14));
    if (fresh || lift != h.lift) {
        h.lift = lift;
        fld<float>(h.anchor, ANCHOR_MARGIN_Y) = h.margin + lift;
        fld<bool>(h.anchor, ANCHOR_DIRTY) = true;
    }

    const float a = (kEmptyAngle + (kFullAngle - kEmptyAngle) * clampf(r->share, 0, 1)) * kPi / 360;
    const Quat q = {0, 0, sinf(a), cosf(a)};
    tr_setRot(go_transform(h.needle), &q);

    char text[16];
    if (h.scale != r->scale) {
        snprintf(text, sizeof text, "%d", h.scale = r->scale);
        setText(h.end, text);
    }
    if (h.unitText != r->unit) setText(h.unit, h.unitText = r->unit);
    if (h.number != r->number || fresh) {
        snprintf(text, sizeof text, "%d", h.number = r->number);
        setText(h.value, text);
    }
}

bool installSpeedHud() {
    g_anchorClass = findClass("", "Anchor");
    g_disc = findClass("Shapes", "Disc");
    FieldInfo *start = g_disc ? il2cpp_class_get_field_from_name(g_disc, "angRadiansStart") : nullptr,
              *end = g_disc ? il2cpp_class_get_field_from_name(g_disc, "angRadiansEnd") : nullptr;
    if (!g_anchorClass || !start || !end) { LOG("speed display: missing classes"); return false; }
    g_arcStart = (int)il2cpp_field_get_offset(start);
    g_arcEnd = (int)il2cpp_field_get_offset(end);
    return installHook(methodPtr("", "ControlGroupOverlay", "Update", 2), (void*)h_Overlay, (void**)&o_Overlay);
}
