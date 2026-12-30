/* Looks for pop-in: things that appear or vanish in plain sight, above or below the game's own
 * picture. They should come in and leave at the edges of the tall one.
 *
 *   pop_in <original.nes> <vertical.nes> [frames per room] [-v]
 *
 * It only looks at the sprites the core is about to show, not at how the game or the added code
 * keeps track of things. Sprites that touch are one thing. A thing has popped in if nothing was
 * near that spot in the level during the last few frames.
 *
 * Some things come and go in plain sight in the original too: points, smoke, sparks, drops from
 * the ceiling, fire from the lava, blinking gems. So the original is played first, and whatever
 * it does in the middle of its own picture is allowed.
 */
#include "harness.h"

enum { MAX = 64 + NV_EXT_SPR_MAX,
       MEMORY = 8,      /* frames; things may blink for shorter than this */
       NEAR = 28,       /* dots; how far a thing can move or change shape in that time */
       EDGE = 14 };     /* dots; this close to the picture's edge is coming in from outside */

typedef struct { int x, y, tile, colors; } spot_t;         /* x, y in the picture */
typedef struct { spot_t s[MAX]; int n, cam_x, cam_y, room, playing, old_top; } scene_t;
typedef struct { int left, right, top, bottom; } box_t;

static void look(scene_t *s, int original) {
    const nv_ext_state_t *v = &g_vert_ext;
    s->n = 0;
    s->cam_x = WORD(0x98);
    s->cam_y = WORD(0x9A) - v->pad_top;
    s->room = RAM[0x65D];
    s->old_top = v->pad_top;
    s->playing = original ? RAM[0x3F] != 0 : v->ctrl & 1;
    if (WORD(0x9A) > (RAM[0x3F] + 1) * 256)  /* Out of lives, the game goes to level 1 with the */
        s->playing = 0;                                    /* place of the room we jumped to. Never in real play. */
    if (!s->playing) return;
    for (int i = 0; i < 64; i++) {
        const uint8_t *o = &g_mapper.oam[i * 4];
        int y = o[0] + 1;
        if (y >= 240 || !o[1] || (original && y >= PLAY_LINES)) continue;
        s->s[s->n++] = (spot_t){ o[3], y + v->pad_top, o[1], o[2] & 3 };
    }
    for (unsigned i = 0; i < v->spr_count; i++) {
        const nv_ext_spr_t *q = &v->spr_queue[i];
        s->s[s->n++] = (spot_t){ q->x, q->y + v->pad_top, q->tile, q->attr & 3 };
    }
    int kept = 0;
    for (int i = 0; i < s->n; i++)
        if (s->s[i].y > -8 && s->s[i].y < PLAYFIELD) s->s[kept++] = s->s[i];
    s->n = kept;
}

/* Was (or will) something be near this spot in any of the scenes? */
static int seen_near(const scene_t *now, spot_t p, const scene_t *scenes, int skip) {
    for (int k = 0; k <= MEMORY; k++) {
        const scene_t *o = &scenes[k];
        if (k == skip) continue;
        for (int i = 0; i < o->n; i++)
            if (abs(o->s[i].x + o->cam_x - p.x - now->cam_x) <= NEAR &&
                abs(o->s[i].y + o->cam_y - p.y - now->cam_y) <= NEAR) return 1;
    }
    return 0;
}

/* The thing that sprite `first` belongs to. used[] marks its sprites. */
static box_t whole_thing(const scene_t *s, int first, uint8_t *used) {
    box_t b = { s->s[first].x, s->s[first].x, s->s[first].y, s->s[first].y };
    used[first] = 1;
    for (int grown = 1; grown; ) {
        grown = 0;
        for (int i = 0; i < s->n; i++) {
            spot_t p = s->s[i];
            if (used[i] || p.x < b.left - 9 || p.x > b.right + 9 || p.y < b.top - 9 || p.y > b.bottom + 9) continue;
            used[i] = 1;
            grown = 1;
            if (p.x < b.left) b.left = p.x;
            if (p.x > b.right) b.right = p.x;
            if (p.y < b.top) b.top = p.y;
            if (p.y > b.bottom) b.bottom = p.y;
        }
    }
    b.right += 8;
    b.bottom += 8;
    return b;
}

/* Tile and colors of the first sprite of each thing that the original lets come and go */
static uint8_t normal[256][4] = {
    [0xB8] = { [0] = 1 },          /* a water drop forms on the ceiling */
    [0xC5] = { [1] = 1 }           /* fire comes out of the lava, which is always at the bottom */
};

/* The things that are in one of the scenes, but in none of the others */
static int count_pops(const scene_t *window, int which, int frame, const char *word, int learn, int show) {
    const scene_t *now = &window[which];
    uint8_t used[MAX] = { 0 };
    int pops = 0, others = 0;
    for (int k = 0; k <= MEMORY; k++) if (k != which) others += window[k].n;
    if (!others) return 0;                                 /* the game shows everything at once, or nothing */
    for (int i = 0; i < now->n; i++) {
        if (used[i]) continue;
        uint8_t mine[MAX] = { 0 };
        box_t b = whole_thing(now, i, mine);
        int known = 0;
        for (int j = 0; j < now->n; j++) if (mine[j]) {
            used[j] = 1;
            known |= seen_near(now, now->s[j], window, which);
        }
        int middle = (b.top + b.bottom) / 2;
        int from_outside = b.top < EDGE || b.bottom > PLAYFIELD - EDGE || b.left < EDGE || b.right > 256 - EDGE;
        int in_old_picture = b.top > now->old_top + 24 && b.bottom < now->old_top + PLAY_LINES - 24;
        if (known) continue;
        if (learn) {
            if (in_old_picture && b.left >= EDGE && b.right <= 256 - EDGE) normal[now->s[i].tile][now->s[i].colors] = 1;
            continue;
        }
        if (from_outside || (middle > now->old_top + 16 && middle < now->old_top + PLAY_LINES - 16) ||
            normal[now->s[i].tile][now->s[i].colors]) continue;
        pops++;
        if (!show) continue;
        printf("  room %02X frame %5d: something %s at %d,%d (old picture: lines %d to %d), tiles",
               start_room, frame, word, b.left, b.top, now->old_top, now->old_top + PLAY_LINES);
        for (int j = 0; j < now->n; j++) if (mine[j]) printf(" %02X.%d", now->s[j].tile, now->s[j].colors);
        printf("\n");
    }
    return pops;
}

/* Plays every room. Returns the number of things that popped in or out. */
static long play_all(const rom_t *rom, int frames, int learn, int show) {
    static scene_t window[MEMORY + 1];                     /* the last scenes, oldest first */
    long came = 0, went = 0, looked = 0;
    for (int room = 0; room < ROOMS; room++) {
        int steady = 0;                                    /* frames without a jump to another place */
        start_game(rom, room);
        new_player((unsigned)room + 9);
        for (int f = 0; f < frames; f++) {
            play_frame();
            memmove(window, window + 1, MEMORY * sizeof *window);
            look(&window[MEMORY], learn);
            const scene_t *now = &window[MEMORY], *before = &window[MEMORY - 1];
            int moved = abs(now->cam_x - before->cam_x) + abs(now->cam_y - before->cam_y);
            steady = now->playing && now->room == before->room && moved < 32 ? steady + 1 : 0;
            if (steady < 30) continue;                     /* a new room is allowed to appear */
            looked++;
            came += count_pops(window, MEMORY, f, "popped in", learn, show);
            went += count_pops(window, 0, f - MEMORY, "vanished", learn, show);
        }
    }
    if (!learn) printf("  %ld frames in %d rooms: %ld things popped in, %ld vanished\n", looked, ROOMS, came, went);
    return came + went;
}

int main(int argc, char **argv) {
    static rom_t original, vertical;
    if (argc < 3) { fprintf(stderr, "usage: %s <original.nes> <vertical.nes> [frames per room] [-v]\n", argv[0]); return 2; }
    int frames = argc > 3 ? atoi(argv[3]) : 2000, show = argc > 4;
    if (frames < PLAY_FROM + 300) frames = PLAY_FROM + 300;
    load_rom(argv[1], &original);
    load_rom(argv[2], &vertical);
    start_core();
    play_all(&original, 4 * frames, 1, 0);
    if (show) {
        printf("  The original lets these come and go (tile.colors):");
        for (int t = 0; t < 256; t++) for (int c = 0; c < 4; c++) if (normal[t][c]) printf(" %02X.%d", t, c);
        printf("\n");
    }
    return report("Nothing pops in or out above or below the game's own picture", play_all(&vertical, frames, 0, show) == 0);
}
