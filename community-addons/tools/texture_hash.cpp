// Rice's GPL checksum, as documented in RT64's GPL texture_hasher tool,
// together with RT64's own texture-memory hasher. Local conversion utility.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#define XXH_STATIC_LINKING_ONLY
#include <xxhash.h>
#include "shared/rt64_f3d_defines.h"

namespace RT64 {
// Matches common/rt64_load_types.h without pulling in its JSON dependency.
struct LoadTile {
    uint8_t fmt, siz;
    uint16_t line, tmem;
    uint8_t palette, cms, cmt, masks, maskt, shifts, shiftt;
    uint16_t uls, ult, lrs, lrt;
};
}
#include "common/rt64_tmem_hasher.h"

extern "C" uint32_t rice_crc(const uint8_t *src, int width, int height, int size, int stride) {
    uint32_t crc = 0;
    const int bytes = (width << size) >> 1;
    for (int y = height - 1, row = 0; y >= 0; y--, row++) {
        uint32_t value = 0;
        for (int x = bytes - 4; x >= 0; x -= 4) {
            int at = row * stride + x;
            value = uint32_t(src[(at+0)^3]) | uint32_t(src[(at+1)^3]) << 8 |
                uint32_t(src[(at+2)^3]) << 16 | uint32_t(src[(at+3)^3]) << 24;
            value ^= x;
            crc = (crc << 4) + (crc >> 28) + value;
        }
        value ^= y;
        crc += value;
    }
    return crc;
}

extern "C" uint64_t rt64_hash(const uint8_t *data, int width, int height,
        int fmt, int size, int line, int stride, int version, int swap_odd_rows) {
    uint8_t tmem[4096] = {};
    const int row_bytes = width << size >> 1;
    if (size == 3 || height * line * 8 > 4096 || row_bytes < 1) return 0;
    // RT64 stores TMEM in N64 byte order, swapping 32-bit halves of each
    // 64-bit word on odd rows, as RDP::loadTMEM does.
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < row_bytes; x++) {
            tmem[(y * line * 8 + x) ^ ((swap_odd_rows && (y & 1)) ? 4 : 0)] = data[y * stride + x];
        }
    }
    RT64::LoadTile tile = {};
    tile.fmt = fmt;
    tile.siz = size;
    tile.line = line;
    return RT64::TMEMHasher::hash(tmem, tile, width, height, 0, version);
}

extern "C" uint64_t rt64_hash_ci(const uint8_t *data, const uint8_t *palette,
        int width, int height, int size, int line, int stride, int version, int swap_odd_rows) {
    uint8_t tmem[4096] = {};
    const int row_bytes = width << size >> 1;
    if (height * line * 8 > 2048) return 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < row_bytes; x++)
            tmem[(y * line * 8 + x) ^ ((swap_odd_rows && (y & 1)) ? 4 : 0)] = data[y * stride + x];
    for (int i = 0; i < (size == 0 ? 16 : 256); i++)
        for (int j = 0; j < 4; j++) {
            tmem[2048 + i * 8 + j * 2] = palette[i * 2];
            tmem[2049 + i * 8 + j * 2] = palette[i * 2 + 1];
        }
    RT64::LoadTile tile = {};
    tile.fmt = 2; tile.siz = size; tile.line = line;
    return RT64::TMEMHasher::hash(tmem, tile, width, height, G_TT_RGBA16, version);
}

extern "C" uint64_t s2d_hash(const uint8_t *data, int width, int height, int fmt, int size) {
    // Verified against GBI_S2D::sprite2DDraw in the installed v0.2.0 binary.
    static const char prefix[] = "RT64_S2D_SHARED_RGBA32_V1";
    XXH3_state_t state;
    XXH3_64bits_reset(&state);
    XXH3_64bits_update(&state, prefix, sizeof(prefix));
    uint8_t format_byte = fmt, size_byte = size;
    XXH3_64bits_update(&state, &format_byte, 1);
    XXH3_64bits_update(&state, &size_byte, 1);
    XXH3_64bits_update(&state, &width, 4);
    XXH3_64bits_update(&state, &height, 4);
    for (int i = 0; i < width * height; i++) {
        uint8_t rgba[4];
        if (fmt == 0 && size == 2) {
            uint16_t p = uint16_t(data[i*2]) << 8 | data[i*2+1];
            unsigned r = (p >> 11) & 31, g = (p >> 6) & 31, b = (p >> 1) & 31;
            rgba[0] = (r << 3) | (r >> 2); rgba[1] = (g << 3) | (g >> 2);
            rgba[2] = (b << 3) | (b >> 2); rgba[3] = (p & 1) ? 255 : 0;
        } else return 0;
        XXH3_64bits_update(&state, rgba, 4);
    }
    return XXH3_64bits_digest(&state);
}

extern "C" int find_rice(const uint8_t *data, int length, int width, int height,
        int size, int alignment, const uint32_t *targets, int target_count,
        uint32_t *offsets, uint32_t *which, int capacity) {
    int count = 0;
    int stride = width << size >> 1;
    for (int offset = 0; offset + stride * height <= length; offset += alignment) {
        uint32_t hash = rice_crc(data + offset, width, height, size, stride);
        for (int i = 0; i < target_count; i++) if (hash == targets[i]) {
            if (count == capacity) return count;
            offsets[count] = offset; which[count] = i; count++;
        }
    }
    return count;
}
