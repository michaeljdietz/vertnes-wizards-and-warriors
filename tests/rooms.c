/* Loads every room and checks the tall picture's layout, then opens a chest for its page.
 *
 *   rooms <vertical.nes> [folder for pictures]
 */
#include "harness.h"

/* Dots of the picture that are not black, from line `from` up to `to` */
static int lit(int from, int to) {
    int n = 0;
    for (int i = from * NV_MAX_W; i < to * NV_MAX_W; i++) n += (g_fb[i] & 0xFFFFFF) != 0;
    return n;
}

static int layout_ok(void) {
    return (g_vert_ext.ctrl & 1) && g_vert_ext.pad_top + g_vert_ext.pad_bot == ADDED_LINES
        && lit(PLAYFIELD, NV_MAX_H) > 100;                 /* the status bar */
}

static int check_rooms(const rom_t *rom, const char *folder) {
    int bad = 0;
    for (int room = 0; room < ROOMS; room++) {
        start_game(rom, room);
        new_player((unsigned)room + 9);
        for (int f = 0; f < 900; f++) play_frame();
        if (!layout_ok()) { printf("  room %02X: wrong layout\n", room); bad++; }
        if (folder) {
            char path[600];
            snprintf(path, sizeof path, "%s/room_%02X.ppm", folder, room);
            save_picture(path);
        }
    }
    return report("All rooms have the tall picture and the status bar", !bad);
}

/* Room 3 has a door to a gem page: gives the knight all keys and puts him on it. The page must be
 * black above and below, and the level must be back afterwards. */
static int check_found_page(const rom_t *rom) {
    enum { DOOR = 0x12, KEYS = 0x630, KIND = 0x4C8 };
    static const int place[4] = { 0x3BA, 0x48C, 0x3D8, 0x4AA };
    int moved = 0, pages = 0, dirty = 0, after = 0;
    start_game(rom, 3);
    new_player(3 + 9);
    for (int f = 0; f < 1500; f++) {
        play_frame();
        if (f == 900) memset(RAM + KEYS, 1, 4);
        for (int slot = 0x13; f >= 900 && !moved && slot < 0x1B; slot++) if (RAM[KIND + slot] == DOOR) {
            for (int i = 0; i < 4; i++) RAM[place[i]] = RAM[place[i] + slot];
            moved = 1;
        }
        int page = (RAM[1] & 8) != 0;                      /* the page has its own sprite tiles */
        if (moved && page && ++pages > 20) {
            int top = g_vert_ext.pad_top;
            dirty += lit(0, top) + lit(top + PLAY_LINES, PLAYFIELD) != 0;
        }
        if (pages && !page) after = lit(0, PLAYFIELD) > 1000;
    }
    printf("  page shown for %d frames, %d of them with something around it\n", pages, dirty);
    return report("\"Thou hath discovered\" is a clean page, and the level comes back", pages > 60 && !dirty && after);
}

/* The last life goes: "GAME OVER ... CONTINUE" must be black above and below, too. The knight runs
 * about in the forest without spare lives until something has hit him often enough. */
static int check_game_over(const rom_t *rom) {
    enum { LIVES = 0x77, GAME_OVER = 0x14 };
    int pages = 0, dirty = 0;
    start_game(rom, 0);
    new_player(9);
    for (int f = 0; f < 12000 && pages < 200; f++) {
        if (pages) {                                       /* any button would go on */
            memset(buttons, 0, sizeof buttons);
            retro_run();
        } else play_frame();
        if (f < 900) continue;
        if (RAM[3] == 2) RAM[LIVES] = 0;
        if (RAM[3] == GAME_OVER && ++pages > 30) {
            int top = g_vert_ext.pad_top;
            dirty += lit(0, top) + lit(top + PLAY_LINES, PLAYFIELD) != 0;
        }
    }
    printf("  game over shown for %d frames, %d of them with something around it\n", pages, dirty);
    return report("The continue page is clean", pages >= 60 && !dirty);
}

int main(int argc, char **argv) {
    static rom_t rom;
    if (argc < 2) { fprintf(stderr, "usage: %s <vertical.nes> [folder for pictures]\n", argv[0]); return 2; }
    load_rom(argv[1], &rom);
    start_core();
    return check_rooms(&rom, argc > 2 ? argv[2] : NULL) | check_found_page(&rom) | check_game_over(&rom);
}
