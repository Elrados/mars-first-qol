#include "unity.h"

namespace unity {

#define X(ret, name, sig, args) ret (*name) args;
UNITY_ICALLS(X)
#undef X

bool bind() {
    bool ok = true;
#define X(ret, name, sig, args) \
    if (!(name = (decltype(name))il2cpp_resolve_icall(sig))) { LOG("missing engine call %s", sig); ok = false; }
    UNITY_ICALLS(X)
#undef X
    return ok;
}

void* componentOf(void* go, Il2CppClass* klass) {
    if (!go || !klass) return nullptr;
    void* arr = go_components(go, il2cpp_type_get_object(il2cpp_class_get_type(klass)), true, false, true, false, nullptr);
    return arr && fld<uint64_t>(arr, 0x18) ? fld<void*>(arr, 0x20) : nullptr;
}

void utf8(void* s, char* out, int cap) {
    out[0] = 0;
    if (!s) return;
    int n = WideCharToMultiByte(CP_UTF8, 0, &fld<wchar_t>(s, 0x14), fld<int>(s, 0x10), out, cap - 1, nullptr, nullptr);
    out[n > 0 ? n : 0] = 0;
}

void* findChild(void* go, const char* path) {
    void* t = go ? go_transform(go) : nullptr;
    while (t && *path) {
        const char* end = strchr(path, '/');
        size_t len = end ? (size_t)(end - path) : strlen(path);
        void* next = nullptr;
        for (int i = 0, n = tr_count(t); i < n && !next; i++) {
            char name[128];
            void* c = tr_child(t, i);
            utf8(obj_name(c), name, sizeof name);
            if (strlen(name) == len && !memcmp(name, path, len)) next = c;
        }
        t = next;
        path += len + (end ? 1 : 0);
    }
    return t ? comp_go(t) : nullptr;
}

}  // namespace unity
