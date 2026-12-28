// Test server for development builds only (never part of the released DLL).
// Accepts one command per line on 127.0.0.1 and runs it on the game's main thread.
#ifdef DEBUG_SERVER
#include "symmetry.h"
extern float g_mirrorTime;
extern int g_mirrorFrames;
void mirrorDebugAxis(int i, bool on, int offset);
void* mirrorDebugAdd(void* ed, void* game, int id, bool onlyOnce);
void* mirrorDebugPut(void* ed, void* game, void* parent, int parentPoint, int own, int angle, int id);
void mirrorDebugCheck(void* ed, void (*out)(const char*, ...));
#include <winsock2.h>
#include <stdlib.h>
#include <string>
#include "node.h"
#include "unity.h"

static std::string g_cmd, g_reply;
static volatile LONG g_state = 0;  // 0 idle, 1 command waiting, 2 reply ready

// Calls fn with the same bits in integer and float registers, so any signature works.
extern "C" uint64_t dbgCall(void* fn, const uint64_t* args, double* xmm0);
asm(R"(
.globl dbgCall
dbgCall:
    push %rbp
    mov %rsp, %rbp
    push %rsi
    push %rdi
    sub $0x60, %rsp
    mov %rcx, %rax
    mov %rdx, %rsi
    mov %r8, %rdi
    mov 32(%rsi), %r10
    mov %r10, 0x20(%rsp)
    mov 40(%rsi), %r10
    mov %r10, 0x28(%rsp)
    mov 48(%rsi), %r10
    mov %r10, 0x30(%rsp)
    mov 56(%rsi), %r10
    mov %r10, 0x38(%rsp)
    mov (%rsi), %rcx
    mov 8(%rsi), %rdx
    mov 16(%rsi), %r8
    mov 24(%rsi), %r9
    movq %rcx, %xmm0
    movq %rdx, %xmm1
    movq %r8, %xmm2
    movq %r9, %xmm3
    call *%rax
    movsd %xmm0, (%rdi)
    add $0x60, %rsp
    pop %rdi
    pop %rsi
    pop %rbp
    ret
)");

static void out(const char* fmt, ...) {
    char b[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    g_reply += b;
}

static void tree(void* t, int depth, int max) {
    char name[128];
    void* go = unity::comp_go(t);
    unity::utf8(unity::obj_name(go), name, sizeof name);
    if (!go) return;
    Vec3 p, s;
    unity::tr_getPos(t, &p);
    unity::tr_getScale(t, &s);
    out("%*s%s%s go=0x%p pos=%.3f,%.3f,%.3f scale=%.3f,%.3f,%.3f [", depth * 2, "", unity::go_active(go) ? "" : "-", name, go, p.x, p.y, p.z, s.x, s.y, s.z);
    static void* compType = il2cpp_type_get_object(il2cpp_class_get_type(findClass("UnityEngine", "Component")));
    void* arr = unity::go_components(go, compType, true, false, true, false, nullptr);
    for (int i = 1; i < arrLen(arr); i++) {
        void* c = arrAt<void*>(arr, i);
        if (c) out("%s:0x%p ", il2cpp_class_get_name(il2cpp_object_get_class(c)), c);
    }
    out("]\n");
    if (depth < max)
        for (int i = 0, n = unity::tr_count(t); i < n; i++) tree(unity::tr_child(t, i), depth + 1, max);
}

extern struct ForcedInput { void* node; uint32_t input; } g_forced[32];

// Adds a part to the first free attachment point of a node.
static void* attachPart(void* parent, int partId, int slot) {
    void* so = nullptr;
    ((bool (*)(int, void**, void*))methodPtr("", "PartSO", "Find", 2))(partId, &so, nullptr);
    void* slots = fld<void*>(parent, NODE_CHILDREN);
    if (slot <= 0) slot = slot < 0 ? 0 : 1;  // -1: include the first point
    while (slot < arrLen(slots) && arrAt<void*>(slots, slot)) slot++;
    if (!so || slot >= arrLen(slots)) return nullptr;
    void* node = il2cpp_object_new(il2cpp_object_get_class(parent));
    Il2CppClass* binding = il2cpp_class_get_element_class(il2cpp_object_get_class(fld<void*>(parent, NODE_BINDINGS)));
    fld<int>(node, NODE_PART_ID) = partId;
    fld<void*>(node, NODE_BINDINGS) = il2cpp_array_new(binding, arrLen(fld<void*>(so, SO_ACTIONS)));
    fld<void*>(node, NODE_CHILDREN) = il2cpp_array_new(il2cpp_object_get_class(parent), arrLen(fld<void*>(so, SO_ATTACHMENTS)));
    fld<void*>(node, NODE_ATTACHMENTS) = fld<void*>(so, SO_ATTACHMENTS);
    fld<void*>(node, NODE_PARENT) = parent;
    fld<int>(node, NODE_PARENT_INDEX) = slot;
    arrAt<void*>(slots, slot) = node;
    return node;
}

// Writes the edited vehicle to a buffer the way save files do and loads it back.
static void reloadVehicle(void* editor, void* game) {
    static void* buf = nullptr;
    if (!buf) {
        buf = il2cpp_object_new(findClass("", "MemBuf"));
        il2cpp_gchandle_new(buf, false);
        ((void (*)(void*, void*))methodPtr("", "MemBuf", ".ctor", 0))(buf, nullptr);
    }
    fld<int>(buf, BUF_LEN) = fld<int>(buf, BUF_POS) = 0;
    ((void (*)(void*, void*, void*, void*))methodPtr("", "Vehicle.Node", "WriteVehicleSave", 2))(fld<void*>(editor, ED_TREE), buf, il2cpp_string_new("test"), nullptr);
    out("%d bytes, ", fld<int>(buf, BUF_LEN));
    fld<int>(buf, BUF_POS) = 0;
    void* name = nullptr;
    bool ok = ((bool (*)(void*, void*, void*, void**, void*))methodPtr("", "VehicleEditor", "LoadVehicleFromBuf", 3))(editor, game, buf, &name, nullptr);
    out("loaded=%d\n", ok);
}

// Every node of a vehicle: index, address, part id, kind, part object, stored settings.
static int dumpNodes(void* node, int index) {
    if (!node) return index;
    out("%d 0x%p %d %d 0x%p", index++, node, fld<int>(node, NODE_PART_ID), nodeKind(node), fld<void*>(node, NODE_PART));
    for (int i = 0; i < kMaxParams; i++) out(" %d", ext(node)->v[i]);
    out("\n");
    void* ch = fld<void*>(node, NODE_CHILDREN);
    for (int i = 0; i < arrLen(ch); i++) index = dumpNodes(arrAt<void*>(ch, i), index);
    return index;
}

static void run(char* line) {
    char* a[16];
    int n = 0;
    for (char* p = strtok(line, " \r\n"); p && n < 16; p = strtok(nullptr, " \r\n")) a[n++] = p;
    if (!n) return;
    auto num = [&](int i) { return i < n ? strtoull(a[i], nullptr, 0) : 0; };
    auto ns = [&](int i) { return strcmp(a[i], "-") ? a[i] : ""; };
    std::string c = a[0];
    if ((c == "class" || c == "method" || c == "statics" || c == "find") && (n < 3 || !findClass(ns(1), a[2]))) { out("0 no such class\n"); return; }
    if (c == "class") out("0x%p\n", findClass(ns(1), a[2]));
    else if (c == "classof") out("%s\n", num(1) ? il2cpp_class_get_name(il2cpp_object_get_class((void*)num(1))) : "null");
    else if (c == "method") { MethodInfo* m = findMethod(findClass(ns(1), a[2]), a[3], (int)num(4)); out("0x%p\n", m ? m->ptr : nullptr); }
    else if (c == "statics") out("0x%p\n", fld<void*>(findClass(ns(1), a[2]), 0xb8));
    else if (c == "icall") { std::string s = a[1]; for (int i = 2; i < n; i++) s += std::string(" ") + a[i]; out("0x%p\n", il2cpp_resolve_icall(s.c_str())); }
    else if (c == "find") {  // all loaded objects of a class, including inactive ones
        static MethodInfo* all = findMethod(findClass("UnityEngine", "Resources"), "FindObjectsOfTypeAll", 1);
        void* type = il2cpp_type_get_object(il2cpp_class_get_type(findClass(ns(1), a[2])));
        void* exc = nullptr;
        void* args[1] = {type};
        void* arr = all ? il2cpp_runtime_invoke(all, nullptr, args, &exc) : nullptr;
        out("%d%s\n", arrLen(arr), all ? "" : " (method stripped)");
        for (int i = 0; i < arrLen(arr); i++) out("0x%p\n", arrAt<void*>(arr, i));
    }
    else if (c == "tree") tree(unity::go_transform((void*)num(1)), 0, n > 2 ? (int)num(2) : 3);
    else if (c == "peek") { uint8_t* p = (uint8_t*)num(1); for (uint64_t i = 0; i < num(2); i++) out("%02x", p[i]); out("\n"); }
    else if (c == "poke") { uint8_t* p = (uint8_t*)num(1); for (char* h = a[2]; h[0] && h[1]; h += 2) { char b[3] = {h[0], h[1], 0}; *p++ = (uint8_t)strtoul(b, nullptr, 16); } out("ok\n"); }
    else if (c == "str") { char b[1024]; unity::utf8((void*)num(1), b, sizeof b); out("%s\n", b); }
    else if (c == "newstr") { std::string s; for (int i = 1; i < n; i++) s += (i > 1 ? " " : "") + std::string(a[i]); out("0x%p\n", il2cpp_string_new(s.c_str())); }
    else if (c == "call") {
        uint64_t args[8] = {};
        for (int i = 2; i < n && i < 10; i++) {
            if (a[i][0] == 'f') { float f = (float)atof(a[i] + 1); memcpy(&args[i - 2], &f, 4); }
            else args[i - 2] = num(i);
        }
        double x = 0;
        uint64_t r = dbgCall((void*)num(1), args, &x);
        float f;
        memcpy(&f, &x, 4);
        out("0x%llx %g\n", (unsigned long long)r, f);
    }
    else if (c == "kind") out("%d tuned=%d\n", nodeKind((void*)num(1)), nodeIsTuned((void*)num(1)));
    else if (c == "set") { nodeSet((void*)num(1), nodeKind((void*)num(1)), (int)num(2), atoi(a[3])); out("%d\n", nodeGet((void*)num(1), nodeKind((void*)num(1)), (int)num(2))); }
    else if (c == "get") { for (int i = 0; i < kMaxParams; i++) out("%d ", ext((void*)num(1))->v[i]); out("\n"); }
    else if (c == "rt") { Runtime& r = ext((void*)num(1))->rt; out("vel=%g goal=%g timer=%g level=%g dir=%g hasGoal=%d on=%d out=%d phase=%d ret=%d started=%d\n", r.vel, r.goal, r.timer, r.level, r.dir, r.hasGoal, r.on, r.out, r.phase, r.returning, r.started); }
    else if (c == "attach") out("0x%p\n", attachPart((void*)num(1), (int)num(2), n > 3 ? (int)num(3) : 0));
    else if (c == "reload") reloadVehicle((void*)num(1), (void*)num(2));
    else if (c == "force") {  // node input; no input = release the node again
        ForcedInput* f = nullptr;
        for (ForcedInput& x : g_forced) if (x.node == (void*)num(1)) f = &x;
        for (ForcedInput& x : g_forced) if (!f && !x.node) f = &x;
        if (f) *f = {n > 2 ? (void*)num(1) : nullptr, (uint32_t)num(2)};
        out("ok\n");
    }
    else if (c == "maxis") { mirrorDebugAxis((int)num(1), num(2), atoi(a[3])); out("ok\n"); }
    else if (c == "madd") out("0x%p\n", mirrorDebugAdd((void*)num(1), (void*)num(2), (int)num(3), num(4)));
    else if (c == "mput") out("0x%p\n", mirrorDebugPut((void*)num(1), (void*)num(2), (void*)num(3), (int)num(4), (int)num(5), (int)num(6), (int)num(7)));
    else if (c == "mcheck") mirrorDebugCheck((void*)num(1), out);
    else if (c == "mtime") { out("%.3f ms\n", g_mirrorFrames ? g_mirrorTime / g_mirrorFrames : 0); g_mirrorTime = 0; g_mirrorFrames = 0; }
    else if (c == "shape") {
        const PartShape* s = partShape((int)num(1));
        if (s) for (auto& k : s->symmetries) {
            out("%d %d %.2f", k.cost, k.m.mirrors(), shapeChange(s, k.m));
            for (auto& r : k.m.a) out(" %g,%g,%g", r[0], r[1], r[2]);
            out(" b %.3f %.3f %.3f\n", k.m.b.x, k.m.b.y, k.m.b.z);
        }
    }
    else if (c == "dump") dumpNodes((void*)num(1), 0);
    else out("? %s\n", a[0]);
}

void debugPump() {
    if (g_state != 1) return;
    g_reply.clear();
    // Several commands can be sent on one line, separated by ';'.
    for (char* line = &g_cmd[0]; line;) {
        char* next = strchr(line, ';');
        if (next) *next++ = 0;
        run(line);
        line = next;
    }
    g_state = 2;
}

// "@": where is the main thread right now? Answers even if the game is busy.
static HANDLE g_main;
int g_frames = 0, g_fixed = 0;
static std::string sampleMain() {
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_FULL;
    SuspendThread(g_main);
    GetThreadContext(g_main, &c);
    uint64_t stack[600] = {};
    SIZE_T got;
    ReadProcessMemory(GetCurrentProcess(), (void*)c.Rsp, stack, sizeof stack, &got);
    ResumeThread(g_main);
    char head[64];
    snprintf(head, sizeof head, "frames=%d fixed=%d ", g_frames, g_fixed);
    std::string r = head;
    uint64_t ga = (uint64_t)GetModuleHandleA("GameAssembly.dll"), up = (uint64_t)GetModuleHandleA("UnityPlayer.dll");
    auto add = [&](uint64_t a) {
        char b[64];
        if (a > ga && a < ga + 0x2800000) snprintf(b, sizeof b, "G%llx ", (unsigned long long)(a - ga + 0x180000000));
        else if (a > up && a < up + 0x1e00000) snprintf(b, sizeof b, "U%llx ", (unsigned long long)(a - up));
        else return;
        r += b;
    };
    add(c.Rip);
    r += "| ";
    for (uint64_t v : stack) add(v);
    return r + "\n";
}

static DWORD WINAPI serve(void*) {
    WSADATA w;
    WSAStartup(0x202, &w);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in ad = {};
    ad.sin_family = AF_INET;
    ad.sin_port = htons(47811);
    ad.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(s, (sockaddr*)&ad, sizeof ad);
    listen(s, 2);
    for (;;) {
        SOCKET c = accept(s, nullptr, nullptr);
        std::string buf;
        char ch[4096];
        int n;
        while ((n = recv(c, ch, sizeof ch, 0)) > 0) {
            buf.append(ch, n);
            size_t nl;
            while ((nl = buf.find('\n')) != std::string::npos) {
                g_cmd = buf.substr(0, nl);
                buf.erase(0, nl + 1);
                std::string r;
                if (g_cmd[0] == '@') {
                    r = sampleMain() + "\x04";
                } else {
                    g_state = 1;
                    while (g_state != 2) Sleep(1);
                    r = g_reply + "\x04";
                    g_state = 0;
                }
                for (size_t o = 0; o < r.size();) { int k = send(c, r.data() + o, (int)(r.size() - o), 0); if (k <= 0) break; o += k; }
            }
        }
        closesocket(c);
    }
}

void debugStart() {
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CreateThread(nullptr, 0, serve, nullptr, 0, nullptr); LOG("debug server started"); }
#endif
