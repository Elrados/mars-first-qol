#include "il2cpp.h"

#define X(ret, name, args) ret (*il2cpp_##name) args;
IL2CPP_API(X)
#undef X

int g_missing = 0;

bool il2cppBind(HMODULE m) {
    bool ok = true;
#define X(ret, name, args)                                              \
    il2cpp_##name = (ret(*) args)(void*)GetProcAddress(m, "il2cpp_" #name); \
    if (!il2cpp_##name) { LOG("missing il2cpp export: %s", #name); ok = false; }
    IL2CPP_API(X)
#undef X
    return ok;
}

Il2CppClass* findClass(const char* ns, const char* name) {
    char outer[128];
    const char* dot = strchr(name, '.');
    size_t n = dot ? (size_t)(dot - name) : strlen(name);
    if (n >= sizeof outer) return nullptr;
    memcpy(outer, name, n);
    outer[n] = 0;
    size_t count = 0;
    void** asms = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &count);
    for (size_t i = 0; i < count; i++) {
        Il2CppClass* k = il2cpp_class_from_name(il2cpp_assembly_get_image(asms[i]), ns, outer);
        if (!k) continue;
        if (!dot) return k;
        void* it = nullptr;
        while (Il2CppClass* c = il2cpp_class_get_nested_types(k, &it))
            if (!strcmp(il2cpp_class_get_name(c), dot + 1)) return c;
    }
    return nullptr;
}

MethodInfo* findMethod(Il2CppClass* klass, const char* name, int argc) {
    return klass ? il2cpp_class_get_method_from_name(klass, name, argc) : nullptr;
}

void* methodPtr(const char* ns, const char* klass, const char* name, int argc) {
    MethodInfo* m = findMethod(findClass(ns, klass), name, argc);
    if (!m || !m->ptr) {
        LOG("missing method: %s.%s/%d", klass, name, argc);
        g_missing++;
        return nullptr;
    }
    return m->ptr;
}

bool classIs(Il2CppObject* obj, Il2CppClass* klass) {
    if (!obj || !klass) return false;
    for (Il2CppClass* k = il2cpp_object_get_class(obj); k; k = il2cpp_class_get_parent(k))
        if (k == klass) return true;
    return false;
}
