# Technical notes

## How it works
- Input: US Wizards & Warriors, 128 KB AxROM (mapper 7). Output: 256 KB AxROM plus a 64-byte `NESV` footer that tells the core about the tall picture: 256 x 344, 52 extra lines above and 55 below.
- Bank 4 holds the added code. The game's NMI at bank 0 `$FF90` goes through it, and it draws the extra lines from the game's own level data in bank 2, using the core's registers from `$4100`.
- `runtime.s` is all the added game code, as assembly text. `asm6502.c` assembles it into the ROM.
- **Things in the added area:** the NES can't place a sprite above its picture, and the game skips what is outside. After the level strips, bank 4 runs the game's own drawing code again and collects those sprites for the core's extra sprite list. Doors, gems and creatures that have no slot yet are drawn from the room's list the way they will first look. Treasure-room gems, points and sparkles have their own code in the game, so they do here too.
- **Flyers and spiders** start outside the tall picture, and leave when they are out of it. Things from the room's list keep the game's own rule, because there are only 8 slots for them.
- **"Thou hath discovered"** pages: the added area is black while bit 3 of `$01` is set.
- Two small helpers run from RAM at `$06C0-$06C9` and `$06CC-$06E2`.

## Changes
- **1.1.0:** doors, gems, chests and enemies show in the whole picture and nothing pops into view at the old edges. Flyers and spiders start beyond the new edges. No more pieces of the level around "Thou hath discovered" pages (CRC32 `041107ff`).
- **1.0.1:** the RAM helpers moved away from `$0100-$0126`. The game keeps its high scores at `$0100-$011D`, so 1st and 2nd place showed garbage. On Windows the window stays open until Enter is pressed. The converted game is the same with or without the Windows change (CRC32 `0d2cc1b7`).
- **1.0.0:** first version, built with Gemini (CRC32 `982bb44f`).

## Tests
`make test CORE=... ROM=...` runs all three. All pass on 1.1.0 with core 3.0.5. They share `tests/harness.h`.
- `tests/rooms.c`: all 47 rooms have the right layout. Opens a door to a gem page and checks that the page is clean and the level comes back. 1.0.1 fails it.
- `tests/pop_in.c`: watches the sprites on screen for things that appear or vanish in plain sight above or below the old picture. It first plays the original to learn what comes and goes there by design (points, smoke, sparks, blinking gems). 1.0.1 fails with hundreds of cases, 1.1.0 has none.
- `tests/compare_with_original.c`: same button presses in both games. High scores must match. With the added code charged no time, and flyers told to use the old picture, all game memory must match.
- `tests/tools/`: play a button script in any libretro core, or compare cores.

## Known and open
- With normal timing, some game state (`$0600-$06B1`) drifts from the original from about frame 799. That is timing only: the original drifts too when its NMI is delayed by 60 cycles.
- The added code uses `$06B3-$06FF`. The game's own code uses nothing above `$06B2`.
- Enemies live a little longer than in the original, since they leave later.
- A thing from the room's list can be seen in the added area before it has a slot. It does nothing until it nears the old picture, as in the original.
- Not played start to finish.
