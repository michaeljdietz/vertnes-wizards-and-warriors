/* ww_transform - Standalone ROM transformer for Wizards & Warriors (USA) -> nes_vert v3.
 * Zero copyrighted ROM bytes are embedded in this source file.
 * Verifies exact Mapper 7 / 128KB PRG / CHR-RAM / SHA-1, expands PRG to 256KB (8x32KB AxROM),
 * injects real 6502 vertical-mode code targeting $4100-$4126 into Bank 4 + Bank 0/3 trampolines,
 * and appends a 64-byte NESV v3 trailer. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include "asm6502.h"
#include "runtime_s.h"
#include "sha1.h"

#define WW_VERSION "1.1.1"

#ifdef _WIN32
#include <windows.h>
/* Started by double-click or by dropping a file on it: keep the window open to read the result. */
static void wait_for_key(void) {
    DWORD pid[2];
    if (GetConsoleProcessList(pid, 2) == 1) { printf("\nPress Enter to close."); fflush(stdout); getchar(); }
}
#endif

#define WW_SRC_PRG_SIZE   (128u * 1024u)
#define WW_DST_PRG_SIZE   (256u * 1024u)
#define WW_SRC_SHA1       "0305a626acdc6523ff168725c402c6f81ec5b106"
#define NESV3_FOOTER_SIZE 64u

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0) { fclose(fp); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    if (got != (size_t)sz) { free(buf); return NULL; }
    *out_len = (size_t)sz;
    return buf;
}

static void write_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void make_default_out_path(const char *in_path, char *out, size_t out_sz) {
    const char *dot = strrchr(in_path, '.');
    const char *sep = strrchr(in_path, '/');
#ifdef _WIN32
    const char *bs = strrchr(in_path, '\\');
    if (bs && (!sep || bs > sep)) sep = bs;
#endif
    if (dot && (!sep || dot > sep)) {
        size_t stem = (size_t)(dot - in_path);
        if (stem + 16 < out_sz) {
            memcpy(out, in_path, stem);
            snprintf(out + stem, out_sz - stem, " (Vert)%s", dot);
            return;
        }
    }
    snprintf(out, out_sz, "%s.vert.nes", in_path);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    atexit(wait_for_key);
#endif
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("ww_transform " WW_VERSION " - Wizards & Warriors (USA) -> nes_vert v3 ROM Transformer\n");
        printf("Usage: ww_transform <input.nes> [output.nes]\n");
        return (argc < 2) ? 2 : 0;
    }

    const char *in_path = argv[1];
    char default_out[1024];
    const char *out_path = (argc >= 3) ? argv[2] : (make_default_out_path(in_path, default_out, sizeof(default_out)), default_out);

    size_t in_len = 0;
    uint8_t *in_buf = read_file(in_path, &in_len);
    if (!in_buf) { fprintf(stderr, "ERROR: cannot read %s\n", in_path); return 1; }

    if (in_len < 16u + WW_SRC_PRG_SIZE ||
        in_buf[0] != 'N' || in_buf[1] != 'E' || in_buf[2] != 'S' || in_buf[3] != 0x1A) {
        fprintf(stderr, "REJECTED: not a valid 128KB iNES ROM\n");
        free(in_buf); return 1;
    }
    uint8_t mapper = (uint8_t)((in_buf[6] >> 4) | (in_buf[7] & 0xF0u));
    if (mapper != 7u || in_buf[4] != 8u || in_buf[5] != 0u) {
        fprintf(stderr, "REJECTED: expected Mapper 7 (AxROM), 128KB PRG, CHR-RAM\n");
        free(in_buf); return 1;
    }

    uint8_t digest[20];
    char sha1_hex[41];
    ww_sha1(in_buf + 16u, WW_SRC_PRG_SIZE, digest);
    ww_sha1_hex(digest, sha1_hex);
    if (strcmp(sha1_hex, WW_SRC_SHA1) != 0) {
        fprintf(stderr, "REJECTED: SHA-1 mismatch (got %s)\n", sha1_hex);
        free(in_buf); return 1;
    }

    printf("TRANSFORMING Wizards & Warriors (USA) -> nes_vert v3\n");
    printf("  Source SHA-1: %s (EXACT MATCH)\n", sha1_hex);

    size_t out_len = 16u + WW_DST_PRG_SIZE + NESV3_FOOTER_SIZE;
    uint8_t *out = (uint8_t *)malloc(out_len);
    if (!out) { free(in_buf); return 1; }
    memset(out, 0xFF, out_len);

    memcpy(out, in_buf, 16u);
    out[4] = 16u; /* 256KB PRG = 8 x 32KB AxROM */
    memcpy(out + 16u, in_buf + 16u, WW_SRC_PRG_SIZE);
    free(in_buf);

    /* Bank 4 is empty but for the end of bank 0 ($FF69 on), which every bank needs:
     * far calls and the interrupt code */
    memcpy(out + 16u + 5u * 0x8000u - 0x97u, out + 16u + 0x8000u - 0x97u, 0x97u);
    if (!asm6502(RUNTIME_SOURCE, out + 16u, WW_DST_PRG_SIZE)) { free(out); return 2; }

    uint8_t *ftr = out + 16u + WW_DST_PRG_SIZE;
    memset(ftr, 0, NESV3_FOOTER_SIZE);
    memcpy(ftr, "NESV", 4u);
    ftr[4] = 3u;
    ftr[5] = 0x03u;
    write_le16(ftr + 6,  256u);
    write_le16(ftr + 8,  344u);
    write_le16(ftr + 10, 52u);
    write_le16(ftr + 12, 55u);
    const char *gid = "wizards_and_warriors_usa";
    memcpy(ftr + 16, gid, strlen(gid));
    memcpy(ftr + 48, digest, 16u);

    FILE *fp = fopen(out_path, "wb");
    if (!fp) { fprintf(stderr, "ERROR: cannot write %s\n", out_path); free(out); return 1; }
    bool ok = (fwrite(out, 1, out_len, fp) == out_len);
    fclose(fp);
    free(out);
    if (!ok) { fprintf(stderr, "ERROR: failed writing %s\n", out_path); return 1; }

    printf("  Output:       %s (%zu bytes, 256KB AxROM + NESV v3 trailer)\n", out_path, out_len);
    return 0;
}
