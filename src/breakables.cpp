#include "breakables.h"
#include "gamecode.h"
#include "stats.h"
#include <cstring>

extern "C" {
__attribute__((used)) DWORD BreakFillDone, BreakReadDone, BreakReadSlow, BreakReadByte;
__attribute__((used)) DWORD BreakFills, BreakReads, BreakBytes;

// Constructor of a byte array: ecx = its memory, esi = how many, on the stack the byte.
// The game goes on where its loop ends and only counts on edi and esi there.
__attribute__((naked, used)) void BreakFillEntry() {
    __asm__(
        "movl 0x10(%esp), %eax\n movzbl (%eax), %eax\n"
        "pushl %edi\n movl %ecx, %edi\n movl %esi, %ecx\n cld\n rep stosb\n popl %edi\n"
        "incl _BreakFills\n jmp *_BreakFillDone\n");
}

// The loop that reads a block: ebx = stream, esi + 10h = where to, on the stack the index and the
// number of bytes. The stream of the game is memory: + 4 data, + 8 size, + Ch position. Any other
// stream, or one that ends too early, is left to the original loop.
__attribute__((naked, used)) void BreakReadEntry() {
    __asm__(
        "cmpl $0, 0x1C(%esp)\n jne 1f\n"
        "movl (%ebx), %eax\n movl 4(%eax), %eax\n cmpl _BreakReadByte, %eax\n jne 1f\n"
        "movl 0x34(%esp), %ecx\n movl 0xC(%ebx), %eax\n addl %ecx, %eax\n jc 1f\n cmpl 8(%ebx), %eax\n ja 1f\n"
        "movl %ecx, 0x1C(%esp)\n addl %ecx, _BreakBytes\n incl _BreakReads\n"
        "pushl %esi\n pushl %edi\n movl 0x10(%esi), %edi\n movl 4(%ebx), %esi\n addl 0xC(%ebx), %esi\n movl %eax, 0xC(%ebx)\n"
        "cld\n rep movsb\n popl %edi\n popl %esi\n jmp *_BreakReadDone\n"
        "1: movl 0x10(%esi), %eax\n addl 0x1C(%esp), %eax\n jmp *_BreakReadSlow\n");
}
}

namespace {
const char* g_fill, *g_read;

bool Jump(DWORD at, const void* to) {
    BYTE code[8];
    memcpy(code, GameBase() + at, 8);
    const DWORD distance = (DWORD)(ULONG_PTR)to - (DWORD)(ULONG_PTR)(GameBase() + at + 5);
    code[0] = 0xE9;
    memcpy(code + 1, &distance, 4);
    return WriteCode8(at, code);
}

DWORD InGame(const void* p) { return (DWORD)(ULONG_PTR)p - (DWORD)(ULONG_PTR)GameBase(); }
}

void BreakablesInstall() {
    if (g_read) return;
    // mov eax, esi; jbe; push ebp; mov ebp, [esp+14h]; lea ebx, [ebx]; the loop; pop ebp
    static const BYTE kFill[] = {0x8B, 0xC6, 0x76, 0x1B, 0x55, 0x8B, 0x6C, 0x24, 0x14, 0x8D, 0x9B, 0, 0, 0, 0, 0x8A, 0x55, 0, 0x88, 0x11,
                                 0x83, 0xE8, 1, 0x83, 0xC1, 1, 0x85, 0xC0, 0x77, 0xF1, 0x5D};
    static const BYTE kByte[] = {0x8B, 0x41, 0x0C, 0x8D, 0x50, 1, 0x3B, 0x51, 8, 0x89, 0x51, 0x0C, 0x76, 6, 0x89, 0x41, 0x0C, 0x32, 0xC0, 0xC3, 0x8B, 0x49, 4, 0x8A, 4, 8, 0xC3};
    static const BYTE kRead[] = {0x8B, 0x46, 0x10, 0x03, 0x44, 0x24, 0x1C, 0x8B, 0xCB, 0x89, 0x44, 0x24, 0x18, 0x8B, 0x03, 0x8B, 0x50, 0x04, 0xFF, 0xD2, 0x8B, 0x4C, 0x24, 0x18, 0x88, 0x01,
                                 0x8B, 0x44, 0x24, 0x1C, 0x83, 0xC0, 0x01, 0x3B, 0x44, 0x24, 0x34, 0x89, 0x44, 0x24, 0x1C, 0x72, 0xD5};
    const DWORD place = PlaceOf(P_BREAKABLE);
    if (!g_fill) {
        g_fill = "nao";
        if (place) {
            const DWORD fill = CallTarget(place) + 0x31;
            if (CodeIs(fill, kFill, sizeof(kFill))) {
                BreakFillDone = (DWORD)(ULONG_PTR)(GameBase() + fill + sizeof(kFill));
                if (Jump(fill, (const void*)&BreakFillEntry)) g_fill = "sim";
            }
        }
    }
    const BYTE* apex = (const BYTE*)GetModuleHandleW(L"APEX_Destructible.dll");
    if (!apex) return;
    g_read = "nao";
    // mov [esp+44h], <functions of the stream>
    if (place && CodeIs(place + 0x28, "\xC7\x44\x24\x44", 4)) {
        const DWORD functions = AddressIn(place + 0x2C);
        const DWORD byte = AddressIn(functions + 4), read = InGame(apex + 0x223D5);
        MEMORY_BASIC_INFORMATION mi;
        const bool inside = VirtualQuery(apex + 0x223D5, &mi, sizeof(mi)) && mi.State == MEM_COMMIT && mi.AllocationBase == apex;
        if (inside && CodeIs(byte, kByte, sizeof(kByte)) && CodeIs(read, kRead, sizeof(kRead))) {
            BreakReadByte = (DWORD)(ULONG_PTR)(GameBase() + byte);
            BreakReadDone = (DWORD)(ULONG_PTR)apex + 0x22400;
            BreakReadSlow = (DWORD)(ULONG_PTR)apex + 0x223DC;
            if (Jump(read, (const void*)&BreakReadEntry)) g_read = "sim";
        }
    }
    LogLine("carga de objetos quebraveis sem ler um byte por vez: memoria %s, APEX %s", g_fill, g_read);
}

void BreakablesReport() {
    if (BreakFills || BreakReads) LogLine("objetos quebraveis: %lu blocos preparados de uma vez, %lu lidos de uma vez, %.1f MB", BreakFills, BreakReads, BreakBytes / 1048576.0);
}
