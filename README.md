# vertnes-wizards-and-warriors

Turns the NES game **Wizards & Warriors** into a tall game for vertical screens, such as an arcade cabinet with an upright monitor. You see more of the forest and castles above and below you, and it plays the same.

![Left: original view. Right: vertical version](docs/before-after.png)

This is a small converter. You give it your own copy of the game and it writes a new, vertical one. **No game is included here.**

## What you need

1. **Your own copy** of Wizards & Warriors, US version, as a `.nes` file. The converter checks it and refuses any other version.
2. **The converter** for your computer, from the table below. Nothing to install or compile.
3. **The vertical NES core** for RetroArch or RetroPie, to play the result. It has its own repository, [vertnes-libretro](https://github.com/michaeljdietz/vertnes-libretro). Normal NES emulators don't have the tall screen.

## Convert the game

| Your computer | Download |
|---|---|
| Windows | [ww_transform-1.0.1-windows.exe](downloads/ww_transform-1.0.1-windows.exe?raw=true) |
| Mac, M1 or newer | [ww_transform-1.0.1-mac-apple-silicon](downloads/ww_transform-1.0.1-mac-apple-silicon?raw=true) |
| Mac, Intel | [ww_transform-1.0.1-mac-intel](downloads/ww_transform-1.0.1-mac-intel?raw=true) |
| Linux PC | [ww_transform-1.0.1-linux-pc](downloads/ww_transform-1.0.1-linux-pc?raw=true) |
| RetroPie | [ww_transform-1.0.1-retropie](downloads/ww_transform-1.0.1-retropie?raw=true) |
| Linux on 64-bit ARM | [ww_transform-1.0.1-linux-arm64](downloads/ww_transform-1.0.1-linux-arm64?raw=true) |

**Windows:** drag your `.nes` file onto the downloaded program. If Windows warns about an unknown program, choose **More info**, then **Run anyway**.

**Mac, Linux, RetroPie:** open a terminal in the download folder and run these, with your own file names:

```
chmod +x ww_transform-*
./ww_transform-1.0.1-retropie "Wizards & Warriors.nes"
```

On a Mac, run `xattr -d com.apple.quarantine ww_transform-*` first if it says the program can't be opened.

The new game appears next to your original as `Wizards & Warriors (Vert).nes`. Your original isn't changed.

## Play it

Open the new file with the vertical NES core. The picture is 256 × 344, already upright. If your monitor is turned on its side, use the same rotation setting as for your other vertical games.

Select + Up switches between the tall view and the original one.

## If it says REJECTED

- **SHA-1 mismatch:** a different version of the game, or a modified file. The US version's game data has SHA-1 `0305a626acdc6523ff168725c402c6f81ec5b106` (without the 16-byte header).
- **Not a valid 128KB iNES ROM:** probably a zip. Unzip it first.

A correct result is 262,224 bytes with CRC32 `0d2cc1b7`.

## For developers

```
make                                    # build the converter
make test CORE=../vertnes-libretro ROM=/path/to/game.nes
./release.sh                            # rebuild the downloads folder
```

The tests need the core's source code and your own game file. See [docs/NOTES.md](docs/NOTES.md) for how it works, what is tested and what isn't.
