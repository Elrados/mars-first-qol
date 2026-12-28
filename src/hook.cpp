#include "hook.h"

namespace {

// Decoded instruction: total length and position of a rip-relative disp32 (0 = none).
struct Insn { int len; int ripDisp; bool shortJcc; };

// Decodes the instruction subset compilers emit in function prologues.
bool decode(const uint8_t* p, Insn* out) {
    const uint8_t* s = p;
    bool opsize = false, rexW = false;
    while (*p == 0x66 || *p == 0xF2 || *p == 0xF3) { opsize |= *p == 0x66; p++; }
    if ((*p & 0xF0) == 0x40) { rexW = *p & 8; p++; }
    uint8_t op = *p++;
    bool modrm = false;
    int imm = 0;
    *out = {0, 0, false};
    if (op == 0x0F) {
        op = *p++;
        if ((op >= 0x10 && op <= 0x17) || (op >= 0x28 && op <= 0x2F) || (op >= 0x40 && op <= 0x6F) ||
            (op >= 0x51 && op <= 0x5F) || op == 0x7E || op == 0x7F || (op >= 0x90 && op <= 0x9F) ||
            op == 0xB6 || op == 0xB7 || op == 0xBE || op == 0xBF || op == 0xAF || op == 0xD6 || op == 0xEF ||
            op == 0x57 || op == 0x1F)
            modrm = true;
        else if (op == 0xC6 || op == 0x70) { modrm = true; imm = 1; }
        else return false;
    } else if (op >= 0x70 && op <= 0x7F) { imm = 1; out->shortJcc = true;
    } else if (op >= 0x50 && op <= 0x5F) {
    } else if (op == 0x90) {
    } else if (op < 0x40 && (op & 7) < 4) modrm = true;
    else if (op < 0x40 && (op & 7) == 4) imm = 1;
    else if (op < 0x40 && (op & 7) == 5) imm = 4;
    else if (op == 0x63 || (op >= 0x84 && op <= 0x8B) || op == 0x8D || op == 0xD1 || op == 0xD3) modrm = true;
    else if (op == 0x80 || op == 0x83 || op == 0xC0 || op == 0xC1 || op == 0xC6 || op == 0x6B) { modrm = true; imm = 1; }
    else if (op == 0x81 || op == 0xC7 || op == 0x69) { modrm = true; imm = opsize ? 2 : 4; }
    else if (op == 0xF6) { modrm = true; imm = ((p[0] >> 3) & 7) < 2 ? 1 : 0; }
    else if (op == 0xF7) { modrm = true; imm = ((p[0] >> 3) & 7) < 2 ? 4 : 0; }
    else if (op == 0xFF) { modrm = true; if (((p[0] >> 3) & 7) == 2 || ((p[0] >> 3) & 7) == 4) return false; }
    else if (op >= 0xB0 && op <= 0xB7) imm = 1;
    else if (op >= 0xB8 && op <= 0xBF) imm = rexW ? 8 : 4;
    else return false;
    if (modrm) {
        uint8_t m = *p++;
        int mod = m >> 6, rm = m & 7;
        if (mod != 3) {
            if (rm == 4) {
                uint8_t sib = *p++;
                if (mod == 0 && (sib & 7) == 5) p += 4;
            } else if (mod == 0 && rm == 5) {
                out->ripDisp = (int)(p - s);
                p += 4;
            }
            if (mod == 1) p += 1;
            if (mod == 2) p += 4;
        }
    }
    p += imm;
    out->len = (int)(p - s);
    return true;
}

uint8_t* g_pool = nullptr;
size_t g_used = 0;
const size_t kPoolSize = 0x10000;

// Allocate executable memory within rel32 reach of the hooked module.
uint8_t* allocNear(void* target, size_t size) {
    if (!g_pool) {
        uintptr_t t = (uintptr_t)target & ~(uintptr_t)0xFFFF;
        for (uintptr_t d = 0x10000; d < 0x70000000 && !g_pool; d += 0x10000) {
            if (t > d) g_pool = (uint8_t*)VirtualAlloc((void*)(t - d), kPoolSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!g_pool) g_pool = (uint8_t*)VirtualAlloc((void*)(t + d), kPoolSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        }
        if (!g_pool) return nullptr;
    }
    if (g_used + size > kPoolSize) return nullptr;
    uint8_t* r = g_pool + g_used;
    g_used += (size + 15) & ~(size_t)15;
    return r;
}

void writeAbsJump(uint8_t* p, const void* to) {
    p[0] = 0xFF; p[1] = 0x25;  // jmp qword ptr [rip+0]
    memset(p + 2, 0, 4);
    memcpy(p + 6, &to, 8);
}

struct Pending { uint8_t* target; uint8_t* relay; int stolen; };
Pending g_pending[128];
int g_pendingCount = 0;

}  // namespace

bool installHook(void* target, void* detour, void** original) {
    if (!target || g_pendingCount >= 128) return false;
    uint8_t* t = (uint8_t*)target;
    Insn insns[8];
    int stolen = 0, n = 0;
    while (stolen < 5) {
        if (n == 8 || !decode(t + stolen, &insns[n])) {
            LOG("hook: cannot relocate prologue at %p (+%d: %02x %02x %02x)", target, stolen, t[stolen], t[stolen + 1], t[stolen + 2]);
            return false;
        }
        stolen += insns[n++].len;
    }
    uint8_t* mem = allocNear(target, 14 + 8 * 6 + stolen + 14);
    if (!mem) { LOG("hook: no trampoline memory"); return false; }
    writeAbsJump(mem, detour);
    uint8_t *tr = mem + 14, *w = tr, *r = t;
    for (int i = 0; i < n; r += insns[i++].len) {
        int64_t dest;
        int32_t disp;
        if (insns[i].shortJcc) {  // widen to a 32-bit conditional jump
            dest = (int64_t)(r + 2 + (int8_t)r[1]);
            if (dest > (int64_t)t && dest < (int64_t)(t + stolen)) { LOG("hook: jump into prologue at %p", target); return false; }
            w[0] = 0x0F;
            w[1] = 0x80 | (r[0] & 15);
            disp = (int32_t)(dest - (int64_t)(w + 6));
            memcpy(w + 2, &disp, 4);
            w += 6;
            continue;
        }
        memcpy(w, r, insns[i].len);
        if (insns[i].ripDisp) {
            memcpy(&disp, r + insns[i].ripDisp, 4);
            int64_t fixed = (int64_t)disp + (r - w);
            if (fixed != (int32_t)fixed) { LOG("hook: rip operand out of range"); return false; }
            disp = (int32_t)fixed;
            memcpy(w + insns[i].ripDisp, &disp, 4);
        }
        w += insns[i].len;
    }
    writeAbsJump(w, t + stolen);
    if (original) *original = tr;
    g_pending[g_pendingCount++] = {t, mem, stolen};
    return true;
}

void enableHooks() {
    for (int i = 0; i < g_pendingCount; i++) {
        Pending& h = g_pending[i];
        DWORD old;
        VirtualProtect(h.target, 16, PAGE_EXECUTE_READWRITE, &old);
        int32_t rel = (int32_t)(h.relay - (h.target + 5));
        h.target[0] = 0xE9;
        memcpy(h.target + 1, &rel, 4);
        for (int k = 5; k < h.stolen; k++) h.target[k] = 0x90;
        VirtualProtect(h.target, 16, old, &old);
        FlushInstructionCache(GetCurrentProcess(), h.target, 16);
    }
    LOG("%d hooks enabled", g_pendingCount);
    g_pendingCount = 0;
}
