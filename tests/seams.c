/* Checks that the game's own picture and the added lines show one and the same level, up to the
 * left and right edge, while a player runs about.
 *
 *   seams <vertical.nes> [frames per run] [-v]
 *
 * With the sprites hidden, it first learns what the added lines show at each place of a level. Then
 * it plays again and compares the game's own picture with that, dot by dot. A tree that is cut
 * off, a column too early or a seam that doesn't fit counts as wrong.
 */
#include "harness.h"

enum { LEVEL_W = 2048, LEVEL_H = 4608, LIVES = 0x77 };

static uint32_t level[LEVEL_H][LEVEL_W];                   /* 0 = not seen yet */

typedef struct { int x, y; } camera_t;
static camera_t camera(void) { return (camera_t){ WORD(0x98), WORD(0x9A) }; }

static void hide_sprites(void) {                           /* all but the one that marks the status bar */
    for (int i = 1; i < 64; i++) g_mapper.oam[i * 4] = 0xF8;
    g_vert_ext.spr_count = 0;
}

static void play_room(const rom_t *rom, int room, unsigned seed, int frames, int learn, long *seen, long *wrong) {
    int steady = 0;
    start_game(rom, room);
    new_player(seed);
    for (int f = 0; f < frames; f++) {
        camera_t before = camera();                        /* the coming picture shows this place */
        int top = g_vert_ext.pad_top;
        int level_on = (g_vert_ext.ctrl & 1) && !(RAM[1] & 8) && RAM[3] == 2 && RAM[0x65D] == room;
        if (level_on) { hide_sprites(); RAM[LIVES] = 2; }
        play_frame();
        camera_t after = camera();
        steady = level_on && abs(after.x - before.x) < 9 && abs(after.y - before.y) < 9 ? steady + 1 : 0;
        if (steady < 90) continue;
        for (int line = 0; line < PLAYFIELD; line++) {
            int y = before.y + line - top, own = line >= top && line < top + PLAY_LINES;
            if (y < 0 || y >= LEVEL_H || own == learn) continue;
            for (int i = 0; i < NV_MAX_W; i++) {
                int x = before.x + i;
                if (x >= LEVEL_W) break;
                uint32_t dot = g_fb[line * NV_MAX_W + i] | 0xFF000000u;
                if (learn) { level[y][x] = dot; continue; }
                if (!level[y][x]) continue;
                seen[i]++;
                wrong[i] += level[y][x] != dot;
            }
        }
    }
}

int main(int argc, char **argv) {
    static const int rooms[] = { 0x00, 0x02, 0x05, 0x06, 0x0D, 0x26 };
    static rom_t rom;
    if (argc < 2) { fprintf(stderr, "usage: %s <vertical.nes> [frames per run] [-v]\n", argv[0]); return 2; }
    int frames = argc > 2 ? atoi(argv[2]) : 2000, show = argc > 3, bad = 0;
    if (frames < 1500) frames = 1500;
    load_rom(argv[1], &rom);
    start_core();
    for (unsigned r = 0; r < sizeof rooms / sizeof *rooms; r++) {
        long seen[NV_MAX_W] = { 0 }, wrong[NV_MAX_W] = { 0 }, all = 0, off = 0, edge = 0;
        memset(level, 0, sizeof level);
        for (int learn = 1; learn >= 0; learn--)
            for (unsigned seed = 5; seed < 100; seed += 31) play_room(&rom, rooms[r], seed, frames, learn, seen, wrong);
        for (int i = 0; i < NV_MAX_W; i++) {
            all += seen[i];
            off += wrong[i];
            if (i < 8) edge += wrong[i];
        }
        int fail = !all || off * 500 > all;                /* more than 1 in 500: doors that open are all right */
        bad += fail;
        if (fail || show) printf("  room %02X: %ld of %ld dots wrong, %ld of them in the 8 at the left edge\n", rooms[r], off, all, edge);
    }
    return report("The game's own picture and the added lines fit together", !bad);
}
