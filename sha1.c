#include "sha1.h"
#include <stdio.h>
#include <string.h>

static inline uint32_t rol32(uint32_t v, unsigned n) {
    return (v << n) | (v >> (32 - n));
}

void ww_sha1(const uint8_t *data, size_t len, uint8_t out_digest[20]) {
    uint32_t h0 = 0x67452301u;
    uint32_t h1 = 0xEFCDAB89u;
    uint32_t h2 = 0x98BADCFEu;
    uint32_t h3 = 0x10325476u;
    uint32_t h4 = 0xC3D2E1F0u;

    size_t padded_len = len + 1;
    while ((padded_len % 64) != 56) padded_len++;
    padded_len += 8;

    uint8_t block[64];
    uint64_t bit_len = (uint64_t)len * 8u;

    for (size_t offset = 0; offset < padded_len; offset += 64) {
        memset(block, 0, sizeof(block));
        for (size_t i = 0; i < 64; i++) {
            size_t idx = offset + i;
            if (idx < len) {
                block[i] = data[idx];
            } else if (idx == len) {
                block[i] = 0x80u;
            } else if (idx >= padded_len - 8) {
                unsigned shift = (unsigned)((padded_len - 1 - idx) * 8);
                block[i] = (uint8_t)((bit_len >> shift) & 0xFFu);
            }
        }

        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint32_t)block[i * 4] << 24) |
                   ((uint32_t)block[i * 4 + 1] << 16) |
                   ((uint32_t)block[i * 4 + 2] << 8) |
                   ((uint32_t)block[i * 4 + 3]);
        }
        for (int i = 16; i < 80; i++) {
            w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d;            k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else             { f = b ^ c ^ d;            k = 0xCA62C1D6u; }

            uint32_t tmp = rol32(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol32(b, 30); b = a; a = tmp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }

    uint32_t h[5] = { h0, h1, h2, h3, h4 };
    for (int i = 0; i < 5; i++) {
        out_digest[i * 4 + 0] = (uint8_t)((h[i] >> 24) & 0xFFu);
        out_digest[i * 4 + 1] = (uint8_t)((h[i] >> 16) & 0xFFu);
        out_digest[i * 4 + 2] = (uint8_t)((h[i] >> 8) & 0xFFu);
        out_digest[i * 4 + 3] = (uint8_t)(h[i] & 0xFFu);
    }
}

void ww_sha1_hex(const uint8_t digest[20], char out_hex[41]) {
    for (int i = 0; i < 20; i++) {
        snprintf(out_hex + i * 2, 3, "%02x", digest[i]);
    }
    out_hex[40] = '\0';
}
