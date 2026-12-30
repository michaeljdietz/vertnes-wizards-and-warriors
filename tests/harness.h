/* Shared by the tests: runs a ROM in the vertical NES core, one frame at a time.
 * It includes the core's libretro front, so that a test can see the core's insides. */
#ifndef HARNESS_H
#define HARNESS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/libretro_core.c"

enum { ROOMS = 47, TITLE_SCREEN = -1, PLAY_LINES = 185, ADDED_LINES = 107, PLAYFIELD = 292 };

#define RAM     (g_mapper.wram)
#define WORD(a) (RAM[a] | RAM[(a) + 1] << 8)

typedef struct { uint8_t data[400000]; size_t size; } rom_t;

static uint8_t buttons[16];
static bool on_environment(unsigned c, void *d) { (void)c; (void)d; return false; }
static void on_video(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static size_t on_audio(const int16_t *d, size_t f) { (void)d; return f; }
static void on_poll(void) { }
static int16_t on_input(unsigned port, unsigned d, unsigned i, unsigned id) {
    (void)d; (void)i;
    return port == 0 && id < 16 ? buttons[id] : 0;
}

static void start_core(void) {
    retro_set_environment(on_environment);
    retro_set_video_refresh(on_video);
    retro_set_audio_sample_batch(on_audio);
    retro_set_input_poll(on_poll);
    retro_set_input_state(on_input);
    retro_init();
}

static void load_rom(const char *path, rom_t *rom) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    rom->size = fread(rom->data, 1, sizeof rom->data, f);
    fclose(f);
}

/* Goes straight to a room: when the game is about to load its first room ($B893 in bank 0),
 * the room number is replaced. each_instruction, if set, is called before every instruction. */
static int start_room, room_replaced;
static void (*each_instruction)(ww_cpu_t *);

static void on_instruction(void *cpu, void *user) {
    ww_cpu_t *c = cpu; (void)user;
    if (start_room != TITLE_SCREEN && !room_replaced && g_mapper.active_bank == 0 && c->pc == 0xB893) {
        c->a = (uint8_t)start_room;
        room_replaced = 1;
    }
    if (each_instruction) each_instruction(c);
}

static void start_game(const rom_t *rom, int room) {
    struct retro_game_info info = { 0 };
    info.data = rom->data;
    info.size = rom->size;
    start_room = room;
    room_replaced = 0;
    memset(buttons, 0, sizeof buttons);
    if (!retro_load_game(&info)) { fprintf(stderr, "the core refused the game\n"); exit(2); }
    g_cpu.pc_hook = on_instruction;
}

/* A player who starts the game, then runs about, jumping and hitting. The same every time. */
enum { PLAY_FROM = 700 };
static struct { int frame, hold, direction; } player;

static void new_player(unsigned seed) {
    srand(seed);
    player.frame = player.hold = 0;
    player.direction = RETRO_DEVICE_ID_JOYPAD_RIGHT;
}

static void play_frame(void) {
    int f = player.frame++;
    memset(buttons, 0, sizeof buttons);
    if (f < PLAY_FROM) {
        if (f > 400 && f % 40 < 8) buttons[RETRO_DEVICE_ID_JOYPAD_START] = 1;
    } else {
        if (player.hold-- <= 0) {
            player.hold = 30 + rand() % 150;
            player.direction = rand() % 2 ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_LEFT;
        }
        buttons[player.direction] = 1;
        if (f % 50 < 22) buttons[RETRO_DEVICE_ID_JOYPAD_A] = 1;
        if (f % 70 < 6)  buttons[RETRO_DEVICE_ID_JOYPAD_UP] = 1;
        if (f % 90 < 9)  buttons[RETRO_DEVICE_ID_JOYPAD_B] = 1;
    }
    retro_run();
}

static void save_picture(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(2); }
    fprintf(f, "P6\n%d %d\n255\n", NV_MAX_W, NV_MAX_H);
    for (int i = 0; i < NV_MAX_W * NV_MAX_H; i++) {
        uint8_t rgb[3] = { (uint8_t)(g_fb[i] >> 16), (uint8_t)(g_fb[i] >> 8), (uint8_t)g_fb[i] };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static int report(const char *what, int ok) {
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    return ok ? 0 : 1;
}

#endif
