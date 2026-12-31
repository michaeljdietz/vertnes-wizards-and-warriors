# Technical notes

## How it works
- Input: US Wizards & Warriors, 128 KB AxROM (mapper 7). Output: 256 KB AxROM plus a 64-byte `NESV` footer that tells the core about the tall picture: 256 x 344, 52 extra lines above and 55 below.
- Bank 4 holds the added code. The game's NMI at bank 0 `$FF90` goes through it, and it draws the extra lines from the game's own level data in bank 2, using the core's registers from `$4100`.
- `runtime.s` is all the added game code, as assembly text. `asm6502.c` assembles it into the ROM.
- **Things in the added area:** the NES can't place a sprite above its picture, and the game skips what is outside. After the level strips, bank 4 runs the game's own drawing code again and collects those sprites for the core's extra sprite list. Doors, gems and creatures that have no slot yet are drawn from the room's list the way they will first look. Treasure-room gems, points and sparkles have their own code in the game, so they do here too.
- **Edges:** the game hides the left 8 dots on the console and loads new columns there. Two tile columns are drawn over them (core surfaces 3 and 2). The bands are 32 tiles wide and wrap, so their column 0 holds what belongs at the right edge.
- **Flyers and spiders** start outside the tall picture, and leave when they are out of it. Things from the room's list keep the game's own rule, because there are only 8 slots for them.
- **"Thou hath discovered"** pages: the added area is black while bit 3 of `$01` is set.
- Two small helpers run from RAM at `$06C0-$06C9` and `$06CC-$06E2`.

## Changes
- **1.1.2:** no more one-frame blink when a thing crosses the edge of the old picture (CRC32 `277b7cfe`).
- **1.1.1:** no more sliced trees at the left edge, and no wrong sliver at the right edge of the added lines. About a quarter less work for the emulator. Best with core 3.0.6; with older cores part of the left edge stays wrong (CRC32 `5bc6aca2`).
- **1.1.0:** doors, gems, chests and enemies show in the whole picture and nothing pops into view at the old edges. Flyers and spiders start beyond the new edges. No more pieces of the level around "Thou hath discovered" pages (CRC32 `041107ff`).
- **1.0.1:** the RAM helpers moved away from `$0100-$0126`. The game keeps its high scores at `$0100-$011D`, so 1st and 2nd place showed garbage. On Windows the window stays open until Enter is pressed. The converted game is the same with or without the Windows change (CRC32 `0d2cc1b7`).
- **1.0.0:** first version, built with Gemini (CRC32 `982bb44f`).

## Tests
`make test CORE=... ROM=...` runs all five. All pass on 1.1.2 with core 3.0.6. They share `tests/harness.h`.
- `tests/rooms.c`: all 47 rooms have the right layout. Opens a door to a gem page and loses the last life, and checks that both pages are clean and the level comes back. 1.0.1 fails both.
- `tests/jumping.c`: moves the camera up and down so that meat, keys, chests, doors and eagles in the forest cross the old edges, and looks for them on every frame. Fails on 1.0.1 (missing in 38 of 100 frames) and 1.1.1 (59 frames), passes on 1.1.2. A gap is allowed only when the game's own sprite list is full: then the original flickers, too.
- `tests/seams.c`: the game's own picture and the added lines must show the same level, dot by dot, up to both edges. 1.0.1 has 2 to 7 wrong dots in 100 in some levels, 1.1.1 at most 2 in 1,000 (doors that stand open).
- `tests/pop_in.c`: watches the sprites on screen for things that appear or vanish in plain sight above or below the old picture. It first plays the original to learn what comes and goes there by design (points, smoke, sparks, blinking gems). 1.0.1 fails with hundreds of cases, 1.1.0 has none.
- `tests/compare_with_original.c`: same button presses in both games. High scores must match. With the added code charged no time, and flyers told to use the old picture, all game memory must match.
- `tests/tools/`: play a button script in any libretro core, or compare cores.

## Known and open
- With normal timing, some game state (`$0600-$06B1`) drifts from the original from about frame 799. That is timing only: the original drifts too when its NMI is delayed by 60 cycles.
- The added code uses `$06B3-$06FF`. The game's own code uses nothing above `$06B2`.
- Enemies live a little longer than in the original, since they leave later.
- A thing from the room's list can be seen in the added area before it has a slot. It does nothing until it nears the old picture, as in the original.
- Not played start to finish.
- A door that is open in the game's own picture is drawn closed while it is in the added lines.
- Tests must not write to `$48` during play: it looks like the health, but the level code uses it too.
