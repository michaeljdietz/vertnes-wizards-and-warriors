/* Runs the original and the vertical ROM with the same button presses, from the title screen and
 * from every room, and compares the game's memory frame by frame.
 *
 *   compare_with_original <original.nes> <vertical.nes> [frames per run, default 2000]
 *
 * Pass 1: normal timing. The high-score table ($0100-$011D) must never differ.
 * Pass 2: the added code is charged no processor time. Then all game memory must be identical,
 *         which shows that the added code overwrites nothing. (With normal timing the game's state
 *         drifts a little; the original does the same if its NMI is delayed by 60 cycles.)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/libretro_core.c"

#define ROOMS 47

static uint8_t btn[16];
static bool cb_env(unsigned c, void *d) { (void)c; (void)d; return false; }
static void cb_video(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static size_t cb_audio(const int16_t *d, size_t f) { (void)d; return f; }
static void cb_poll(void) { }
static int16_t cb_input(unsigned p, unsigned d, unsigned i, unsigned id) {
    (void)d; (void)i; return p == 0 && id < 16 ? btn[id] : 0;
}

static int room, warped, free_code, in_added;
static uint64_t last_cycles;

/* Is the processor in code the transformer added? */
static int added_code(const ww_cpu_t *c) {
    unsigned pc = c->pc; int bank = g_mapper.active_bank;
    if (bank >= 4) return 1;
    if (pc >= 0x06C0 && pc <= 0x06E2) return 1;                       /* helpers in RAM */
    if (bank == 0 && ((pc >= 0xFF54 && pc <= 0xFF63) || (pc >= 0xFFE5 && pc <= 0xFFEB))) return 1;
    return bank == 3 && pc >= 0xFF34 && pc <= 0xFF63;                 /* spider threads */
}

static void hook(void *cpu, void *user) {
    ww_cpu_t *c = cpu; (void)user;
    if (room >= 0 && !warped && g_mapper.active_bank == 0 && c->pc == 0xB893) { c->a = (uint8_t)room; warped = 1; }
    if (free_code) {
        if (in_added) c->cycles = last_cycles;
        in_added = added_code(c);
        last_cycles = c->cycles;
    }
}

static void press(int frame, int *hold, int *dir) {
    memset(btn, 0, sizeof btn);
    if (frame < 700) { if (frame > 400 && frame % 40 < 8) btn[RETRO_DEVICE_ID_JOYPAD_START] = 1; return; }
    if ((*hold)-- <= 0) { *hold = 30 + rand() % 150; *dir = rand() % 2 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT; }
    btn[*dir] = 1;
    if (frame % 50 < 22) btn[RETRO_DEVICE_ID_JOYPAD_A] = 1;
    if (frame % 70 < 6)  btn[RETRO_DEVICE_ID_JOYPAD_UP] = 1;
    if (frame % 90 < 9)  btn[RETRO_DEVICE_ID_JOYPAD_B] = 1;
}

/* Everything except the stack and the helpers themselves. */
static int same_memory(const uint8_t *a, const uint8_t *b) {
    return !memcmp(a, b, 0x11E) && !memcmp(a + 0x200, b + 0x200, 0x4C0) && !memcmp(a + 0x6E3, b + 0x6E3, 0x11D);
}

static size_t load(const char *path, uint8_t *buf, size_t max) {
    FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    size_t n = fread(buf, 1, max, f); fclose(f); return n;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <original.nes> <vertical.nes> [frames]\n", argv[0]); return 2; }
    int frames = argc > 3 ? atoi(argv[3]) : 2000; if (frames < 1000) frames = 1000;
    static uint8_t rom[2][400000]; size_t size[2] = { load(argv[1], rom[0], sizeof rom[0]), load(argv[2], rom[1], sizeof rom[1]) };
    uint8_t *rec = malloc((size_t)frames * 2048u); if (!rec) return 2;
    retro_set_environment(cb_env); retro_set_video_refresh(cb_video); retro_set_audio_sample_batch(cb_audio);
    retro_set_input_poll(cb_poll); retro_set_input_state(cb_input); retro_init();
    long bad_scores = 0; int bad_runs = 0;
    for (int pass = 1; pass <= 2; pass++) for (room = -1; room < ROOMS; room++) {
        int first = -1;
        for (int k = 0; k < 2; k++) {
            struct retro_game_info g = { 0 }; g.data = rom[k]; g.size = size[k];
            srand((unsigned)(room + 9)); warped = in_added = 0; free_code = (pass == 2 && k == 1);
            if (!retro_load_game(&g)) { fprintf(stderr, "the core refused %s\n", argv[1 + k]); return 2; }
            g_cpu.pc_hook = hook;
            for (int i = 0, hold = 0, dir = RETRO_DEVICE_ID_JOYPAD_RIGHT; i < frames; i++) {
                press(i, &hold, &dir); retro_run();
                uint8_t *r = rec + (size_t)i * 2048u;
                if (k == 0) memcpy(r, g_mapper.wram, 2048);
                else if (pass == 1) bad_scores += memcmp(r + 0x100, g_mapper.wram + 0x100, 0x1E) != 0;
                else if (first < 0 && !same_memory(r, g_mapper.wram)) first = i;
            }
        }
        if (first >= 0) { bad_runs++; printf("  room %02X: memory differs from frame %d\n", room & 0xFF, first); }
    }
    printf("[1] High-score table: %ld wrong frames of %d  %s\n", bad_scores, 48 * frames, bad_scores ? "FAIL" : "PASS");
    printf("[2] Game memory, added code charged no time: %d of 48 runs differ  %s\n", bad_runs, bad_runs ? "FAIL" : "PASS");
    free(rec);
    return bad_scores || bad_runs;
}
