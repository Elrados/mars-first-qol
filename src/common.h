// Shared helpers: logging and raw field access.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// Path of a file next to the library, at most MAX_PATH characters.
void modFile(char* path, const char* name);
void logf_(const char* fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
#define LOG(...) logf_(__VA_ARGS__)

// Read or write a field of a managed object by byte offset.
template <typename T> inline T& fld(void* obj, int off) { return *(T*)((char*)obj + off); }

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
