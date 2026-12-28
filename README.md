# Flashlight

A flashlight for Lara, on the strap of her backpack. Press **F** and it really lights up the level: a long, narrow beam in the middle, a weak light
to the sides, and shadows behind the walls. For **Tomb Raider I-III Remastered**, with the new and with the classic graphics. A mod for
[TR Mod Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/flashlight.gif" width="886" alt="Lara switches the flashlight off and on in Lost Valley, then runs down the corridor, with the new and with the classic graphics side by side"></p>

Version 1.0.0. For the Steam build 25209630 of the game, on Windows.

**[Download](https://github.com/trr-mod/flashlight/releases/latest)** · [Install](#install) · [Use](#use) · [Limits](#limits) · [How it works](#how-it-works)

## Install

You need [TR Mod Loader](https://github.com/trr-mod/loader) **1.0.0 or later** first. Then, with the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/flashlight/releases/latest) and extract it anywhere but in the game's folder.
2. Copy what is in `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II, `dist\3` into `3` for III.
   `flashlight.dll` ends up
   in `mods`.
3. Start the game, press F11, open **Loader and mods** and switch on `flashlight.dll`.
4. Start the game again.

## Use

Press F while you play to switch the lamp on and off. It is always off when the game starts. For the rest press F11 and open the page
**Flashlight**:

<p align="center"><img src="docs/colours.gif" width="640" alt="The flashlight's page in the menu: the light goes through its seven colours"></p>

| Setting | |
|---|---|
| Light | switches the lamp on and off, like its key |
| Key | F at first |
| Shoulder | left or right |
| Brightness | from 25 to 200% |
| Reach (blocks) | how far the beam gets, from 4 to 20; a block is as long as the big cubes Lara climbs |
| Light to the sides | how strong the light round the beam is; 0% = only the beam |
| Colour | warm, neutral, cold, red, green, blue or purple |
| Follows the view up and down | the lamp tilts with the camera; off, it only moves with Lara |
| Walls stop the light | off, the light goes through walls: try it if there are dark patches where there should be none |
| Click of the switch | how loud the click is; 0% = no sound |
| State | whether the light could be added to the game's graphics; if not, `loader.log` says why |

The first time you enter a level the game may stop for a second or two while the graphics card prepares the light. It then remembers, until the
driver, the game or the mod changes.

## Limits

- The walls are those of the level's grid: blocks, floors, ceilings, shut doors. Statues, thin columns, enemies and Lara herself are lit but
  cast no shadow.
- Walls stop the light up to about 12 blocks from Lara: with *Reach* set higher, beyond that it goes through them.
- A shut gate stops the light even if it is made of bars. Where two rooms overlap, a little light can get from one to the other.
- The light is not reflected by water, and does not light things drawn as flat pictures, such as flames and splashes.
- Enemies do not notice the flashlight.

## How it works

The mod changes no file. In memory, it adds the light to the 32 kinds of shaders the game draws rooms, objects and characters with
(`src\shaders.cpp`) and has them compiled again (`src\gl.cpp`). With the lamp off the picture is identical to the game's. At every frame it tells
them where the lamp is and where it points (`src\beam.cpp`), and which sectors round Lara are solid (`src\walls.cpp`).

## Languages

The mod speaks the 20 languages of the game and follows the one chosen there. The translations have not been reviewed by native speakers yet:
corrections are welcome.

## For developers

<details>
<summary><b>Building</b></summary>

All you need is PowerShell 7.

    .\build.ps1          # makes flashlight.dll in dist\1\mods, dist\2\mods and dist\3\mods
    .\build.ps1 -Test    # makes it and runs the tests

The first time, the compiler is downloaded into `.toolchain\` (about 180 MB, 700 on disk). It installs nothing: to get rid of it, delete the folder.

The loader's repository is not needed to build. If it is beside this one, in a folder called exactly `tr-mod-loader`, its compiler is used when it
already has it, and once it is built the tests that need it run too:

    git clone https://github.com/trr-mod/loader tr-mod-loader

The tests check the lamp in a simulated game, the walls in all the levels of the three games, and the light in the game's shaders on this
PC's graphics card; they leave pictures to look at in `build\run-...\gl`. The game's folder is only read. What needs the game is skipped if
it is not there.

`sdk\` is a copy of the loader's. To update it, with the two repositories side by side: `.\tools\update-sdk.ps1`. A mod built with a newer SDK than
the loader installed does not start, and the menu says so.

</details>

<details>
<summary><b>Translations</b></summary>

The texts are in English in the code; the translations are in `lang\`, a file for each language with lines `English = translation`. They are put into
the DLL when building, and `build.ps1` checks that they match the code.

</details>

<details>
<summary><b>Publishing a version</b></summary>

1. Change the version in `src\flashlight.cpp` (`TRML_MOD`), in `src\flashlight.rc` (twice) and in this README ("Version ..."). If they
   differ, `build.ps1`
   stops and says so.
2. Try it with `.\build.ps1 -Test` and in the game: GitHub does not have the game, so there the tests that need it are skipped.
3. Commit, and push to `main`.

GitHub then builds it, runs the other tests and publishes the version on the Releases page, with the tag `v<version>`, the zip of `dist` and the
commits since the last version. A push that does not change the version publishes nothing. `.\tools\package.ps1` makes the same zip here, in `build\`.

</details>

<details>
<summary><b>Folders</b></summary>

| | |
|---|---|
| `src` | the mod; the addresses of the games are in `games.h` |
| `lang` | the translations |
| `sdk` | the interface with the loader |
| `tests` | the tests |
| `tools` | the compiler, the check of the translations, the version and the zip, `update-sdk.ps1` |
| `docs` | the pictures of this page |

</details>

## Credits

Part of the addresses of Tomb Raider I come from [Tomb Raider Remastered Remastered](https://github.com/linerec/tr1-remastered-remastered) by
[linerec](https://github.com/linerec) (MIT). Thank you for publishing it as open source!

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
