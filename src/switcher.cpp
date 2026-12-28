// Quick design switcher: F1 while driving opens a list of the saved designs, choosing one
// replaces the vehicle on the spot. It takes the same steps as loading the design in the
// vehicle editor and leaving it again, just without going there.
#include "balance.h"
#include "newparts.h"
#include "mirror.h"
#include "speedlimit.h"
#include "switcher.h"
#include "hook.h"
#include "node.h"
#include "uikit.h"
#include <initializer_list>

#ifdef DEBUG_SERVER
void debugPump();
extern int g_frames, g_fixed;
#endif

namespace {

enum { STATE_DRIVING = 1 };
enum { CLASS_STATICS = 0xb8 };
enum { KEY_1 = 28, KEY_F1 = 64 };

bool (*getKeyDown)(int key, bool evenIfFrozen, void*);
void (*setPointerVisible)(bool mouse, bool gamepad, void*);
void* (*actionString)(int action, void*);
void (*playError)(void*);
void (*audioStop)(void* instance, void*);
void (*clearInputs)(void* vehicle, void*);
void* (*partCountsOf)(void* tree, void*);
bool (*checkPartCounts)(void* ed, void* game, void* counts, int* cost, bool* locked, void*);
void (*purchaseParts)(void* ed, void* game, void* counts, void*);
bool (*loadDesign)(void* ed, void* game, int slot, void*);
void* (*editedTree)(void* ed, void*);
void* (*copyTree)(void* node, void*);
void (*recreateVehicle)(void* game, void* tree, bool randomMove, void*);
void (*saveGame)(void* game, int slot, void*);
void* (*gridAdd)(void*, void*);
void (*gridClear)(void*, void*);
void (*gridSelect)(void*, int, void*);
void (*gridShow)(void*, void*);
bool (*gridPressed)(void*, int*, void*);
void (*cardInit)(void*, void*);
void (*cardSetSlot)(void*, int, void*);
void (*cardSetTexture)(void*, void* texture, bool empty, void*);

Il2CppClass *cGrid, *cCard, *cControl;

const int kMaxCards = 256;

struct Browser {
    void* go = nullptr;         // root of the panel
    void *grid, *status, *bg, *title;
    void* game = nullptr;
    bool open = false;
    int count = 0;
    int slots[kMaxCards];       // save slot (from 1) of every card
    int confirm = 0;            // slot whose purchase waits for a second press
    int shown = -1;             // card the status line belongs to
    int loaded = 0;             // slot loaded last
    bool unsaved = false;       // the current vehicle is not among the saved designs
} b;

Handles g_handles;
bool g_blocked = false;         // the tutorial does not allow the editor right now
bool g_holdsPause = false;
bool* g_frozen = nullptr;       // Control.inputFrozen while this mod has set it

void* listItem(void* list, int i) { return arrAt<void*>(fld<void*>(list, LIST_ITEMS), i); }
void* infoOf(int slot) { return listItem(fld<void*>(fld<void*>(b.game, GAME_EDITOR), ED_INFOS), slot - 1); }
void* vehicleOf(void* game) {
    void* player = fld<void*>(game, GAME_PLAYER);
    return player ? fld<void*>(player, PLAYER_VEHICLE) : nullptr;
}

// --- panel ------------------------------------------------------------------------------------------

bool build(void* game) {
    void* source = unity::comp_go(unity::tr_parent(transformOf(unity::comp_go(fld<void*>(fld<void*>(game, GAME_EDITOR), ED_GRID)))));
    void* modal = fld<void*>(fld<void*>(game, GAME_MODAL), MODAL_GO);
    if (!source || !modal) return false;
    // Copy it while it is switched off, so that nothing starts before it is complete.
    bool wasOn = unity::go_active(source);
    unity::go_setActive(source, false);
    void* go = clone(source, unity::comp_go(unity::tr_parent(transformOf(modal))), "QoL Switcher");
    unity::go_setActive(source, wasOn);

    discard(child(go, "BillOfMaterials"));
    void* grid = child(go, "SavedVehicleGrid");
    while (void* card = child(grid, "Item(Clone)")) discard(card);
    b.go = go;
    b.bg = child(go, "BG");
    b.title = child(go, "Title");
    freeLabel(b.title);
    b.status = clone(b.title, go, "Status");
    void* dim = clone(child(modal, "DimOverlay"), go, "DimOverlay");
    place(dim, 0, 0, -18);
    b.grid = initElement(grid, cGrid);
    if (!b.grid || !b.bg || !b.title) return false;
    g_handles.clear();
    for (void* o : {b.go, b.bg, b.title, b.status, b.grid}) g_handles.add(o);
    LOG("design switcher created");
    return true;
}

bool samePartCounts(void* a, void* c) {  // arrays of { int part, int count }
    int n = arrLen(a);
    if (n != arrLen(c)) return false;
    for (int i = 0; i < n; i++) {
        bool found = false;
        for (int k = 0; k < n && !found; k++) found = arrAt<uint64_t>(a, i) == arrAt<uint64_t>(c, k);
        if (!found) return false;
    }
    return true;
}

// Fills the list and returns the card that looks like the current vehicle (or 0).
int fill() {
    void* ed = fld<void*>(b.game, GAME_EDITOR);
    void* infos = fld<void*>(ed, ED_INFOS);
    void* current = partCountsOf(fld<void*>(vehicleOf(b.game), VEH_ROOT), nullptr);
    int selected = 0;
    b.count = 0;
    b.unsaved = true;
    gridClear(b.grid, nullptr);
    for (int i = 0; infos && i < fld<int>(infos, LIST_SIZE) && b.count < kMaxCards; i++) {
        void* info = listItem(infos, i);
        void* original = info ? fld<void*>(info, INFO_BUTTON) : nullptr;
        if (!original || fld<bool>(original, CARD_EMPTY)) continue;
        void* card = unity::componentOf(gridAdd(b.grid, nullptr), cCard);
        cardInit(card, nullptr);
        cardSetSlot(card, i + 1, nullptr);
        cardSetTexture(card, fld<void*>(original, CARD_TEXTURE), false, nullptr);
        fld<void*>(card, CARD_TEXTURE) = nullptr;  // the picture still belongs to the editor
        void* name = fld<void*>(info, INFO_NAME);
        textSet(fld<void*>(card, CARD_TITLE), name ? name : il2cpp_string_new(""), nullptr);
        // Several designs can consist of the same parts, prefer the one loaded last.
        if ((b.unsaved || b.loaded == i + 1) && samePartCounts(current, fld<void*>(info, INFO_PARTS))) {
            b.unsaved = false;
            selected = b.count;
        }
        b.slots[b.count++] = i + 1;
    }
    return selected;
}

void layout() {
    int columns = clampi(b.count, 3, 4), rows = b.count > columns ? 2 : 1;
    void* grid = unity::comp_go(b.grid);
    float left = -7.125f, top = 4.625f, height = rows * 3.0f;  // as in the editor
    bool scrolls = b.count > columns * rows;
    float width = columns * 3 + (scrolls ? 0.25f : 0);
    fld<int>(b.grid, GRID_COLUMNS) = columns;
    fld<int>(b.grid, GRID_MAX_ROWS) = rows;
    resize(child(grid, "BG"), width, height);
    place(child(grid, "BG"), left + width / 2, top - height / 2, -22.5f);
    unity::go_setActive(child(grid, "ScrollbarBG"), scrolls);
    unity::go_setActive(child(grid, "Scrollbar"), scrolls);
    resize(child(grid, "ScrollbarBG"), 0.25f, height);
    place(child(grid, "ScrollbarBG"), left + width - 0.125f, top - height / 2, -23);
    place(child(grid, "Scrollbar"), left + width - 0.125f, top - height / 2, -23.5f);
    float panelTop = top + 0.875f, panelBottom = top - height - 1.0f;
    resize(b.bg, width + 0.75f, panelTop - panelBottom);
    place(b.bg, left + width / 2, (panelTop + panelBottom) / 2, -22);
    place(b.title, left, top + 0.2f, -23);
    place(b.status, left, top - height - 0.62f, -23);
    place(b.go, -(left + width / 2), -(panelTop + panelBottom) / 2, -6);
}

// What choosing a design would mean.
enum Verdict { READY, BUY, TOO_EXPENSIVE, UNDISCOVERED, INCOMPATIBLE };
Verdict judge(int slot, int* cost) {
    void *ed = fld<void*>(b.game, GAME_EDITOR), *player = fld<void*>(b.game, GAME_PLAYER), *info = infoOf(slot);
    *cost = 0;
    if (!fld<bool>(info, INFO_COMPATIBLE)) return INCOMPATIBLE;
    void* parts = fld<void*>(info, INFO_PARTS);
    bool locked = false;
    if (!parts || checkPartCounts(ed, b.game, parts, cost, &locked, nullptr)) return READY;
    if (fld<bool>(player, PLAYER_NO_PART_COST) && (!locked || fld<bool>(player, PLAYER_ALL_UNLOCKED))) return READY;
    if (locked) return UNDISCOVERED;
    return *cost > fld<int>(player, PLAYER_MONEY) ? TOO_EXPENSIVE : BUY;
}

void showStatus(int card) {
    int cost;
    char s[256];
    Verdict v = judge(b.slots[card], &cost);
    int money = fld<int>(fld<void*>(b.game, GAME_PLAYER), PLAYER_MONEY);
    if (v == INCOMPATIBLE) snprintf(s, sizeof s, "%s", tr("Made with an incompatible game version"));
    else if (v == UNDISCOVERED) snprintf(s, sizeof s, "%s", tr("Contains parts you have not discovered yet"));
    else if (v == TOO_EXPENSIVE) snprintf(s, sizeof s, tr("Missing parts cost %d, you have %d"), cost, money);
    else if (v == BUY && b.confirm == b.slots[card]) snprintf(s, sizeof s, tr("Choose again to buy the parts for %d"), cost);
    else if (v == BUY) snprintf(s, sizeof s, tr("Missing parts will be bought for %d"), cost);
    else if (b.unsaved) snprintf(s, sizeof s, "%s", tr("Current vehicle is not saved (undo in the editor)"));
    else s[0] = 0;
    setText(b.status, s);
    b.shown = card;
}

void openBrowser(void* game) {
    if (!unity::alive(b.go) && !build(game)) return;
    b.game = game;
    b.confirm = 0;
    int selected = fill();
    layout();
    unity::go_setActive(b.go, true);
    setText(b.title, b.count ? tr("Switch vehicle") : tr("No saved designs yet"));
    setText(b.status, b.count ? "" : tr("Save one in the vehicle editor first"));
    pushModal(transformOf(b.go), nullptr);
    if (b.count) {
        gridSelect(b.grid, selected, nullptr);
        gridShow(b.grid, nullptr);
        showStatus(selected);
    }
    char accept[128], back[128], prompt[512];
    unity::utf8(actionString(ACTION_ACCEPT, nullptr), accept, sizeof accept);
    unity::utf8(actionString(ACTION_CANCEL, nullptr), back, sizeof back);
    snprintf(prompt, sizeof prompt, "%s %s  %s %s", accept, tr("Load"), back, tr("Close"));
    showPrompt(fld<void*>(game, GAME_PROMPT), il2cpp_string_new(prompt), 0, nullptr);
    b.open = true;
}

void closeBrowser() {
    if (!b.open) return;
    b.open = false;
    popModal(nullptr);
    unity::go_setActive(b.go, false);
    hidePrompt(fld<void*>(b.game, GAME_PROMPT), nullptr);
}

// --- switching --------------------------------------------------------------------------------------

bool switchTo(int slot) {
    void* game = b.game;
    void* ed = fld<void*>(game, GAME_EDITOR);
    // The editor may still hold the vehicle of its last visit. Give it the current one, as it
    // would get when opened: loading then puts exactly this vehicle on the undo history.
    if (void* old = fld<void*>(ed, ED_TREE))
        for (int off : {NODE_GO, NODE_CONFLICT_GO})
            if (unity::alive(fld<void*>(old, off))) unity::obj_destroy(fld<void*>(old, off), 0);
    void* now = copyTree(fld<void*>(vehicleOf(game), VEH_ROOT), nullptr);
    il2cpp_gc_wbarrier_set_field(ed, &fld<void*>(ed, ED_TREE), now);
    bool ok = loadDesign(ed, game, slot, nullptr);
    if (void* sound = fld<void*>(ed, ED_ASSEMBLE_AUDIO)) audioStop(sound, nullptr);
    fld<bool>(ed, ED_DIRTY) = false;
    if (!ok) return false;
    recreateVehicle(game, editedTree(ed, nullptr), false, nullptr);
    saveGame(game, 0, nullptr);  // autosave, as after leaving the editor
    return true;
}

void choose(int card) {
    int slot = b.slots[card], cost;
    Verdict v = judge(slot, &cost);
    if (v == BUY && b.confirm != slot) {
        b.confirm = slot;
        showStatus(card);
        playSubmit(nullptr);
        return;
    }
    if (v != READY && v != BUY) {
        showStatus(card);
        playError(nullptr);
        return;
    }
    if (v == BUY) purchaseParts(fld<void*>(b.game, GAME_EDITOR), b.game, fld<void*>(infoOf(slot), INFO_PARTS), nullptr);
    if (switchTo(slot)) {
        b.loaded = slot;
        playSubmit(nullptr);
        closeBrowser();
    } else {
        LOG("design %d could not be loaded", slot);
        setText(b.status, tr("This design could not be loaded"));
        playError(nullptr);
    }
}

void updateBrowser() {
    if (getKeyDown(KEY_F1, false, nullptr) || getButtonUp(ACTION_CANCEL, false, nullptr)) {
        playBack(nullptr);
        closeBrowser();
        return;
    }
    if (!b.count) return;
    for (int digit = 1; digit <= 9; digit++) {
        if (!getKeyDown(KEY_1 + digit - 1, false, nullptr)) continue;
        for (int i = 0; i < b.count; i++) {
            if (b.slots[i] != digit) continue;
            gridSelect(b.grid, i, nullptr);
            gridShow(b.grid, nullptr);
            b.shown = i;
            choose(i);
            return;
        }
    }
    int card = fld<int>(b.grid, GRID_SELECTED);
    if (card >= 0 && card < b.count && card != b.shown) {
        b.confirm = 0;
        showStatus(card);
    }
    if (gridPressed(b.grid, &card, nullptr) && card >= 0 && card < b.count) choose(card);
}

bool mayOpen(void* game) {
    void *vehicle = vehicleOf(game), *modal = fld<void*>(game, GAME_MODAL);
    return fld<int>(game, GAME_STATE) == STATE_DRIVING && fld<int>(game, GAME_NEXT_STATE) == STATE_DRIVING && !g_blocked &&
           vehicle && fld<void*>(vehicle, VEH_ROOT) && !fld<void*>(vehicle, VEH_EXCLUSIVE_INPUT) &&
           !fld<bool>(modal, MODAL_ACTIVE) && !fld<bool>(modal, MODAL_MANUAL);
}

// --- hooks ------------------------------------------------------------------------------------------

void (*o_UpdateState)(void*, void*);
void h_UpdateState(void* game, void* mi) {
    if (b.open && (b.game != game || !unity::alive(b.go) || fld<int>(game, GAME_STATE) != STATE_DRIVING)) b.open = false;
    bool wasOpen = b.open;
    if (!b.open) {
        g_blocked = false;  // set again by the call below while it applies
        o_UpdateState(game, mi);
        if (mayOpen(game) && getKeyDown(KEY_F1, false, nullptr)) {
            playSubmit(nullptr);
            openBrowser(game);
        }
    } else {
        // While the list is open nothing else reacts to input.
        updateBrowser();
    }
    if (!b.open && !wasOpen) return;
    if (b.open) setPointerVisible(true, true, nullptr);
    // Also in the frame that closes the list: the key that did it may mean something while
    // driving (the number keys select the control channel).
    if (void* vehicle = vehicleOf(game)) clearInputs(vehicle, nullptr);
    // The rest of this frame treats the list like one of the game's own message boxes: the
    // camera stands still and single player games pause.
    fld<bool>(fld<void*>(game, GAME_MODAL), MODAL_ACTIVE) = true;
    g_holdsPause = true;
    bool* frozen = &fld<bool>(fld<void*>(cControl, CLASS_STATICS), CONTROL_FROZEN);
    if (!*frozen) *(g_frozen = frozen) = true;
}

void releaseInput() {
    if (g_frozen) *g_frozen = false;
    g_frozen = nullptr;
}

void (*o_GameUpdate)(void*, void*);
void h_GameUpdate(void* game, void* mi) {
#ifdef DEBUG_SERVER
    g_frames++;
    debugPump();
#endif
    releaseInput();  // only needed here if the previous frame was cut short by an error
    if (g_holdsPause) {
        g_holdsPause = false;
        if (void* modal = fld<void*>(game, GAME_MODAL)) fld<bool>(modal, MODAL_ACTIVE) = false;
    }
    o_GameUpdate(game, mi);
    releaseInput();
    newPartsUpdate(game);
    balanceUpdate(game);
    mirrorUpdate(game);
    speedLimitUpdate(game);
}

bool (*o_TutorialPrompt)(void*, void*, void*, void*, void*, void*, void*, void*, bool*, void*);
bool h_TutorialPrompt(void* a, void* game, void* c, void* d, void* e, void* f, void* g, void* h, bool* blocked, void* mi) {
    bool r = o_TutorialPrompt(a, game, c, d, e, f, g, h, blocked, mi);
    g_blocked = *blocked;
    return r;
}

#ifdef DEBUG_SERVER
void (*o_GameFixed)(void*, void*);
void h_GameFixed(void* self, void* mi) { g_fixed++; o_GameFixed(self, mi); }
#endif

}  // namespace

bool installSwitcherHooks() {
    cGrid = findClass("", "UIGrid");
    cCard = findClass("", "UISavedVehicleButton");
    cControl = findClass("", "Control");
    if (!cGrid || !cCard || !cControl) { LOG("missing design list classes"); return false; }
    bool ok = true;
    ok &= bindMethod(getKeyDown, "", "Control", "GetKeyDown", 2);
    ok &= bindMethod(setPointerVisible, "", "Control", "SetPointerVisible", 2);
    ok &= bindMethod(actionString, "", "Control", "GetActionString", 1);
    ok &= bindMethod(playError, "", "Audio", "PlayUIError", 0);
    ok &= bindMethod(audioStop, "", "Audio.Instance", "StopImmediate", 0);
    ok &= bindMethod(clearInputs, "", "Vehicle", "ClearPhysicalInputs", 0);
    ok &= bindMethod(partCountsOf, "", "Vehicle", "ComputePartCounts", 1);
    ok &= bindMethod(checkPartCounts, "", "VehicleEditor", "CheckPartCounts", 4);
    ok &= bindMethod(purchaseParts, "", "VehicleEditor", "PurchaseNeededParts", 2);
    ok &= bindMethod(loadDesign, "", "VehicleEditor", "LoadSavedVehicle", 2);
    ok &= bindMethod(editedTree, "", "VehicleEditor", "GetVehicleTree", 0);
    ok &= bindMethod(copyTree, "", "Vehicle.Node", "Copy", 0);
    ok &= bindMethod(recreateVehicle, "", "Game", "RecreateMainPlayerVehicle", 2);
    ok &= bindMethod(saveGame, "", "Game", "SaveGame", 1);
    ok &= bindMethod(gridAdd, "", "UIGrid", "AddItem", 0);
    ok &= bindMethod(gridClear, "", "UIGrid", "Clear", 0);
    ok &= bindMethod(gridSelect, "", "UIGrid", "SelectItem", 1);
    ok &= bindMethod(gridShow, "", "UIGrid", "UpdateShownItems", 0);
    ok &= bindMethod(gridPressed, "", "UIGrid", "ItemWasPressed", 1);
    ok &= bindMethod(cardInit, "", "UISavedVehicleButton", "Init", 0);
    ok &= bindMethod(cardSetSlot, "", "UISavedVehicleButton", "SetSlot", 1);
    ok &= bindMethod(cardSetTexture, "", "UISavedVehicleButton", "SetTexture", 2);

    // Both numbers are compared at once.
    FieldInfo *id = il2cpp_class_get_field_from_name(findClass("", "Contracts.PartAndCount"), "partId"),
              *count = il2cpp_class_get_field_from_name(findClass("", "Contracts.PartAndCount"), "count");
    ok &= id && count && il2cpp_field_get_offset(id) == 0x10 && il2cpp_field_get_offset(count) == 0x14;

    ok &= installHook(methodPtr("", "Game", "UpdateState", 0), (void*)h_UpdateState, (void**)&o_UpdateState);
    ok &= installHook(methodPtr("", "Game", "Update", 0), (void*)h_GameUpdate, (void**)&o_GameUpdate);
    ok &= installHook(methodPtr("", "ModalMessage", "ShowTutorialInputPromptDriving", 8), (void*)h_TutorialPrompt, (void**)&o_TutorialPrompt);
#ifdef DEBUG_SERVER
    installHook(methodPtr("", "Game", "FixedUpdate", 0), (void*)h_GameFixed, (void**)&o_GameFixed);
#endif
    return ok;
}
