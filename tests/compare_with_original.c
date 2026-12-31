/* Runs the original and the vertical ROM with the same button presses, from the title screen and
 * from every room, and compares the game's memory frame by frame.
 *
 *   compare_with_original <original.nes> <vertical.nes> [frames per run, default 2000]
 *
 * Pass 1: normal timing. The high-score table ($0100-$011D) must never differ.
 * Pass 2: the added code costs no processor time, and the game is told that only its own picture
 *         is visible, so that creatures start and leave where they used to. Then all game memory
 *         must be identical, which shows that the added code overwrites nothing.
 */
#include "harness.h"

enum { NEW_RAM = 0x6B3, NEW_RAM_END = 0x700, RAM_EXIT = 0x6C0,         /* see runtime.s */
       V_ON = 0x6E3, V_TOP = 0x6E4, V_LOW = 0x6E5, V_COLLECT = 0x6E7 };

static int in_added;
static uint64_t last_cycles;

static int collecting;

static int is_added(const ww_cpu_t *c) {
    unsigned pc = c->pc, bank = g_mapper.active_bank;
    if (collecting) return 1;                              /* the game's drawing code, called by the added code */
    return bank >= 4 || (pc >= NEW_RAM && pc < NEW_RAM_END)
        || (bank == 0 && ((pc >= 0xFF54 && pc <= 0xFF63) || (pc >= 0xFFE5 && pc <= 0xFFF9)))
        || (bank == 3 && ((pc >= 0xFF34 && pc <= 0xFF68) || pc == 0xFA77)
                      && pc != 0xFF42);                /* the instruction moved there from $FA77 */
}

static void make_added_free(ww_cpu_t *c) {
    collecting = RAM[V_COLLECT] != 0;
    if (c->pc == RAM_EXIT) {
        RAM[V_ON] = 0;
        RAM[V_TOP] = 16;
        RAM[V_LOW] = 232;
        RAM[V_LOW + 1] = 0;
    }
    if (in_added) c->cycles = last_cycles;
    in_added = is_added(c);
    last_cycles = c->cycles;
}

/* Everything except the stack, what the original never uses, and $0350-$036F: there the drawing
 * code builds sprite lists right before it draws them */
static int same_memory(const uint8_t *a, const uint8_t *b) {
    return !memcmp(a, b, 0x11E) && !memcmp(a + 0x200, b + 0x200, 0x150) && !memcmp(a + 0x370, b + 0x370, NEW_RAM - 0x370)
        && !memcmp(a + NEW_RAM_END, b + NEW_RAM_END, 0x800 - NEW_RAM_END);
}

int main(int argc, char **argv) {
    static rom_t original, vertical;
    if (argc < 3) { fprintf(stderr, "usage: %s <original.nes> <vertical.nes> [frames]\n", argv[0]); return 2; }
    int frames = argc > 3 ? atoi(argv[3]) : 2000;
    if (frames < 1000) frames = 1000;
    load_rom(argv[1], &original);
    load_rom(argv[2], &vertical);
    uint8_t *record = malloc((size_t)frames * 2048);
    if (!record) return 2;
    start_core();
    long bad_scores = 0;
    int bad_runs = 0;
    for (int room = TITLE_SCREEN; room < ROOMS; room++) {
        for (int run = 0; run < 3; run++) {                /* original, pass 1, pass 2 */
            int first = -1, different = 0;
            in_added = 0;
            each_instruction = run == 2 ? make_added_free : NULL;
            start_game(run ? &vertical : &original, room);
            new_player((unsigned)(room + 9));
            for (int f = 0; f < frames; f++) {
                uint8_t *r = record + (size_t)f * 2048;
                play_frame();
                if (run == 0) memcpy(r, RAM, 2048);
                if (run == 1) bad_scores += memcmp(r + 0x100, RAM + 0x100, 0x1E) != 0;
                /* Two frames in a row: a picture may start in the middle of a calculation */
                different = run == 2 && !same_memory(r, RAM) ? different + 1 : 0;
                if (first < 0 && different == 2) first = f - 1;
            }
            if (first >= 0) { bad_runs++; printf("  room %02X: memory differs from frame %d\n", room & 0xFF, first); }
        }
    }
    free(record);
    printf("  %ld wrong high-score tables in %d frames, memory differs in %d of %d runs\n",
           bad_scores, (ROOMS + 1) * frames, bad_runs, ROOMS + 1);
    return report("The high-score table stays intact", !bad_scores) | report("The added code overwrites nothing", !bad_runs);
}
