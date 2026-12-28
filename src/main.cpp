// Entry point: a stand-in for version.dll that forwards all calls to the system library
// and starts the mod as soon as the il2cpp runtime of the game is ready.
#include <stdarg.h>
#include "node.h"
#include "offsets.h"
#include "hook.h"
#include "behaviour.h"
#include "ui.h"
#include "switcher.h"
#include "newparts.h"
#include "balance.h"
#include "canvas.h"
#include "mirror.h"
#include "speedhud.h"
#include "speedlimit.h"
#include "unity.h"
#ifdef DEBUG_SERVER
void debugStart();
#endif

// --- logging ------------------------------------------------------------------------------------

static char g_logPath[MAX_PATH];

void modFile(char* path, const char* name) {
    const char* slash = strrchr(g_logPath, '\\');
    snprintf(path, MAX_PATH, "%.*s%s", slash ? (int)(slash - g_logPath) + 1 : 0, g_logPath, name);
}

void logf_(const char* fmt, ...) {
    FILE* f = fopen(g_logPath, "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

// --- version.dll forwarding -----------------------------------------------------------------------

extern "C" void* g_versionFns[17];
void* g_versionFns[17];
#define STUB(n) \
    asm(".globl stub_" #n "\nstub_" #n ":\n\tjmp *g_versionFns+8*" #n "(%rip)\n");
STUB(0) STUB(1) STUB(2) STUB(3) STUB(4) STUB(5) STUB(6) STUB(7) STUB(8)
STUB(9) STUB(10) STUB(11) STUB(12) STUB(13) STUB(14) STUB(15) STUB(16)

static void forwardVersionDll() {
    static const char* names[17] = {
        "GetFileVersionInfoA", "GetFileVersionInfoByHandle", "GetFileVersionInfoExA", "GetFileVersionInfoExW",
        "GetFileVersionInfoSizeA", "GetFileVersionInfoSizeExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",
        "GetFileVersionInfoW", "VerFindFileA", "VerFindFileW", "VerInstallFileA", "VerInstallFileW",
        "VerLanguageNameA", "VerLanguageNameW", "VerQueryValueA", "VerQueryValueW"};
    char path[MAX_PATH];
    UINT n = GetSystemDirectoryA(path, MAX_PATH - 16);
    memcpy(path + n, "\\version.dll", 13);
    HMODULE real = LoadLibraryA(path);
    for (int i = 0; i < 17; i++) g_versionFns[i] = real ? (void*)GetProcAddress(real, names[i]) : nullptr;
}

// --- start-up -------------------------------------------------------------------------------------

static void startMod() {
    LOG("Mars First QoL " MOD_VERSION " starting");
    if (!unity::bind()) return;
    bindOffsets();
    if (g_missing) {
        LOG("This game version is not supported (%d missing fields). The mod stays off.", g_missing);
        return;
    }
    installSerializationHooks();
    installBehaviourHooks();
    bool uiOk = installUiHooks() && installSwitcherHooks() && installNewParts() && installCanvas() && installBalance() && installMirror() &&
                installSpeedHud() && installSpeedLimit();
    if (g_missing || !uiOk) {
        LOG("This game version is not supported (%d missing functions). The mod stays off.", g_missing);
        return;
    }
    if (!nodeInit()) return;
    enableHooks();
#ifdef DEBUG_SERVER
    debugStart();
#endif
}

static int (*o_il2cpp_init)(const char*);
static int h_il2cpp_init(const char* name) {
    int r = o_il2cpp_init(name);
    if (il2cppBind(GetModuleHandleA("GameAssembly.dll"))) startMod();
    return r;
}

typedef struct { USHORT len, max; PWSTR buf; } UStr;
typedef struct { ULONG flags; const UStr* full; const UStr* base; void* dll; ULONG size; } DllNotice;

static void CALLBACK onDll(ULONG reason, const DllNotice* data, void*) {
    static bool done = false;
    if (done || reason != 1 || !data->base || data->base->len != 16 * 2 || _wcsnicmp(data->base->buf, L"GameAssembly.dll", 16)) return;
    done = true;
    void* init = (void*)GetProcAddress((HMODULE)data->dll, "il2cpp_init");
    if (installHook(init, (void*)h_il2cpp_init, (void**)&o_il2cpp_init)) enableHooks();
    else LOG("could not hook il2cpp_init (%p)", init);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    forwardVersionDll();
    GetModuleFileNameA(self, g_logPath, MAX_PATH);
    char* slash = strrchr(g_logPath, '\\');
    strcpy(slash ? slash + 1 : g_logPath, "MarsFirstQoL.log");
    if (!GetModuleHandleA("UnityPlayer.dll")) return TRUE;  // loaded by some helper process
    DeleteFileA(g_logPath);
    typedef LONG(NTAPI * Register)(ULONG, void*, void*, void**);
    Register reg = (Register)(void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification");
    void* cookie;
    if (!reg || reg(0, (void*)onDll, nullptr, &cookie)) LOG("cannot watch library loading");
    return TRUE;
}
