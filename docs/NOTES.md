# Technical notes

## How it works
- Input: US Wizards & Warriors, 128 KB AxROM (mapper 7). Output: 256 KB AxROM plus a 64-byte `NESV` footer that tells the core about the tall picture: 256 x 344, 52 extra lines above and 55 below.
- Bank 4 holds the added code. The game's NMI at bank 0 `$FF90` goes through it, and it draws the extra lines from the game's own level data in bank 2, using the core's registers from `$4100`.
- Bank 3 `$FF34` continues spider threads into the added area.
- Two small helpers run from RAM at `$06C0-$06C9` and `$06CC-$06E2`.

## Changes
- **1.0.1:** the RAM helpers moved away from `$0100-$0126`. The game keeps its high scores at `$0100-$011D`, so 1st and 2nd place showed garbage. On Windows the window stays open until Enter is pressed. The converted game is the same with or without the Windows change (CRC32 `0d2cc1b7`).
- **1.0.0:** first version, built with Gemini (CRC32 `982bb44f`).

## Tests
- `tests/v3_avatar_suite.c`: loads all 47 rooms, the boss rooms and the ending and checks the tall view. Writes pictures to `/tmp`. Its check [3] (chest) only prints PASS and tests nothing. It reports 0 extended sprites because it only looks after each room's last frame.
- `tests/compare_with_original.c`: same button presses in both games. High scores must match, and with the added code charged no processor time all game memory must match. 1.0.0 fails both, 1.0.1 passes both.
- `tests/tools/`: play a button script in any libretro core, or compare cores.

## Known and open
- With normal timing, some game state (`$0600-$06B1`) drifts from the original from about frame 799. That is timing only: the original drifts too when its NMI is delayed by 60 cycles.
- `$06C0-$06E2` was found free by tracing random play in every room, and the memory comparison agrees. A list of every access from the game's code, and a guided playthrough, are still to do.
- Moving things in the added area, checked over about 94,000 frames in all 47 rooms: below the original view the game's own sprites show (doors, gems, enemies). Above it none ever do, because the NES can't place a sprite above its picture. Only spider threads are extended upward, by added code.
- Not played start to finish.
