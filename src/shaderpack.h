#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Reads the shaders of the game's two shader files. RefShaderCache is not compressed. In both,
// each shader is DirectX 9 bytecode with its size in the four bytes before it.

struct ShaderRef {
    uint32_t offset;      // in the blobs
    uint32_t size;        // bytes
    uint8_t stage;        // 0 pixel, 1 vertex
    uint8_t reserved[3];
};

struct ShaderIndex {
    std::vector<ShaderRef> shaders;        // unique, in file order
    std::vector<uint8_t> blobs;
    unsigned found = 0;                    // before removing repeated shaders
};

// Bytes of the shader at d, 0 when there is no complete one. n: bytes that may be read.
size_t ShaderBytes(const uint8_t* d, size_t n);
// Adds the shaders of a file to out.
void IndexShaders(const uint8_t* d, size_t n, ShaderIndex& out);
