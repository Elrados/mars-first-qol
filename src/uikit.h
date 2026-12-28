// Helpers for building panels out of copies of the game's own controls.
#pragma once
#include "i18n.h"
#include "il2cpp.h"
#include "offsets.h"
#include "unity.h"

// Managed functions. Instance methods take the object first; all take a trailing MethodInfo (null).
extern void (*textSet)(void*, void*, void*);
extern void* (*textGet)(void*, void*);
extern bool (*buttonPressed)(void*, bool, void*);
extern void (*pushModal)(void*, void*);
extern void (*popModal)(void*);
extern void (*focusTopLeft)(void*);
extern bool (*hasFocus)(void*, void*);
extern void (*showPrompt)(void*, void*, float, void*);
extern bool (*getButtonUp)(int, bool, void*);
extern void (*playSubmit)(void*);
extern void (*playBack)(void*);
extern void* (*languageCode)(void*);
extern void (*hidePrompt)(void*, void*);
extern float (*unscaledDeltaTime)();

extern Il2CppClass *cText, *cButton, *cLocalize, *cControlText;

// The garbage collector does not see pointers stored in this library, so everything that is
// kept between frames needs a handle.
struct Handles {
    uint32_t h[64];
    int n = 0;
    void add(void* o) { if (o && n < 64) h[n++] = il2cpp_gchandle_new((Il2CppObject*)o, false); }
    void clear() { while (n) il2cpp_gchandle_free(h[--n]); }
};

enum { LIST_ITEMS = 0x10, LIST_SIZE = 0x18 };  // System.Collections.Generic.List
enum { ACTION_ACCEPT = 0x85, ACTION_CANCEL = 0x86 };

void* transformOf(void* go);
void* child(void* go, const char* path);
void setText(void* go, const char* s);
void place(void* go, float x, float y, float z);
void resize(void* go, float x, float y);
void* clone(void* go, void* parent, const char* name);
void freeLabel(void* go);                       // stop the game from overwriting the text of a copied label
void discard(void* go);
void* initElement(void* go, Il2CppClass* k);    // returns the component of that class, initialised

template <typename F> bool bindMethod(F& f, const char* ns, const char* cls, const char* name, int argc) {
    f = (F)methodPtr(ns, cls, name, argc);
    return f != nullptr;
}
void* confObject();                             // the game's global configuration, null while there is none
bool uikitBind();
