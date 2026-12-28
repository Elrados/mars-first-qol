// Thin binding to the il2cpp runtime API exported by GameAssembly.dll.
#pragma once
#include "common.h"

typedef void Il2CppObject;
typedef void Il2CppClass;
typedef void Il2CppImage;
typedef void Il2CppType;
typedef void Il2CppString;
struct MethodInfo { void* ptr; };
struct FieldInfo;

struct Vec3 { float x, y, z; };
struct Vec2 { float x, y; };
struct Quat { float x, y, z, w; };
// il2cpp arrays
inline int arrLen(void* a) { return a ? (int)fld<uint64_t>(a, 0x18) : 0; }
template <typename T> inline T& arrAt(void* a, int i) { return ((T*)((char*)a + 0x20))[i]; }

struct Color { float r, g, b, a; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }

#define IL2CPP_API(X) \
    X(Il2CppObject*, domain_get, (void)) \
    X(void**, domain_get_assemblies, (void* domain, size_t* count)) \
    X(Il2CppImage*, assembly_get_image, (void* assembly)) \
    X(const char*, image_get_name, (Il2CppImage*)) \
    X(Il2CppClass*, class_from_name, (Il2CppImage*, const char* ns, const char* name)) \
    X(Il2CppClass*, class_get_nested_types, (Il2CppClass*, void** iter)) \
    X(const char*, class_get_name, (Il2CppClass*)) \
    X(Il2CppClass*, class_get_parent, (Il2CppClass*)) \
    X(MethodInfo*, class_get_methods, (Il2CppClass*, void** iter)) \
    X(MethodInfo*, class_get_method_from_name, (Il2CppClass*, const char*, int argc)) \
    X(const char*, method_get_name, (const MethodInfo*)) \
    X(uint32_t, method_get_param_count, (const MethodInfo*)) \
    X(FieldInfo*, class_get_field_from_name, (Il2CppClass*, const char*)) \
    X(FieldInfo*, class_get_fields, (Il2CppClass*, void** iter)) \
    X(const char*, field_get_name, (FieldInfo*)) \
    X(size_t, field_get_offset, (FieldInfo*)) \
    X(void, field_static_get_value, (FieldInfo*, void*)) \
    X(void, field_static_set_value, (FieldInfo*, void*)) \
    X(int32_t, class_instance_size, (Il2CppClass*)) \
    X(Il2CppType*, class_get_type, (Il2CppClass*)) \
    X(Il2CppObject*, type_get_object, (Il2CppType*)) \
    X(Il2CppClass*, object_get_class, (Il2CppObject*)) \
    X(Il2CppObject*, runtime_invoke, (const MethodInfo*, void* obj, void** args, Il2CppObject** exc)) \
    X(void, runtime_class_init, (Il2CppClass*)) \
    X(Il2CppObject*, object_new, (Il2CppClass*)) \
    X(Il2CppObject*, array_new, (Il2CppClass* element, uintptr_t length)) \
    X(Il2CppClass*, class_get_element_class, (Il2CppClass*)) \
    X(Il2CppString*, string_new, (const char* utf8)) \
    X(uint32_t, gchandle_new, (Il2CppObject*, bool pinned)) \
    X(void, gc_wbarrier_set_field, (Il2CppObject* obj, void** field, void* value)) \
    X(void, gchandle_free, (uint32_t handle)) \
    X(Il2CppObject*, gchandle_get_target, (uint32_t handle)) \
    X(void*, resolve_icall, (const char*))

#define X(ret, name, args) extern ret (*il2cpp_##name) args;
IL2CPP_API(X)
#undef X

bool il2cppBind(HMODULE gameAssembly);

// Find a class by name in any loaded assembly. "Outer.Inner" selects a nested class.
Il2CppClass* findClass(const char* ns, const char* name);
// Find a method including base classes, or null.
MethodInfo* findMethod(Il2CppClass* klass, const char* name, int argc);
// Native code address of a method; logs and marks the mod as incompatible if it is missing.
void* methodPtr(const char* ns, const char* klass, const char* name, int argc);
extern int g_missing;  // number of lookups that failed

bool classIs(Il2CppObject* obj, Il2CppClass* klass);  // exact class or subclass
