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
#include "sha1.h"

#define WW_VERSION "1.0.1"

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

/* Tiny 6502 machine-code emitter */
typedef struct {
    uint8_t *buf;
    size_t   pos;
    size_t   base_addr;
} asm_t;

static inline uint16_t a_pc(const asm_t *a) { return (uint16_t)(a->base_addr + a->pos); }
static inline void a_b(asm_t *a, uint8_t b) { a->buf[a->pos++] = b; }
static inline void a_w(asm_t *a, uint16_t w) { a_b(a, (uint8_t)(w & 0xFFu)); a_b(a, (uint8_t)(w >> 8)); }
static inline void a_lda_i(asm_t *a, uint8_t v)  { a_b(a, 0xA9); a_b(a, v); }
static inline void a_lda_z(asm_t *a, uint8_t z)  { a_b(a, 0xA5); a_b(a, z); }
static inline void a_lda_a(asm_t *a, uint16_t w) { a_b(a, 0xAD); a_w(a, w); }
static inline void a_lda_ax(asm_t *a, uint16_t w){ a_b(a, 0xBD); a_w(a, w); }
static inline void a_sta_z(asm_t *a, uint8_t z)  { a_b(a, 0x85); a_b(a, z); }
static inline void a_sta_a(asm_t *a, uint16_t w) { a_b(a, 0x8D); a_w(a, w); }
static inline void a_ldx_i(asm_t *a, uint8_t v)  { a_b(a, 0xA2); a_b(a, v); }
static inline void a_ldy_i(asm_t *a, uint8_t v)  { a_b(a, 0xA0); a_b(a, v); }
static inline void a_and_i(asm_t *a, uint8_t v)  { a_b(a, 0x29); a_b(a, v); }
static inline void a_ora_i(asm_t *a, uint8_t v)  { a_b(a, 0x09); a_b(a, v); }
static inline void a_ora_z(asm_t *a, uint8_t z)  { a_b(a, 0x05); a_b(a, z); }
static inline void a_adc_i(asm_t *a, uint8_t v)  { a_b(a, 0x69); a_b(a, v); }
static inline void a_adc_z(asm_t *a, uint8_t z)  { a_b(a, 0x65); a_b(a, z); }
static inline void a_sbc_i(asm_t *a, uint8_t v)  { a_b(a, 0xE9); a_b(a, v); }
static inline void a_sbc_z(asm_t *a, uint8_t z)  { a_b(a, 0xE5); a_b(a, z); }
static inline void a_cmp_i(asm_t *a, uint8_t v)  { a_b(a, 0xC9); a_b(a, v); }
static inline void a_cmp_z(asm_t *a, uint8_t z)  { a_b(a, 0xC5); a_b(a, z); }
static inline void a_jmp(asm_t *a, uint16_t w)   { a_b(a, 0x4C); a_w(a, w); }
static inline void a_jsr(asm_t *a, uint16_t w)   { a_b(a, 0x20); a_w(a, w); }
static inline void a_rts(asm_t *a)               { a_b(a, 0x60); }
static inline size_t a_br(asm_t *a, uint8_t op)  { a_b(a, op); size_t p = a->pos; a_b(a, 0); return p; }
static inline void a_patch_br(asm_t *a, size_t p, uint16_t target) {
    int diff = (int)target - (int)(a->base_addr + p + 1u);
    if (diff < -128 || diff > 127) {
        fprintf(stderr, "INTERNAL: branch out of range (%d at $%04X -> $%04X)\n",
                diff, (unsigned)(a->base_addr + p), target);
        exit(2);
    }
    a->buf[p] = (uint8_t)(int8_t)diff;
}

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

/* Scratch ZP bytes saved/restored around Bank 4 runtime */
#define ZP_PTR_LO   0xF0u
#define ZP_PTR_HI   0xF1u
#define ZP_WX_LO    0xF2u
#define ZP_WX_HI    0xF3u
#define ZP_WY_LO    0xF4u
#define ZP_WY_HI    0xF5u
#define ZP_BAND     0xF6u
#define ZP_ROW_IDX  0xF7u
#define ZP_ROW_CNT  0xF8u
#define ZP_TX       0xF9u
#define ZP_PAD_TOP  0xFAu
#define ZP_PAD_BOT  0xFBu
#define ZP_TMP      0xFCu
#define ZP_RMAX_HI  0xFDu  /* room_max_y high byte (low byte always 0, multiple of 256) */

/* $0100-$011D is the game's high-score table, so the RAM helpers must not live there.
 * $06B2-$06FF is never used by the game. */
#define RAM_EXIT_TRAMP 0x06C0u
#define RAM_B2_READ    0x06CCu

/* Emit b2_read_u16_into_ptr(addr16, y) -> A=byte; preserves X,Y */
static void emit_b2_read_abs_y(asm_t *a, uint16_t base) {
    a_lda_i(a, (uint8_t)(base & 0xFFu)); a_sta_z(a, ZP_PTR_LO);
    a_lda_i(a, (uint8_t)(base >> 8));    a_sta_z(a, ZP_PTR_HI);
    a_jsr(a, RAM_B2_READ);
}

/* Build Bank 4 vertical-mode runtime ($8000+).
 * - Copies exit trampoline to $06C0 and b2_read helper to $06CC
 * - Checks gameplay guard (title/map -> $4100=0)
 * - Computes dynamic VERT_PAD_TOP / VERT_PAD_BOT from Bank 2 room descriptor
 * - Streams EXT_BG top & bottom bands (tiles + attributes) to $4110-$4116
 * - Clears EXT_SPR queue ($4120) */
static void build_bank4_code(uint8_t *b4, const uint8_t *b0_stub) {
    memset(b4, 0xFF, 0x8000u);
    memcpy(b4 + 0x7F80u, b0_stub, 0x80u);

    asm_t a = { .buf = b4, .pos = 0, .base_addr = 0x8000u };

    static const uint8_t exit_code[] = {
        0xA5, 0x00,       /* LDA $00 */
        0x29, 0x10,       /* AND #$10 */
        0x8D, 0x00, 0x80, /* STA $8000 (Bank 0, preserving NT bit) */
        0x4C, 0xE5, 0xFF  /* JMP $FFE5 */
    };
    static const uint8_t b2_read_code[] = {
        0xA5, 0x00,       /* LDA $00 */
        0x29, 0x10,       /* AND #$10 */
        0x09, 0x02,       /* ORA #$02 */
        0x8D, 0x00, 0x80, /* STA $8000 (Bank 2) */
        0xB1, ZP_PTR_LO,  /* LDA ($F0),Y */
        0x48,             /* PHA */
        0xA5, 0x00,       /* LDA $00 */
        0x29, 0x10,       /* AND #$10 */
        0x09, 0x04,       /* ORA #$04 */
        0x8D, 0x00, 0x80, /* STA $8000 (Bank 4) */
        0x68,             /* PLA */
        0x60              /* RTS */
    };

    /* Copy exit_code to $06C0 */
    a_ldx_i(&a, (uint8_t)(sizeof(exit_code) - 1u));
    uint16_t cp1 = a_pc(&a);
    a_b(&a, 0xBD); size_t tbl1_ref = a.pos; a_w(&a, 0);
    a_b(&a, 0x9D); a_w(&a, RAM_EXIT_TRAMP);
    a_b(&a, 0xCA);
    size_t br_cp1 = a_br(&a, 0x10); a_patch_br(&a, br_cp1, cp1);

    /* Gameplay guard: cam_x/y != 0 && Bank 2 live pointers >= $80 */
    a_lda_z(&a, 0x49); a_ora_z(&a, 0x4A); a_ora_z(&a, 0x4B); a_ora_z(&a, 0x4C);
    size_t br_off1 = a_br(&a, 0xF0);
    a_lda_z(&a, 0x9E); a_cmp_i(&a, 0x80); size_t br_off2 = a_br(&a, 0x90);
    a_lda_z(&a, 0x23); a_cmp_i(&a, 0x80); size_t br_off3 = a_br(&a, 0x90);
    a_lda_z(&a, 0x25); a_cmp_i(&a, 0x80); size_t br_off4 = a_br(&a, 0x90);
    size_t br_active = a_br(&a, 0xB0);
    uint16_t lbl_dis_tramp = a_pc(&a);
    a_patch_br(&a, br_off1, lbl_dis_tramp);
    a_patch_br(&a, br_off2, lbl_dis_tramp);
    a_patch_br(&a, br_off3, lbl_dis_tramp);
    a_patch_br(&a, br_off4, lbl_dis_tramp);
    a_lda_i(&a, 0x00); a_sta_a(&a, 0x4100u);
    a_jmp(&a, RAM_EXIT_TRAMP);
    a_patch_br(&a, br_active, a_pc(&a));

    /* Save ZP scratch $F0..$FD on stack */
    a_ldx_i(&a, 0x00);
    uint16_t sv_lp = a_pc(&a);
    a_b(&a, 0xB5); a_b(&a, ZP_PTR_LO); /* LDA $F0,X */
    a_b(&a, 0x48);                     /* PHA */
    a_b(&a, 0xE8);                     /* INX */
    a_b(&a, 0xE0); a_b(&a, 0x0E);      /* CPX #14 */
    size_t br_sv = a_br(&a, 0xD0); a_patch_br(&a, br_sv, sv_lp);

    /* Enter virtual coprocessor turbo window (pauses VBlank clock only) */
    a_lda_i(&a, 1); a_sta_a(&a, 0x410Eu);

    /* Copy b2_read_code to $06CC */
    a_ldx_i(&a, (uint8_t)(sizeof(b2_read_code) - 1u));
    uint16_t cp2 = a_pc(&a);
    a_b(&a, 0xBD); size_t tbl2_ref = a.pos; a_w(&a, 0);
    a_b(&a, 0x9D); a_w(&a, RAM_B2_READ);
    a_b(&a, 0xCA);
    size_t br_cp2 = a_br(&a, 0x10); a_patch_br(&a, br_cp2, cp2);

    /* Read room height from Bank 2 descriptor: desc = ($8892[sid] | $88C1[sid]<<8); h_screens = desc[1] + 1 */
    a_lda_a(&a, 0x065Du);
    a_b(&a, 0xA8); /* TAY */
    emit_b2_read_abs_y(&a, 0x8892u); a_sta_z(&a, ZP_TMP);
    emit_b2_read_abs_y(&a, 0x88C1u); a_sta_z(&a, ZP_PTR_HI);
    a_lda_z(&a, ZP_TMP); a_sta_z(&a, ZP_PTR_LO);
    a_ldy_i(&a, 1);
    a_jsr(&a, RAM_B2_READ);
    a_b(&a, 0x18); a_adc_i(&a, 1); /* CLC; ADC #1 => h_screens (each = 256px) */
    a_sta_z(&a, ZP_RMAX_HI);

    /* Compute dynamic pad_top & pad_bot (default 52/52, clamped to [0, room_max_y - 292]).
     * view_h = 292 = $0124. */
    a_lda_i(&a, 52); a_sta_z(&a, ZP_PAD_TOP);
    a_lda_i(&a, 55); a_sta_z(&a, ZP_PAD_BOT);
    /* If h_screens <= 1: single-screen-tall room (256 <= 292) => desired_top = 0 => pad_top = cam_y_lo */
    a_lda_z(&a, ZP_RMAX_HI);
    a_cmp_i(&a, 2);
    size_t br_multi = a_br(&a, 0xB0); /* BCS multi_screen */
    /* Single screen tall: pad_top = clamp(cam_y_lo, 0, 104) */
    a_lda_z(&a, 0x4B);
    a_cmp_i(&a, 107);
    size_t br_ok1 = a_br(&a, 0x90);
    a_lda_i(&a, 107);
    uint16_t lbl_ok1 = a_pc(&a); a_patch_br(&a, br_ok1, lbl_ok1);
    a_sta_z(&a, ZP_PAD_TOP);
    a_lda_i(&a, 107); a_b(&a, 0x38); a_sbc_z(&a, ZP_PAD_TOP); a_sta_z(&a, ZP_PAD_BOT);
    size_t br_pad_done1 = a_br(&a, 0xF0); /* never taken, use JMP below */
    a_patch_br(&a, br_pad_done1, a_pc(&a));
    size_t jmp_pad_done = a.pos; a_jmp(&a, 0);

    /* Multi-screen room: check if cam_y < 52 (top clamp) */
    uint16_t lbl_multi = a_pc(&a); a_patch_br(&a, br_multi, lbl_multi);
    a_lda_z(&a, 0x4C); /* cam_y hi */
    size_t br_not_top = a_br(&a, 0xD0);
    a_lda_z(&a, 0x4B); /* cam_y lo */
    a_cmp_i(&a, 52);
    size_t br_not_top2 = a_br(&a, 0xB0);
    a_sta_z(&a, ZP_PAD_TOP);
    a_lda_i(&a, 107); a_b(&a, 0x38); a_sbc_z(&a, ZP_PAD_TOP); a_sta_z(&a, ZP_PAD_BOT);
    size_t jmp_pad_done2 = a.pos; a_jmp(&a, 0);

    uint16_t lbl_not_top = a_pc(&a);
    a_patch_br(&a, br_not_top, lbl_not_top);
    a_patch_br(&a, br_not_top2, lbl_not_top);
    /* Bottom clamp: max_top_wy = (rmax_hi * 256) - 292 = (rmax_hi - 2) * 256 + 220 ($DC).
     * If cam_y + 188 + 52 > max_y => cam_y > max_y - 240 = (rmax_hi - 1)*256 + 16 */
    /* Compute cam_y + 240 ($F0) - (rmax_hi * 256): if > 0, shift pad_bot down by overflow */
    a_lda_z(&a, 0x4B); a_b(&a, 0x18); a_adc_i(&a, 240); a_sta_z(&a, ZP_TMP);
    a_lda_z(&a, 0x4C); a_adc_i(&a, 0);
    a_b(&a, 0x38); a_sbc_z(&a, ZP_RMAX_HI);
    size_t br_no_bot = a_br(&a, 0x90); /* BCC no_bot_clamp */
    /* overflow = ZP_TMP (if > 52 clamp to 52) */
    a_lda_z(&a, ZP_TMP);
    a_cmp_i(&a, 55);
    size_t br_ov_ok = a_br(&a, 0x90);
    a_lda_i(&a, 55);
    uint16_t lbl_ov_ok = a_pc(&a); a_patch_br(&a, br_ov_ok, lbl_ov_ok);
    a_sta_z(&a, ZP_TMP);
    a_lda_i(&a, 55); a_b(&a, 0x38); a_sbc_z(&a, ZP_TMP); a_sta_z(&a, ZP_PAD_BOT);
    a_lda_i(&a, 107); a_b(&a, 0x38); a_sbc_z(&a, ZP_PAD_BOT); a_sta_z(&a, ZP_PAD_TOP);

    uint16_t lbl_pad_done = a_pc(&a);
    a_patch_br(&a, br_no_bot, lbl_pad_done);
    b4[jmp_pad_done + 1]  = (uint8_t)(lbl_pad_done & 0xFFu);
    b4[jmp_pad_done + 2]  = (uint8_t)(lbl_pad_done >> 8);
    b4[jmp_pad_done2 + 1] = (uint8_t)(lbl_pad_done & 0xFFu);
    b4[jmp_pad_done2 + 2] = (uint8_t)(lbl_pad_done >> 8);

    /* Write nes_vert v3 control registers */
    a_lda_z(&a, ZP_PAD_TOP); a_sta_a(&a, 0x4105u);
    a_lda_z(&a, ZP_PAD_BOT); a_sta_a(&a, 0x4106u);
    a_lda_i(&a, 1);          a_sta_a(&a, 0x4107u); /* bottom fixed HUD */
    a_lda_i(&a, 185);        a_sta_a(&a, 0x4108u); /* split at scanline 188 */
    a_lda_i(&a, 52);         a_sta_a(&a, 0x4109u); /* HUD height 52 */
    a_lda_i(&a, 0x0F);       a_sta_a(&a, 0x410Au); /* black fallback */
    a_lda_i(&a, 0x0F);       a_sta_a(&a, 0x4100u); /* ENABLE | EXT_SPR | NO_FLICKER | EXT_BG */
    a_lda_i(&a, 0x00);       a_sta_a(&a, 0x4120u); /* EXT_SPR_CLEAR */

    /* Stream EXT_BG bands (0=top, 1=bottom) */
    a_lda_i(&a, 0); a_sta_z(&a, ZP_BAND);
    uint16_t band_loop = a_pc(&a);
    a_lda_z(&a, ZP_BAND);
    a_sta_a(&a, 0x4110u); /* EXT_BG_SEL */
    a_lda_z(&a, 0x49); a_and_i(&a, 7); a_sta_a(&a, 0x4115u); /* EXT_BG_FINE_X = cam_x & 7 */

    /* If band==0: wy = cam_y - pad_top, row_cnt = (pad_top >> 3) + 2;
     * If band==1: wy = cam_y + 188,     row_cnt = (pad_bot >> 3) + 2; */
    a_lda_z(&a, ZP_BAND);
    size_t br_is_bot = a_br(&a, 0xD0);
    /* Top band */
    a_lda_z(&a, 0x4B); a_b(&a, 0x38); a_sbc_z(&a, ZP_PAD_TOP); a_sta_z(&a, ZP_WY_LO);
    a_lda_z(&a, 0x4C); a_sbc_i(&a, 0); a_sta_z(&a, ZP_WY_HI);
    a_lda_z(&a, ZP_PAD_TOP);
    size_t br_top_ok = a_br(&a, 0xD0);
    a_jmp(&a, 0); /* patched to next_band */
    size_t jmp_skip_top = a.pos - 2u;
    uint16_t lbl_top_ok = a_pc(&a); a_patch_br(&a, br_top_ok, lbl_top_ok);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); /* LSR x3 */
    a_b(&a, 0x18); a_adc_i(&a, 2); a_sta_z(&a, ZP_ROW_CNT);
    size_t jmp_wy_ok = a.pos; a_jmp(&a, 0);

    /* Bottom band */
    uint16_t lbl_is_bot = a_pc(&a); a_patch_br(&a, br_is_bot, lbl_is_bot);
    a_lda_z(&a, 0x4B); a_b(&a, 0x18); a_adc_i(&a, 185); a_sta_z(&a, ZP_WY_LO);
    a_lda_z(&a, 0x4C); a_adc_i(&a, 0); a_sta_z(&a, ZP_WY_HI);
    a_lda_z(&a, ZP_PAD_BOT);
    size_t br_bot_ok = a_br(&a, 0xD0);
    a_jmp(&a, 0); /* patched to band_done */
    size_t jmp_skip_bot = a.pos - 2u;
    uint16_t lbl_bot_ok = a_pc(&a); a_patch_br(&a, br_bot_ok, lbl_bot_ok);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_b(&a, 0x18); a_adc_i(&a, 2); a_sta_z(&a, ZP_ROW_CNT);

    uint16_t lbl_wy_ok = a_pc(&a);
    b4[jmp_wy_ok + 1] = (uint8_t)(lbl_wy_ok & 0xFFu);
    b4[jmp_wy_ok + 2] = (uint8_t)(lbl_wy_ok >> 8);
    /* EXT_BG_FINE_Y = wy_lo & 7 */
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 7); a_sta_a(&a, 0x4116u);
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 0xF8); a_sta_z(&a, ZP_WY_LO);

    /* Clamp row_cnt <= 14 (14 * 8 = 112px >= 107px max pad) */
    a_lda_z(&a, ZP_ROW_CNT); a_cmp_i(&a, 14);
    size_t br_rc_ok = a_br(&a, 0x90);
    a_lda_i(&a, 14); a_sta_z(&a, ZP_ROW_CNT);
    uint16_t lbl_rc_ok = a_pc(&a); a_patch_br(&a, br_rc_ok, lbl_rc_ok);

    a_lda_i(&a, 0); a_sta_z(&a, ZP_ROW_IDX);
    uint16_t row_loop = a_pc(&a);
    a_lda_i(&a, 0); a_sta_a(&a, 0x4111u); /* EXT_BG_X = 0 */
    a_lda_z(&a, ZP_ROW_IDX); a_sta_a(&a, 0x4112u); /* EXT_BG_Y = row_idx */

    /* Init wx = cam_x & ~7 (Wait: cam_x = $49/$4A) */
    a_lda_z(&a, 0x49); a_sta_z(&a, ZP_WX_LO);
    a_lda_z(&a, 0x4A); a_sta_z(&a, ZP_WX_HI);
    a_lda_i(&a, 0); a_sta_z(&a, ZP_TX);

    /* Column loop (tx = 0..31) */
    uint16_t col_loop = a_pc(&a);
    /* Check wy bounds: if wy_hi & $80 or wy_hi >= rmax_hi => write tile 0, attr 0 */
    a_lda_z(&a, ZP_WY_HI);
    size_t br_oob1 = a_br(&a, 0x30); /* BMI oob */
    a_cmp_z(&a, ZP_RMAX_HI);
    size_t br_oob2 = a_br(&a, 0xB0); /* BCS oob */

    /* Call sub_sample_tile -> A=tile (save on stack so sub_attr can use ZP_TMP) */
    size_t jsr_sample = a.pos; a_jsr(&a, 0);
    a_b(&a, 0x48); /* PHA */
    /* Call sub_attr_pal -> A=pal (0..3) */
    size_t jsr_attr = a.pos; a_jsr(&a, 0);
    a_sta_a(&a, 0x4114u); /* EXT_BG_ATTR */
    a_b(&a, 0x68); /* PLA */
    a_sta_a(&a, 0x4113u); /* EXT_BG_TILE (auto-inc X) */
    size_t jmp_col_next = a.pos; a_jmp(&a, 0);

    uint16_t lbl_oob = a_pc(&a);
    a_patch_br(&a, br_oob1, lbl_oob);
    a_patch_br(&a, br_oob2, lbl_oob);
    a_lda_i(&a, 0); a_sta_a(&a, 0x4114u); a_sta_a(&a, 0x4113u);

    uint16_t lbl_col_next = a_pc(&a);
    b4[jmp_col_next + 1] = (uint8_t)(lbl_col_next & 0xFFu);
    b4[jmp_col_next + 2] = (uint8_t)(lbl_col_next >> 8);
    a_lda_z(&a, ZP_WX_LO); a_b(&a, 0x18); a_adc_i(&a, 8); a_sta_z(&a, ZP_WX_LO);
    a_lda_z(&a, ZP_WX_HI); a_adc_i(&a, 0); a_sta_z(&a, ZP_WX_HI);
    a_b(&a, 0xE6); a_b(&a, ZP_TX); /* INC ZP_TX */
    a_lda_z(&a, ZP_TX); a_cmp_i(&a, 32);
    size_t br_col = a_br(&a, 0xD0);
    /* col_loop might be > 127 bytes away; use JMP trampoline */
    a_patch_br(&a, br_col, a_pc(&a) + 3u);
    /* wait: inverted! */
    a.pos -= 2;
    size_t br_col_done = a_br(&a, 0xF0);
    a_jmp(&a, col_loop);
    a_patch_br(&a, br_col_done, a_pc(&a));

    /* Next row */
    a_lda_z(&a, ZP_WY_LO); a_b(&a, 0x18); a_adc_i(&a, 8); a_sta_z(&a, ZP_WY_LO);
    a_lda_z(&a, ZP_WY_HI); a_adc_i(&a, 0); a_sta_z(&a, ZP_WY_HI);
    a_b(&a, 0xE6); a_b(&a, ZP_ROW_IDX);
    a_lda_z(&a, ZP_ROW_IDX); a_cmp_z(&a, ZP_ROW_CNT);
    size_t br_row_done = a_br(&a, 0xF0);
    a_jmp(&a, row_loop);
    a_patch_br(&a, br_row_done, a_pc(&a));

    /* Next band */
    uint16_t lbl_next_band = a_pc(&a);
    b4[jmp_skip_top]     = (uint8_t)(lbl_next_band & 0xFFu);
    b4[jmp_skip_top + 1] = (uint8_t)(lbl_next_band >> 8);
    a_b(&a, 0xE6); a_b(&a, ZP_BAND);
    a_lda_z(&a, ZP_BAND); a_cmp_i(&a, 2);
    size_t br_bands_done = a_br(&a, 0xF0);
    a_jmp(&a, band_loop);
    uint16_t lbl_bands_done = a_pc(&a);
    a_patch_br(&a, br_bands_done, lbl_bands_done);
    b4[jmp_skip_bot]     = (uint8_t)(lbl_bands_done & 0xFFu);
    b4[jmp_skip_bot + 1] = (uint8_t)(lbl_bands_done >> 8);

    /* Exit virtual coprocessor turbo window */
    a_lda_i(&a, 0); a_sta_a(&a, 0x410Eu);

    /* Restore ZP scratch $FD..$F0 from stack */
    a_ldx_i(&a, 0x0D);
    uint16_t rs_lp = a_pc(&a);
    a_b(&a, 0x68);                     /* PLA */
    a_b(&a, 0x95); a_b(&a, ZP_PTR_LO); /* STA $F0,X */
    a_b(&a, 0xCA);                     /* DEX */
    size_t br_rs = a_br(&a, 0x10); a_patch_br(&a, br_rs, rs_lp);
    a_jmp(&a, RAM_EXIT_TRAMP);



    /* ===== Subroutine: sample_tile ($F2/$F3=wx, $F4/$F5=wy) -> A=tile ===== */
    uint16_t sub_sample = a_pc(&a);
    b4[jsr_sample + 1] = (uint8_t)(sub_sample & 0xFFu);
    b4[jsr_sample + 2] = (uint8_t)(sub_sample >> 8);

    /* s51 = WRAM[$05C6 + wy_hi] + wx_hi */
    a_b(&a, 0xA6); a_b(&a, ZP_WY_HI);     /* LDX ZP_WY_HI */
    a_lda_ax(&a, 0x05C6u);                /* LDA $05C6,X */
    a_b(&a, 0x18); a_adc_z(&a, ZP_WX_HI); /* ADC ZP_WX_HI */
    a_b(&a, 0xA8);                        /* TAY */
    /* scr = b2[($9D/$9E) + s51] */
    a_lda_z(&a, 0x9D); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, 0x9E); a_sta_z(&a, ZP_PTR_HI);
    a_jsr(&a, RAM_B2_READ);
    a_b(&a, 0xA8);                        /* TAY = scr */
    /* sb_ptr = b2[($22/$23)+scr] | (b2[($24/$25)+scr] << 8) */
    a_lda_z(&a, 0x22); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, 0x23); a_sta_z(&a, ZP_PTR_HI);
    a_jsr(&a, RAM_B2_READ);
    a_b(&a, 0x48);                        /* PHA = sb_ptr lo */
    a_lda_z(&a, 0x24); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, 0x25); a_sta_z(&a, ZP_PTR_HI);
    a_jsr(&a, RAM_B2_READ);
    a_sta_z(&a, ZP_PTR_HI);
    a_b(&a, 0x68); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, ZP_PTR_HI); a_cmp_i(&a, 0x80);
    size_t br_sok1 = a_br(&a, 0xB0); a_lda_i(&a, 0); a_rts(&a); a_patch_br(&a, br_sok1, a_pc(&a));
    /* s52 = ((wy_lo & $C0) >> 4) | (wx_lo >> 6) */
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 0xC0);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_b(&a, 0x48);
    a_lda_z(&a, ZP_WX_LO);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_z(&a, ZP_TMP);
    a_b(&a, 0x68); a_ora_z(&a, ZP_TMP); a_b(&a, 0xA8);
    a_jsr(&a, RAM_B2_READ); /* A = sb */
    a_b(&a, 0xA8);
    /* m_ptr = ($AAA9[sb] | $ABA9[sb]<<8) + $1E/$1F */
    emit_b2_read_abs_y(&a, 0xAAA9u); a_b(&a, 0x48);
    emit_b2_read_abs_y(&a, 0xABA9u); a_sta_z(&a, ZP_PTR_HI);
    a_b(&a, 0x68); a_b(&a, 0x18); a_adc_z(&a, 0x1E); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, ZP_PTR_HI); a_adc_z(&a, 0x1F); a_sta_z(&a, ZP_PTR_HI);
    a_cmp_i(&a, 0x80);
    size_t br_sbad2 = a_br(&a, 0x90);
    /* s53 = ((wy_lo & $20) >> 4) | ((wx_lo & $20) >> 5) */
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 0x20);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_b(&a, 0x48);
    a_lda_z(&a, ZP_WX_LO); a_and_i(&a, 0x20);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_z(&a, ZP_TMP);
    a_b(&a, 0x68); a_ora_z(&a, ZP_TMP); a_b(&a, 0xA8);
    a_jsr(&a, RAM_B2_READ); /* A = meta */
    a_b(&a, 0xA8);
    /* t_ptr = ($8F69[meta] | $9011[meta]<<8) + $20/$21 */
    emit_b2_read_abs_y(&a, 0x8F69u); a_b(&a, 0x48);
    emit_b2_read_abs_y(&a, 0x9011u); a_sta_z(&a, ZP_PTR_HI);
    a_b(&a, 0x68); a_b(&a, 0x18); a_adc_z(&a, 0x20); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, ZP_PTR_HI); a_adc_z(&a, 0x21); a_sta_z(&a, ZP_PTR_HI);
    a_cmp_i(&a, 0x80);
    size_t br_sbad3 = a_br(&a, 0x90);
    /* s54 = ((wy_lo & $18) >> 1) | ((wx_lo & $18) >> 3) */
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 0x18); a_b(&a, 0x4A); a_b(&a, 0x48);
    a_lda_z(&a, ZP_WX_LO); a_and_i(&a, 0x18);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_z(&a, ZP_TMP);
    a_b(&a, 0x68); a_ora_z(&a, ZP_TMP); a_b(&a, 0xA8);
    a_jsr(&a, RAM_B2_READ); /* A = tile */
    a_rts(&a);
    uint16_t lbl_sbad = a_pc(&a);
    a_patch_br(&a, br_sbad2, lbl_sbad);
    a_patch_br(&a, br_sbad3, lbl_sbad);
    a_lda_i(&a, 0); a_rts(&a);

    /* ===== Subroutine: attr_pal ($F2/$F3=wx, $F4/$F5=wy) -> A=pal (0..3) =====
     * Exact 6502 replica of Bank 2 $811E..$81F0 (c6c/c6d 2-bit attribute packing)
     * across all modes 0..5, including sid==$17, sid==$26, y12!=0, ax, tx_bit, ty_bit. */
    uint16_t sub_attr = a_pc(&a);
    b4[jsr_attr + 1] = (uint8_t)(sub_attr & 0xFFu);
    b4[jsr_attr + 2] = (uint8_t)(sub_attr >> 8);

    /* Compute y16 = (wy_lo >> 4) | (wy_hi << 4) in X */
    a_lda_z(&a, ZP_WY_LO); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_b(&a, 0x48);
    a_lda_z(&a, ZP_WY_HI); a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A);
    a_sta_z(&a, ZP_TMP);
    a_b(&a, 0x68); a_ora_z(&a, ZP_TMP); a_b(&a, 0xAA); /* X = y16 */

    /* Direct strip lookup check: mode==0 || (mode==4 && sid!=$17) */
    a_lda_z(&a, 0x6F);
    size_t br_strip0 = a_br(&a, 0xF0);
    a_cmp_i(&a, 4);
    size_t br_not_m4 = a_br(&a, 0xD0);
    a_lda_a(&a, 0x065Du);
    a_cmp_i(&a, 0x17);
    size_t br_m4_17 = a_br(&a, 0xF0);

    /* mode==0 or (mode==4 && sid!=$17): ($40/$41)[y16 - $10] & 3 */
    uint16_t lbl_strip = a_pc(&a);
    a_patch_br(&a, br_strip0, lbl_strip);
    a_b(&a, 0x8A); /* TXA = y16 */
    a_cmp_i(&a, 0x10);
    size_t br_st_lt10 = a_br(&a, 0x90);
    a_b(&a, 0x38); a_sbc_i(&a, 0x10); a_b(&a, 0xA8); /* Y = y16 - $10 */
    a_lda_z(&a, 0x40); a_sta_z(&a, ZP_PTR_LO);
    a_lda_z(&a, 0x41); a_sta_z(&a, ZP_PTR_HI);
    a_cmp_i(&a, 0x80);
    size_t br_st_bad = a_br(&a, 0x90);
    a_jsr(&a, RAM_B2_READ);
    a_and_i(&a, 3);
    a_rts(&a);
    uint16_t lbl_st_lt10 = a_pc(&a);
    a_patch_br(&a, br_st_lt10, lbl_st_lt10);
    a_lda_i(&a, 0); a_rts(&a);
    uint16_t lbl_st_bad = a_pc(&a);
    a_patch_br(&a, br_st_bad, lbl_st_bad);
    a_lda_z(&a, 0x6F); a_cmp_i(&a, 4);
    size_t br_st_fb0 = a_br(&a, 0xD0);
    a_lda_i(&a, 2); a_rts(&a);
    a_patch_br(&a, br_st_fb0, a_pc(&a));
    a_lda_i(&a, 0); a_rts(&a);

    /* Compute c6c in Y, c6d in ZP_TMP (we only need Y and ZP_TMP) */
    uint16_t lbl_m4_17 = a_pc(&a);
    a_patch_br(&a, br_m4_17, lbl_m4_17);
    /* mode==4 && sid==$17: y16e < $57 -> AA, == -> FA, > -> FF */
    a_b(&a, 0x8A); a_and_i(&a, 0xFE); a_cmp_i(&a, 0x57);
    size_t br_17_lt = a_br(&a, 0x90);
    size_t br_17_eq = a_br(&a, 0xF0);
    a_lda_i(&a, 0xFF); size_t j_17_a = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_17_lt, a_pc(&a));
    a_lda_i(&a, 0xAA); size_t j_17_b = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_17_eq, a_pc(&a));
    a_lda_i(&a, 0xFA);
    uint16_t lbl_same_both = a_pc(&a);
    b4[j_17_a + 1] = lbl_same_both & 0xFF; b4[j_17_a + 2] = lbl_same_both >> 8;
    b4[j_17_b + 1] = lbl_same_both & 0xFF; b4[j_17_b + 2] = lbl_same_both >> 8;
    a_b(&a, 0xA8); /* Y = c6c */
    a_sta_z(&a, ZP_TMP); /* ZP_TMP = c6d */
    size_t j_extract1 = a.pos; a_jmp(&a, 0);

    uint16_t lbl_not_m4 = a_pc(&a);
    a_patch_br(&a, br_not_m4, lbl_not_m4);
    a_lda_z(&a, 0x6F);
    a_cmp_i(&a, 5);
    size_t br_m5 = a_br(&a, 0xF0);
    a_cmp_i(&a, 1);
    size_t br_m1 = a_br(&a, 0xF0);
    a_cmp_i(&a, 2);
    size_t br_m2 = a_br(&a, 0xF0);
    /* mode==3 or unknown -> c6c=c6d=0xFF -> pal 3 */
    a_lda_i(&a, 3); a_rts(&a);

    /* mode == 5: y16e < $BD -> 0x55 else 0xFA */
    a_patch_br(&a, br_m5, a_pc(&a));
    a_b(&a, 0x8A); a_and_i(&a, 0xFE); a_cmp_i(&a, 0xBD);
    size_t br_5_lt = a_br(&a, 0x90);
    a_lda_i(&a, 0xFA); size_t j_5 = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_5_lt, a_pc(&a));
    a_lda_i(&a, 0x55);
    uint16_t lbl_5_end = a_pc(&a);
    b4[j_5 + 1] = lbl_5_end & 0xFF; b4[j_5 + 2] = lbl_5_end >> 8;
    a_b(&a, 0xA8); a_sta_z(&a, ZP_TMP);
    size_t j_extract2 = a.pos; a_jmp(&a, 0);

    /* mode == 1: thresh = (($3F & $0F) << 4) | $0D */
    a_patch_br(&a, br_m1, a_pc(&a));
    a_lda_z(&a, 0x3F); a_and_i(&a, 0x0F);
    a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); a_ora_i(&a, 0x0D);
    a_sta_z(&a, ZP_TMP);
    a_ldy_i(&a, 0x00); /* c6c always 0x00 */
    a_b(&a, 0x8A); a_and_i(&a, 0xFE); a_cmp_z(&a, ZP_TMP);
    size_t br_1_lt = a_br(&a, 0x90);
    size_t br_1_eq = a_br(&a, 0xF0);
    a_lda_i(&a, 0x00); size_t j_1_a = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_1_lt, a_pc(&a));
    a_lda_i(&a, 0x55); size_t j_1_b = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_1_eq, a_pc(&a));
    a_lda_i(&a, 0x05);
    uint16_t lbl_1_end = a_pc(&a);
    b4[j_1_a + 1] = lbl_1_end & 0xFF; b4[j_1_a + 2] = lbl_1_end >> 8;
    b4[j_1_b + 1] = lbl_1_end & 0xFF; b4[j_1_b + 2] = lbl_1_end >> 8;
    a_sta_z(&a, ZP_TMP);
    size_t j_extract3 = a.pos; a_jmp(&a, 0);

    /* mode == 2 (tree/cave) */
    a_patch_br(&a, br_m2, a_pc(&a));
    a_lda_a(&a, 0x065Du); a_cmp_i(&a, 0x26);
    size_t br_2_26 = a_br(&a, 0xF0);
    a_lda_z(&a, ZP_WY_HI); a_and_i(&a, 0xF0);
    size_t br_2_y12 = a_br(&a, 0xD0);
    /* general mode 2: t36 = $36 */
    a_b(&a, 0x8A); a_and_i(&a, 0xFE); a_cmp_z(&a, 0x36);
    size_t br_2g_lt = a_br(&a, 0x90);
    size_t br_2g_eq = a_br(&a, 0xF0);
    a_ldy_i(&a, 0xAA); a_lda_i(&a, 0xFF); size_t j_2g_a = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_2g_lt, a_pc(&a));
    a_ldy_i(&a, 0x00); a_lda_i(&a, 0x55); size_t j_2g_b = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_2g_eq, a_pc(&a));
    a_ldy_i(&a, 0xA0); a_lda_i(&a, 0xF5);
    size_t j_2g_c = a.pos; a_jmp(&a, 0);

    /* sid == $26 (thresh=$AD) or y12 != 0 (thresh=$0D) */
    a_patch_br(&a, br_2_26, a_pc(&a));
    a_lda_i(&a, 0xAD); size_t j_2_th = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_2_y12, a_pc(&a));
    a_lda_i(&a, 0x0D);
    uint16_t lbl_2_th = a_pc(&a);
    b4[j_2_th + 1] = lbl_2_th & 0xFF; b4[j_2_th + 2] = lbl_2_th >> 8;
    a_sta_z(&a, ZP_TMP);
    a_ldy_i(&a, 0xAA); /* c6c always 0xAA */
    a_b(&a, 0x8A); a_and_i(&a, 0xFE); a_cmp_z(&a, ZP_TMP);
    size_t br_2s_lt = a_br(&a, 0x90);
    size_t br_2s_eq = a_br(&a, 0xF0);
    a_lda_i(&a, 0xAA); size_t j_2s_a = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_2s_lt, a_pc(&a));
    a_lda_i(&a, 0xFF); size_t j_2s_b = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_2s_eq, a_pc(&a));
    a_lda_i(&a, 0xAF);
    uint16_t lbl_2_end = a_pc(&a);
    b4[j_2g_a + 1] = lbl_2_end & 0xFF; b4[j_2g_a + 2] = lbl_2_end >> 8;
    b4[j_2g_b + 1] = lbl_2_end & 0xFF; b4[j_2g_b + 2] = lbl_2_end >> 8;
    b4[j_2g_c + 1] = lbl_2_end & 0xFF; b4[j_2g_c + 2] = lbl_2_end >> 8;
    b4[j_2s_a + 1] = lbl_2_end & 0xFF; b4[j_2s_a + 2] = lbl_2_end >> 8;
    b4[j_2s_b + 1] = lbl_2_end & 0xFF; b4[j_2s_b + 2] = lbl_2_end >> 8;
    a_sta_z(&a, ZP_TMP);

    /* Extract 2-bit palette from ab = (ax==0 || ax==7) ? Y(c6c) : ZP_TMP(c6d) */
    uint16_t lbl_extract = a_pc(&a);
    b4[j_extract1 + 1] = lbl_extract & 0xFF; b4[j_extract1 + 2] = lbl_extract >> 8;
    b4[j_extract2 + 1] = lbl_extract & 0xFF; b4[j_extract2 + 2] = lbl_extract >> 8;
    b4[j_extract3 + 1] = lbl_extract & 0xFF; b4[j_extract3 + 2] = lbl_extract >> 8;

    /* ax = (wx_lo >> 5) & 7 */
    a_lda_z(&a, ZP_WX_LO);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_and_i(&a, 7);
    size_t br_ax0 = a_br(&a, 0xF0);
    a_cmp_i(&a, 7);
    size_t br_ax7 = a_br(&a, 0xF0);
    a_lda_z(&a, ZP_TMP); /* ab = c6d */
    size_t br_ab_ok = a_br(&a, 0xD0);
    a_jmp(&a, 0);
    size_t j_ab_zero = a.pos - 2u;
    uint16_t lbl_ax_edge = a_pc(&a);
    a_patch_br(&a, br_ax0, lbl_ax_edge);
    a_patch_br(&a, br_ax7, lbl_ax_edge);
    a_b(&a, 0x98); /* TYA: ab = c6c */
    uint16_t lbl_ab_ok = a_pc(&a);
    a_patch_br(&a, br_ab_ok, lbl_ab_ok);
    b4[j_ab_zero] = lbl_ab_ok & 0xFF; b4[j_ab_zero + 1] = lbl_ab_ok >> 8;

    /* Shift right by 4 if (wy_lo & $10) != 0 */
    a_sta_z(&a, ZP_TMP);
    a_lda_z(&a, ZP_WY_LO); a_and_i(&a, 0x10);
    size_t br_no_y = a_br(&a, 0xF0);
    a_lda_z(&a, ZP_TMP);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_z(&a, ZP_TMP);
    a_patch_br(&a, br_no_y, a_pc(&a));

    /* Shift right by 2 if (wx_lo & $10) != 0 */
    a_lda_z(&a, ZP_WX_LO); a_and_i(&a, 0x10);
    size_t br_no_x = a_br(&a, 0xF0);
    a_lda_z(&a, ZP_TMP);
    a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_z(&a, ZP_TMP);
    a_patch_br(&a, br_no_x, a_pc(&a));

    a_lda_z(&a, ZP_TMP);
    a_and_i(&a, 3);
    a_rts(&a);

    /* Emit data tables and patch references */
    uint16_t tbl1_addr = a_pc(&a);
    b4[tbl1_ref]     = (uint8_t)(tbl1_addr & 0xFFu);
    b4[tbl1_ref + 1] = (uint8_t)(tbl1_addr >> 8);
    for (size_t i = 0; i < sizeof(exit_code); i++) a_b(&a, exit_code[i]);

    uint16_t tbl2_addr = a_pc(&a);
    b4[tbl2_ref]     = (uint8_t)(tbl2_addr & 0xFFu);
    b4[tbl2_ref + 1] = (uint8_t)(tbl2_addr >> 8);
    for (size_t i = 0; i < sizeof(b2_read_code); i++) a_b(&a, b2_read_code[i]);

    printf("  Bank 4 runtime: %zu bytes at $8000..$%04X\n", a.pos, a_pc(&a) - 1u);
}

/* Install Bank 3 spider-web extension helper at $FF34 (53 bytes free!).
 * Hooked from $F8F2 (replaces STY $68; LDA $0504,X with JSR $FF34; NOP; NOP).
 * Emits $C9 web segments into $4121-$4125 upward to -(VERT_PAD_TOP + 16). */
static void patch_bank3_ext_sprites(uint8_t *b3) {
    asm_t a = { .buf = b3, .pos = 0x7F34u, .base_addr = 0x8000u };
    a_b(&a, 0x84); a_b(&a, 0x68);   /* STY $68 (original instruction) */
    a_b(&a, 0x48);                  /* PHA */
    a_lda_z(&a, 0x44);              /* LDA $44 */
    a_b(&a, 0x18); a_adc_i(&a, 4);  /* CLC; ADC #4 */
    a_sta_a(&a, 0x4121u);           /* EXT_SPR_X */
    a_lda_i(&a, 0xFF); a_sta_a(&a, 0x4123u); /* EXT_SPR_Y_HI = $FF (negative Y) */
    a_lda_i(&a, 0xC9); a_sta_a(&a, 0x4124u); /* EXT_SPR_TILE = $C9 */
    a_lda_z(&a, 0x5B);              /* Start below last drawn web segment */
    uint16_t lp = a_pc(&a);
    a_b(&a, 0x38); a_sbc_i(&a, 8);
    a_sta_z(&a, 0x5B);
    a_sta_a(&a, 0x4122u);           /* EXT_SPR_Y_LO */
    a_lda_ax(&a, 0x0432u);          /* LDA $0432,X */
    a_sta_a(&a, 0x4125u);           /* EXT_SPR_ATTR (commits!) */
    a_lda_z(&a, 0x5B);
    a_cmp_i(&a, 0x88);              /* stop below -120 */
    size_t br_lp = a_br(&a, 0xB0); a_patch_br(&a, br_lp, lp);
    a_b(&a, 0x68);                  /* PLA */
    a_lda_ax(&a, 0x0504u);          /* LDA $0504,X (original instruction) */
    a_rts(&a);

    size_t used = a.pos - 0x7F34u;
    if (used > 53u) {
        fprintf(stderr, "INTERNAL: Bank 3 web helper overflow (%zu > 53)\n", used);
        exit(2);
    }
    /* Wire Bank 3 $F8F2: replace `84 68 BD 04 05` with `20 34 FF EA EA` */
    b3[0x78F2u] = 0x20; b3[0x78F3u] = 0x34; b3[0x78F4u] = 0xFF;
    b3[0x78F5u] = 0xEA; b3[0x78F6u] = 0xEA;
    printf("  Bank 3 web ext: %zu/53 bytes at $FF34..$%04X (hooked $F8F2)\n", used, a_pc(&a) - 1u);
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

    uint8_t *b0 = out + 16u + 0u * 0x8000u;
    uint8_t *b3 = out + 16u + 3u * 0x8000u;
    uint8_t *b4 = out + 16u + 4u * 0x8000u;

    build_bank4_code(b4, b0 + 0x7F80u);

    /* Bank 0 NMI trampoline: $FF90 JMP $B178 -> JMP $FF54 */
    b0[0x7F90u] = 0x4C; b0[0x7F91u] = 0x54; b0[0x7F92u] = 0xFF;
    static const uint8_t b0_enter[] = {
        0x8A, 0x48, 0x98, 0x48,
        0xA5, 0x00, 0x29, 0x10, 0x09, 0x04,
        0x8D, 0x00, 0x80,
        0x4C, 0x00, 0x80
    };
    memcpy(b0 + 0x7F54u, b0_enter, sizeof(b0_enter));
    b4[0x7F61u] = 0x4C; b4[0x7F62u] = 0x00; b4[0x7F63u] = 0x80;
    static const uint8_t b0_exit[] = {
        0x68, 0xA8, 0x68, 0xAA,
        0x4C, 0x78, 0xB1
    };
    memcpy(b0 + 0x7FE5u, b0_exit, sizeof(b0_exit));

    patch_bank3_ext_sprites(b3);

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
