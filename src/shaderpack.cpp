#include "shaderpack.h"
#include <cstring>
#include <string>
#include <unordered_map>

static uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

// A version (vs_3_0, ps_3_0 or an older one), instructions that say how long they are, and an
// end mark.
size_t ShaderBytes(const uint8_t* d, size_t n) {
    if (n < 8) return 0;
    const uint32_t version = U32(d), kind = version >> 16, major = version >> 8 & 0xFF;
    if ((kind != 0xFFFE && kind != 0xFFFF) || major < 2 || major > 3 || (version & 0xFF) > 1) return 0;
    for (size_t at = 4; at + 4 <= n;) {
        const uint32_t t = U32(d + at), code = t & 0xFFFF;
        if (t == 0x0000FFFF) return at + 4;
        if (code == 0xFFFE) at += 4 + 4 * (size_t)(t >> 16 & 0x7FFF);      // a comment
        else if (code <= 0x60 && !(t & 0x80000000)) at += 4 + 4 * (size_t)(t >> 24 & 15);
        else return 0;
    }
    return 0;
}

void IndexShaders(const uint8_t* d, size_t n, ShaderIndex& out) {
    std::unordered_multimap<uint64_t, uint32_t> known;
    auto hash = [](const uint8_t* p, size_t size) {
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 0x100000001b3ull;
        return h;
    };
    for (uint32_t i = 0; i < out.shaders.size(); i++) known.emplace(hash(&out.blobs[out.shaders[i].offset], out.shaders[i].size), i);
    for (size_t i = 4; i + 8 <= n; i++) {
        // Both versions end in FE FF or FF FF; the other bytes are checked by ShaderBytes.
        if (d[i + 3] != 0xFF || d[i + 2] < 0xFE) continue;
        const uint32_t size = U32(d + i - 4);
        if (size < 12 || size > n - i || ShaderBytes(d + i, size) != size) continue;
        out.found++;
        const uint64_t h = hash(d + i, size);
        bool repeated = false;
        for (auto r = known.equal_range(h); r.first != r.second && !repeated; ++r.first) {
            const ShaderRef& s = out.shaders[r.first->second];
            repeated = s.size == size && !memcmp(&out.blobs[s.offset], d + i, size);
        }
        if (!repeated) {
            known.emplace(h, (uint32_t)out.shaders.size());
            out.shaders.push_back({(uint32_t)out.blobs.size(), size, (uint8_t)(d[i + 2] == 0xFE), {}});
            out.blobs.insert(out.blobs.end(), d + i, d + i + size);
        }
        i += size - 1;
    }
}
