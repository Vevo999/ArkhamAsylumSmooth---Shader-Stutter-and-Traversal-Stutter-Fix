#include "gamecode.h"
#include "stats.h"
#include <cstring>

namespace {
struct Known { DWORD offset; const char* pattern; };     // ?? = part of an address
const Known kPlaces[PLACES] = {
    {0x1C7D15, "D905????????51D91C246A01E8????????A1????????83C40885C0741450A1????????68????????50E8????????83C40CA1????????85C074158B0D????????"},   // P_LOAD_CALL
    {0x1761C0, "538B5C240856A1????????85C0746B7F1C68????????683002000068????????68????????E8????????83C4108B35????????D944241051"},   // P_LOADER
    {0x5B07FB, "DD05????????D9C9DFF1DDD877028BC65E83C408C38B0D????????8B15????????8B41308B0083C1305268????????FFD0"},   // P_STEP0
    {0x5D0012, "DD05????????D9C9DFF1DDD80F47F733D285F60F94C28BF2E8????????8B1D????????33FF3BF70F84????????39BDF8010000"},   // P_STEP1
    {0x5D0087, "DD05????????D9C9DFF1DDD8770839BDEC01000074B38B8DEC010000898DF80100008BB5EC010000"},   // P_STEP2
    {0x5D012E, "DD05????????D9C9DFF1DDD8770839BD1C02000074B38BB51C0200008B0D????????8B018B501055"},   // P_STEP3
    {0x5D056A, "DD05????????D9C9DFF1DDD80F47F733C985F60F94C133FF8BF13BF7743039BD10020000"},   // P_STEP4
    {0x1107E21, "8B0D????????51B9????????E8????????85F674108BCEE8????????56E8????????83C404833D????????007505E8????????8D54241452FF15????????50FF15????????"},   // P_FRAME_SYNC
    {0x95DD08, "E8????????558BCFE8????????8B0D????????E8????????518BCFD91C24E8????????8BF085F60F84????????568BCFE8????????85C00F84????????568BCF"},   // P_TRIM_CALL
    {0x95DD10, "E8????????8B0D????????E8????????518BCFD91C24E8????????8BF085F60F84????????568BCFE8????????85C00F84????????568BCFE8????????8BD88B7310"},   // P_SPLIT_CALL
    {0x95DDD1, "E8????????83EE0179855F5E5D5B83C410C20800CCCCCCCCCCCCCCCCCCCCCCE9????????CCCCCCCC"},   // P_DRAW_CALL
    {0x2B997E, "E8????????8B8424340100008B400433DB85C0895C241C0F8E????????85DB7C0C3BD87C2485DB7504"},   // P_MOVIE_CALL0
    {0x2BA324, "E8????????6A008D8C2490000000E8????????8D8C248C000000C684241C01000000E8????????837C246000"},   // P_MOVIE_CALL1
    {0x9476C0, "535556578B7C24148B4F048B018B5008FFD28D0C8003C9B81F85EB51F7E18B4F04"},   // P_TRIM
    {0x95A8C0, "6AFF68????????64A1000000005081ECB800000053555657A1????????33C4508D8424CC00000064A3000000008BF133DB"},   // P_SPLIT
    {0x945800, "833D????????00535556578BD9751C68????????68A900000068????????68????????E8????????83C4108B6C241485ED751C68????????"},   // P_DRAW
    {0x956060, "6AFF68????????64A1000000005083EC0C53555657A1????????33C4508D44242064A30000000033FF393D????????751C"},   // P_MOVIE
    {0x955DE0, "6AFF68????????64A1000000005083EC70A1????????33C48944246C53555657A1????????33C4508D84248400000064A3000000008BB42494000000"},   // P_WRAP
    {0x6A7ED0, "558BEC83E4F081ECD4000000538B5D18565733FF3BDF0F84????????397D140F84????????8B452C"},   // P_DRAW_STRING
    {0x6584B0, "B848200000E8????????A1????????33C489842444200000568BB42454200000578BBC245C200000"},   // P_STRING_SIZE
    {0x8BDF90, "568B742408578B3D????????81C78400000085F67C0F8B47043BF07C2E85F6750485C07430"},   // P_LARGE_FONT
    {0x1F6120, "558BEC6AFF68????????64A1000000005081EC80000000535657A1????????33C5508D45F464A3000000008965F08BF1"},   // P_GC_MARK
    {0x1F6556, "895DD48DA424000000008B75E88B46048B7DD43BF80F8D????????33DB3BFB7C0C3BF87C24"},   // P_GC_WALK
    {0x1F701A, "8B45B085C0C645FC00740950E8????????83C4048B4DF464890D00000000595F5E5B8BE5"},   // P_GC_END
    {0x1EF730, "518B4108250000000433D20BC2744551B9????????E8????????85C089042474333B05????????72083B05????????7223"},   // P_GC_PLAIN
    {0x959F68, "C7442440????????895C2448895424448B0D????????8B018B401C8D542440528D54245052C684248C00000003"},   // P_CLOTH_COOK
    {0x62CBE6, "0F84????????A1????????8B805C010000508BCEE8????????8B4640F64030100F84????????8B0D????????85C90F84????????6A00E8????????8BF8"},   // P_CLOTH_INIT
    {0x94F970, "6AFF68????????64A1000000005083EC3053555657A1????????33C4508D44244464A3000000008BF9897C241C33F6"},   // P_CLOTH_POINTS
    {0x94FC3E, "8B44242085C0C744244CFFFFFFFF740950E8????????83C40433C0E9????????8B6C241C8B8570010000"},   // P_CLOTH_FREE
    {0x1D40C4, "B9????????E8????????8BF885FF7C11A1????????3BF87C2485FF750485C0741C68????????683002000068????????68????????E8????????83C410"},   // P_OBJECT_LIST
    {0x4A1561, "8B0D????????E8????????8B542428F6426C10752D837C24540075268B8424380100002B842460010000"},   // P_STREAM_CALL
    {0x5D0EA6, "A801740A8B4C242056E8????????8B4654A80174308BC8C1E90AD1E883E10183E0013BC8"},   // P_REMOVE_CALL
    {0x6DEC1E, "D9832C010000D95D4CD98324010000D95D5033F689755889755C89756083CFFF"},   // P_DRAW_LIMITS
    {0x6ED478, "D905????????DCC8D9E8DEF1DEC9D80D????????D9FAD99B14060000F30F106708F30F106F18F30F107728"},   // P_SMALL_OBJECTS
    {0x552A65, "F30F100D????????F30F59C80F2F4C240C770D83EE0185F60F8F????????EB04897424108B45103B471C"},   // P_LOD_CHARACTER
    {0x6EACB8, "F30F108850060000F30F104424408B1CBAF30F59C1F30F59C10F2F83E0000000"},   // P_LOD_MESH
    {0x6EB024, "F30F104C24400F2F88E00000000F82????????F30F1090E40000000F2FD10F86????????0F57FFF30F10939C030000"},   // P_LOD_DECAL
    {0x2EA3B2, "F30F108F50060000F30F1096880000000F28D9F30F59D9F30F59D80F28C2F30F59C2"},   // P_LOD_DYNAMIC
    {0x69FF62, "F30F109B50060000F30F59C0F30F59E1F30F58C40F28CAF30F59CAF30F58C1C1E808"},   // P_LOD_SHADOW0
    {0x6A0D42, "F30F109B50060000F30F59C0F30F59E1F30F58C40F28CAF30F59CAF30F58C1F30F59C3"},   // P_LOD_SHADOW1
    {0x6F3679, "F30F109F50060000F30F59C0F30F59E1F30F58C40F28CAF30F59CAF30F58C1F30F59C3"},   // P_LOD_DEPTH
    {0x74D829, "F30F109E50060000F30F59C0F30F59E1F7D9F30F58C40F28CAF30F59CAF30F58C1"},   // P_LOD_LIGHT
    {0x7B4056, "D88850060000D91C24F30F100424F30F1051540F2FD0F30F100D????????F30F110C24760F"},   // P_LOD_TREE
    {0x110649E, "F30F104424100F2F05????????0F868A0000000F2F05????????7616F30F5C05????????51F30F110424E8????????83C404"},   // P_GAME_LIMIT
    {0x1F72CB, "8B15????????8B0CB23BCD74178B510C83E20233C00BC2740BE8????????8B1D????????83C6013BF30F8C"},   // P_DESTROY_CALL
    {0x1F1CF0, "558BEC83E4F883EC245333DB391D????????56570F84????????B8010000000105????????A3????????A3"},   // P_PURGE
    {0x1D85F0, "558BEC83E4F86AFF68????????64A1000000005083EC20535657A1????????33C4508D44243064A3000000008B45148B4D0C33451085C9"},   // P_FIND
    {0x1D7270, "6AFF68????????64A1000000005083EC105657A1????????33C4508D44241C64A3000000008BF1C744240C00000000E8????????8B068B50286AFF6A00"},   // P_DESTROY_PLAIN
    {0x357D70, "568BF18B068B90100300006A00FFD28BCE5EE9????????CCCCCCCCCCCCCCCCCC81C188000000E8"},   // P_DESTROY_ACTOR
    {0x35E840, "568BF1F6464401740C8B068B901C0100006A00FFD2C7463C00000000C74640000000008BCE5EE9"},   // P_DESTROY_COMPONENT
    {0x42C8B3, "39AB80010000741557680000000455E8????????83C40C89AB80010000"},   // P_FULL_PURGE
    {0x5D0050, "6A0A8BCDE8????????8305????????018D44243850113D"},   // P_ADD_TEN0
    {0x5D00F7, "6A0A8BCDE8????????8305????????018D54243852113D"},   // P_ADD_TEN1
    {0x16AFD9, "A1????????39462C7511394630750CB8010000005F5E5B8BE55DC35F5E33C05B8BE55DC3"},   // P_LOAD_WAIT
    {0x5EDFE2, "E8????????8B4C24148B068B5424548B400451528BCEC684248400000001FFD0"},   // P_BREAKABLE
};
DWORD g_found[PLACES];
bool g_looked;

int Digit(char c) { return c <= '9' ? c - '0' : c - 'A' + 10; }

// Returns the length, 0 when the pattern is too long.
unsigned Parse(const char* pattern, BYTE* bytes, bool* fixed, unsigned most) {
    unsigned n = 0;
    for (; pattern[0] && pattern[1]; pattern += 2, n++) {
        if (n == most) return 0;
        fixed[n] = pattern[0] != '?';
        bytes[n] = fixed[n] ? (BYTE)(Digit(pattern[0]) << 4 | Digit(pattern[1])) : 0;
    }
    return n;
}

bool Matches(const BYTE* at, const BYTE* bytes, const bool* fixed, unsigned n) {
    for (unsigned i = 0; i < n; i++) if (fixed[i] && at[i] != bytes[i]) return false;
    return true;
}

bool IsKnownPlace(const Known& k) {
    BYTE bytes[80], have[80]; bool fixed[80]; SIZE_T got = 0;
    const unsigned n = Parse(k.pattern, bytes, fixed, 80);
    return n && ReadProcessMemory(GetCurrentProcess(), GameBase() + k.offset, have, n, &got) && got == n && Matches(have, bytes, fixed, n);
}

void Look() {
    g_looked = true;
    int missing = 0;
    for (int i = 0; i < PLACES; i++) {
        g_found[i] = IsKnownPlace(kPlaces[i]) ? kPlaces[i].offset : 0;
        if (!g_found[i]) missing++;
    }
    if (!missing) return;
    // Another version. Places of two versions are not mixed, so all of them are searched for.
    const BYTE* base = GameBase();
    auto nt = (const IMAGE_NT_HEADERS*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto s = IMAGE_FIRST_SECTION(nt);
    const LONGLONG t = Now();
    int found = 0;
    for (int i = 0; i < PLACES; i++) {
        g_found[i] = 0;
        for (int k = 0, hits = 0; k < nt->FileHeader.NumberOfSections; k++) {
            if (!(s[k].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
            const DWORD at = FindCode(base + s[k].VirtualAddress, s[k].Misc.VirtualSize, kPlaces[i].pattern);
            if (at) g_found[i] = hits++ ? 0 : at - 1 + s[k].VirtualAddress;
        }
        if (g_found[i]) found++;
    }
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    LogLine("outra versao do executavel: %d de %d pontos do codigo encontrados em %.0f ms", found, (int)PLACES, (Now() - t) * 1000.0 / f.QuadPart);
}
}

DWORD FindCode(const BYTE* code, DWORD size, const char* pattern) {
    BYTE bytes[80]; bool fixed[80];
    const unsigned n = Parse(pattern, bytes, fixed, 80);
    if (!n || size < n || !fixed[0]) return 0;
    DWORD hit = 0;
    const BYTE* const last = code + size - n;
    for (const BYTE* p = code; p <= last; p++) {
        p = (const BYTE*)memchr(p, bytes[0], last - p + 1);
        if (!p) break;
        if (!Matches(p, bytes, fixed, n)) continue;
        if (hit) return 0;
        hit = (DWORD)(p - code) + 1;
    }
    return hit;
}

const char* GameObjectAt(int index) {
    static DWORD count;
    if (!count) {
        const DWORD at = PlaceOf(P_OBJECT_LIST);
        if (!at) return nullptr;
        count = AddressIn(at + 0x11);
    }
    const BYTE* list = GameBase() + count;
    return index >= 0 && index < *(const int*)list ? (*(const char* const* const*)(list - 4))[index] : nullptr;
}
bool GameObjectAlive(const char* object, int index) {
    const DWORD kGone = 0x20000000;       // pending kill, of the flags at +0Ch
    return object && GameObjectAt(index) == object && !(*(const DWORD*)(object + 0xC) & kGone);
}

BYTE* GameBase() { return (BYTE*)GetModuleHandleW(nullptr); }

DWORD PlaceOf(Place p) {
    if (!g_looked) Look();
    return g_found[p];
}

DWORD AddressIn(DWORD offset) {
    DWORD v = 0;
    memcpy(&v, GameBase() + offset, 4);
    return v - (DWORD)(ULONG_PTR)GameBase();
}

DWORD CallTarget(DWORD call) {
    const BYTE* at = GameBase() + call;
    DWORD distance;
    if (*at != 0xE8) return 0;
    memcpy(&distance, at + 1, 4);
    return call + 5 + distance;
}

bool CodeIs(DWORD offset, const void* bytes, unsigned size) {
    BYTE have[64]; SIZE_T got = 0;
    return size <= sizeof(have) && ReadProcessMemory(GetCurrentProcess(), GameBase() + offset, have, size, &got) && got == size && !memcmp(have, bytes, size);
}

bool WriteCode(DWORD offset, DWORD value) {
    BYTE* at = GameBase() + offset;
    DWORD old;
    if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange((volatile LONG*)at, (LONG)value);
    VirtualProtect(at, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 4);
    return true;
}

bool WriteCode8(DWORD offset, const BYTE* bytes) {
    volatile LONGLONG* at = (volatile LONGLONG*)(GameBase() + offset);
    LONGLONG value, seen;
    memcpy(&value, bytes, 8);
    DWORD old;
    if (!VirtualProtect((void*)at, 8, PAGE_EXECUTE_READWRITE, &old)) return false;
    do memcpy(&seen, (const void*)at, 8); while (InterlockedCompareExchange64(at, value, seen) != seen);
    VirtualProtect((void*)at, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (const void*)at, 8);
    return true;
}

bool RedirectCall(DWORD call, const void* to) {
    return WriteCode(call + 1, (DWORD)(ULONG_PTR)to - (DWORD)(ULONG_PTR)(GameBase() + call + 5));
}
