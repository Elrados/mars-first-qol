// The speed limit of the game.
//
// The game slows a vehicle down in three places: the slowest wheel on the ground and a general limit
// in the air cap the speed in every physics step, and the physics engine gets a limit for every
// moving part. All of them are lifted together. The height limit is a different thing and stays.
#include "speedlimit.h"
#include <initializer_list>
#include "hook.h"
#include "uikit.h"

using namespace unity;

namespace {

const float kFree = 1000;       // metres per second; beyond this the physics are not reliable
const int kGameTab = 4;         // MainMenu.SETTINGS_TAB_GAME
const float kRowHeight = 0.75f;

bool g_limited = true;
char g_file[MAX_PATH];

Il2CppClass *g_tickClass, *g_bodyClass;
bool (*tickChanged)(void*, bool*, void*);
void (*tickSet)(void*, bool, void*);

struct { void *go, *tick, *label; Handles keep; bool open; } m;

// Replaces the limit in the configuration of the game for the duration of a call.
struct Lifted {
    float *limit = nullptr, old = 0;
    Lifted() {
        void* conf = g_limited ? nullptr : confObject();
        if (!conf) return;
        limit = &fld<float>(conf, CONF_MAX_AIR_SPEED);
        old = *limit;
        *limit = kFree;
    }
    ~Lifted() { if (limit) *limit = old; }
};

void (*o_Cap)(void*, void*, void*);
void h_Cap(void* vehicle, void* game, void* mi) {
    float& cap = fld<float>(vehicle, VEH_MAX_SPEED);
    if (g_limited) {
        // Coming from a lifted limit: brake from the present speed instead of from the lifted limit.
        void* conf = confObject();
        const float speed = fld<float>(vehicle, VEH_SPEED);
        if (conf && cap > 2 * fld<float>(conf, CONF_MAX_AIR_SPEED) && speed < cap) cap = speed;
        return o_Cap(vehicle, game, mi);
    }
    Lifted lifted;
    fld<float>(vehicle, VEH_SPEED_CAP) = kFree;     // the game sets it again in every step
    o_Cap(vehicle, game, mi);
}

void (*o_Activate)(void*, void*);
void h_Activate(void* vehicle, void* mi) {
    Lifted lifted;
    o_Activate(vehicle, mi);
}

void applyToBodies(void* game) {
    void *player = fld<void*>(game, GAME_PLAYER), *vehicle = player ? fld<void*>(player, PLAYER_VEHICLE) : nullptr;
    void *master = vehicle ? fld<void*>(vehicle, VEH_MASTER) : nullptr, *conf = confObject();
    if (!alive(master) || !conf) return;
    void* type = il2cpp_type_get_object(il2cpp_class_get_type(g_bodyClass));
    void* bodies = go_components(master, type, true, true, true, false, nullptr);
    for (int i = 0; i < arrLen(bodies); i++) body_setMaxSpeed(arrAt<void*>(bodies, i), g_limited ? fld<float>(conf, CONF_MAX_AIR_SPEED) : kFree);
}

bool build(void* menu) {
    void *tabs = fld<void*>(menu, MENU_TABS), *source = fld<void*>(menu, MENU_FUEL_TICK), *last = fld<void*>(menu, MENU_LAST_TICK);
    void* tab = arrLen(tabs) > kGameTab ? arrAt<void*>(tabs, kGameTab) : nullptr;
    if (!alive(tab) || !alive(source) || !alive(last)) return false;
    Vec3 at, p;
    tr_getPos(go_transform(comp_go(last)), &at);
    m.keep.clear();
    m.go = clone(comp_go(source), tab, "SpeedLimit");
    m.label = child(m.go, "Label");
    freeLabel(m.label);
    place(m.go, at.x, at.y - kRowHeight, at.z);
    m.tick = initElement(m.go, g_tickClass);
    for (void* o : {m.go, m.label, m.tick}) m.keep.add(o);
    // Keep the longer list centred.
    void* t = go_transform(tab);
    for (int i = 0, n = tr_count(t); i < n; i++) {
        void* row = tr_child(t, i);
        tr_getPos(row, &p);
        p.y += kRowHeight / 2;
        tr_setPos(row, &p);
    }
    m.open = false;
    return true;
}

}  // namespace

void speedLimitUpdate(void* game) {
    void* menu = fld<void*>(game, GAME_MENU);
    if (!menu || (!alive(m.go) && !build(menu))) return;
    const bool open = go_activeAll(m.go);
    if (open && !m.open) {
        setText(m.label, tr("Vehicle speed limit"));
        tickSet(m.tick, g_limited, nullptr);
    }
    m.open = open;
    bool on;
    if (!open || !tickChanged(m.tick, &on, nullptr) || on == g_limited) return;
    g_limited = on;
    WritePrivateProfileStringA("Game", "SpeedLimit", on ? "1" : "0", g_file);
    applyToBodies(game);
}

bool installSpeedLimit() {
    modFile(g_file, "MarsFirstQoL.ini");
    g_limited = GetPrivateProfileIntA("Game", "SpeedLimit", 1, g_file) != 0;
    g_tickClass = findClass("", "UITickbox");
    g_bodyClass = findClass("UnityEngine", "ArticulationBody");
    if (!g_tickClass || !g_bodyClass) { LOG("speed limit: missing classes"); return false; }
    bool ok = bindMethod(tickChanged, "", "UITickbox", "WasChanged", 1);
    ok &= bindMethod(tickSet, "", "UITickbox", "SetValue", 1);
    ok &= installHook(methodPtr("", "Vehicle", "ComputeVelocityAndCapSpeed", 1), (void*)h_Cap, (void**)&o_Cap);
    ok &= installHook(methodPtr("", "Vehicle", "Activate", 0), (void*)h_Activate, (void**)&o_Activate);
    return ok;
}
