/* Jumps up and down so that things keep crossing the top and bottom edge of the game's own
 * picture, and checks on every single frame that they stay visible.
 *
 *   jumping <vertical.nes> [-v]
 *
 * It takes the things from the level's own list in bank 2 of the ROM: meat, keys, chests, doors
 * and sitting eagles in the forest. The knight is held in place, so nothing can be picked up.
 */
#include "harness.h"

enum { MEAT = 0x0B, LIST_GRID = 0x9F, LIST_X = 0xA1, LIST_Y = 0xA3, LIST_KIND = 0xA9,
       GRID_ROW = 0x5E6, STATE = 0x700, TAKEN = 0x80, LIVES = 0x77, HEIGHT = 60 };

typedef struct { int number, kind, x, y; } thing_t;

static uint8_t list_byte(int pointer, int index) {
    return g_mapper.prg_rom[2 * 0x8000 + ((WORD(pointer) + index) & 0x7FFF)];
}

static int read_list(thing_t *t, int max) {
    int n = 0;
    for (int row = 0; row < 2 * (RAM[0x3F] + 1); row++) for (int col = 0; col < 2 * (RAM[0x3E] + 1); col++) {
        int entry = RAM[GRID_ROW + row] + col;
        if (entry < RAM[0xD2] || entry >= RAM[0xD3]) continue;
        int i = list_byte(LIST_GRID, entry);
        if (i & 0x80 || n == max) continue;
        thing_t a = { i, list_byte(LIST_KIND, i), list_byte(LIST_X, i) + (col >> 1) * 256, list_byte(LIST_Y, i) + (row >> 1) * 256 };
        if ((a.x & 0x80) >> 7 == (col & 1) && (a.y & 0x80) >> 7 == (row & 1)) t[n++] = a;
    }
    return n;
}

static void hold_knight(int x, int y) {
    RAM[0x3BA] = (uint8_t)x; RAM[0x48C] = (uint8_t)(x >> 8);
    RAM[0x3D8] = (uint8_t)y; RAM[0x4AA] = (uint8_t)(y >> 8);
}

static int sprite_near(int x, int y) {                     /* x, y in the picture */
    const nv_ext_state_t *v = &g_vert_ext;
    for (int i = 1; i < 64; i++) {
        const uint8_t *o = &g_mapper.oam[i * 4];
        if (o[0] < 239 && abs(o[3] + 4 - x) < 14 && abs(o[0] + 1 + 4 + v->pad_top - y) < 16) return 1;
    }
    for (unsigned i = 0; i < v->spr_count; i++)
        if (abs(v->spr_queue[i].x + 4 - x) < 14 && abs(v->spr_queue[i].y + 4 + v->pad_top - y) < 16) return 1;
    return 0;
}

/* With all 64 sprites in use, the original skips things every other frame, too. The game's drawing
 * loop ends at $F9DE or later in bank 3; its place in the sprite list is $68, 0 when full. */
static int list_was_full;
static void watch_list(ww_cpu_t *c) {
    if (g_mapper.active_bank != 3 || RAM[0x6E7]) return;   /* not while the added code draws */
    if (c->pc == 0xF9CB) list_was_full = 0;
    if (c->pc >= 0xF700 && RAM[0x68] == 0) list_was_full = 1;
}

int main(int argc, char **argv) {
    static rom_t rom;
    static thing_t list[128];
    if (argc < 2) { fprintf(stderr, "usage: %s <vertical.nes> [-v]\n", argv[0]); return 2; }
    int show = argc > 2, tested = 0, meat = 0;
    long seen = 0, missing = 0, crossed = 0;
    load_rom(argv[1], &rom);
    start_core();
    each_instruction = watch_list;
    start_game(&rom, 0);
    new_player(9);
    for (int f = 0; f < 900; f++) play_frame();
    memset(buttons, 0, sizeof buttons);
    int count = read_list(list, 128),
        x = RAM[0x3BA] + RAM[0x48C] * 256, y = RAM[0x3D8] + RAM[0x4AA] * 256;
    for (int i = 0; i < count; i++) for (int edge = 0; edge < 2; edge++) {
        const thing_t *t = &list[i];
        int kind_ok = t->kind == MEAT || (t->kind >= 4 && t->kind <= 0x0A);     /* they never blink on purpose */
        int to_x = t->x + (t->x > 400 ? -60 : 60), inside = -1;
        int middle = t->y - (edge ? PLAY_LINES : 0);       /* the camera with the thing right at the edge */
        long before = missing;
        if (!kind_ok || middle < HEIGHT || middle > 844 - HEIGHT || t->x < 200) continue;
        for (int f = 0; f < 1300; f++) {
            /* The camera follows once the knight is near an edge, so he pushes it to and fro */
            int cam = WORD(0x9A), goal = middle + (f % 160 < 80 ? HEIGHT / 2 : -HEIGHT / 2);
            int dx = to_x - x, dy = goal > cam ? 3 : goal < cam ? -3 : 0;
            if (y + dy > cam + 165 || y + dy < cam + 12) dy = y > cam + 165 ? -3 : y < cam + 12 ? 3 : 0;
            x += dx > 3 ? 3 : dx < -3 ? -3 : dx;
            y += dy > 3 ? 3 : dy < -3 ? -3 : dy;
            hold_knight(x, y);
            RAM[LIVES] = 2;
            retro_run();
            if (f < 700 || !(g_vert_ext.ctrl & 1) || RAM[3] != 2 || RAM[STATE + t->number] & TAKEN) continue;
            int px = t->x - WORD(0x98), py = t->y - WORD(0x9A);
            if (px < 20 || px > 236 || py + g_vert_ext.pad_top < 20 || py + g_vert_ext.pad_top > PLAYFIELD - 20) continue;
            int now_inside = py >= 0 && py < PLAY_LINES;
            crossed += inside >= 0 && now_inside != inside;
            inside = now_inside;
            seen++;
            missing += !sprite_near(px, py + g_vert_ext.pad_top) && !(now_inside && list_was_full);
        }
        if (inside < 0) continue;
        tested++;
        meat += t->kind == MEAT;
        if (show) printf("  thing %02X, kind %02X, at the %s edge: missing in %ld frames\n", t->number, t->kind, edge ? "bottom" : "top", missing - before);
    }
    printf("  %d places (%d with meat), edge crossed %ld times: missing in %ld of %ld frames\n", tested, meat, crossed, missing, seen);
    return report("Things stay visible while the knight jumps", tested > 10 && meat && crossed > 50 && !missing);
}
