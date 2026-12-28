#include "uikit.h"

void (*textSet)(void*, void*, void*);
void* (*textGet)(void*, void*);
bool (*buttonPressed)(void*, bool, void*);
void (*pushModal)(void*, void*);
void (*popModal)(void*);
void (*focusTopLeft)(void*);
bool (*hasFocus)(void*, void*);
void (*showPrompt)(void*, void*, float, void*);
bool (*getButtonUp)(int, bool, void*);
void (*playSubmit)(void*);
void (*playBack)(void*);
void* (*languageCode)(void*);
void (*hidePrompt)(void*, void*);
float (*unscaledDeltaTime)();

Il2CppClass *cText, *cButton, *cLocalize, *cControlText;

void* transformOf(void* go) { return unity::go_transform(go); }
void* child(void* go, const char* path) { return unity::findChild(go, path); }
void setText(void* go, const char* s) {
    void* t = unity::componentOf(go, cText);
    if (t) textSet(t, il2cpp_string_new(s), nullptr);
}
void place(void* go, float x, float y, float z) { Vec3 p = {x, y, z}; unity::tr_setPos(transformOf(go), &p); }
void resize(void* go, float x, float y) { Vec3 s = {x, y, 1}; unity::tr_setScale(transformOf(go), &s); }
void* clone(void* go, void* parent, const char* name) {
    void* c = unity::obj_clone(go, transformOf(parent), false);
    unity::obj_setName(c, il2cpp_string_new(name));
    return c;
}
static void removeComponent(void* go, Il2CppClass* k) { if (void* c = unity::componentOf(go, k)) unity::obj_destroyNow(c, false); }
void freeLabel(void* go) { removeComponent(go, cLocalize); removeComponent(go, cControlText); }
void discard(void* go) {
    if (!unity::alive(go)) return;
    unity::obj_destroyNow(go, false);
}

// The game initialises its controls once at startup, so copies need it done by hand
// (after their children have their final names and before they are switched on).
void* initElement(void* go, Il2CppClass* k) {
    void* e = unity::componentOf(go, k);
    if (!e) return nullptr;
    MethodInfo* init = findMethod(k, "Init", 0);
    if (init) ((void (*)(void*, void*))init->ptr)(e, init);
    return e;
}

bool uikitBind() {
    cText = findClass("TMPro", "TMP_Text");
    cButton = findClass("", "UIButton");
    cLocalize = findClass("I2.Loc", "Localize");
    cControlText = findClass("", "ControlTextBehaviour");
    if (!cText || !cButton || !cLocalize || !cControlText) return false;
    unscaledDeltaTime = (decltype(unscaledDeltaTime))il2cpp_resolve_icall("UnityEngine.Time::get_unscaledDeltaTime()");
    bool ok = unscaledDeltaTime != nullptr;
    ok &= bindMethod(textSet, "TMPro", "TMP_Text", "set_text", 1);
    ok &= bindMethod(textGet, "TMPro", "TMP_Text", "get_text", 0);
    ok &= bindMethod(buttonPressed, "", "UIButton", "Pressed", 1);
    ok &= bindMethod(pushModal, "", "UIController", "PushModal", 1);
    ok &= bindMethod(popModal, "", "UIController", "PopModal", 0);
    ok &= bindMethod(focusTopLeft, "", "UIController", "FocusTopLeftElem", 0);
    ok &= bindMethod(hasFocus, "", "UIElement", "HasFocus", 0);
    ok &= bindMethod(showPrompt, "", "InputPrompt", "ShowText", 2);
    ok &= bindMethod(hidePrompt, "", "InputPrompt", "Hide", 0);
    ok &= bindMethod(getButtonUp, "", "Control", "GetButtonUp", 2);
    ok &= bindMethod(playSubmit, "", "Audio", "PlayUISubmit", 0);
    ok &= bindMethod(playBack, "", "Audio", "PlayUIBack", 0);
    MethodInfo* lang = findMethod(findClass("I2.Loc", "LocalizationManager"), "get_CurrentLanguageCode", 0);
    languageCode = lang ? (decltype(languageCode))lang->ptr : nullptr;
    return ok;
}
