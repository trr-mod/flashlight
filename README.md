# TRR Mod: Flashlight

A flashlight on the strap of Lara's backpack for **Tomb Raider I-III Remastered**. Press **F** and it really lights up the level: a long beam, a
soft glow around it and shadows behind the walls. Seven colours, adjustable brightness and reach, with both the new and the classic graphics.
Requires [TRR Mod: Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/flashlight.gif" width="886" alt="Lara switches the flashlight off and on in Lost Valley, then runs down the corridor, with the new and with the classic graphics side by side"></p>

Version 1.2.0. For the Steam and GOG versions of the game on Windows (Steam build 25209630, GOG build 60089001912254513), and for
the Gold Edition 1.5.3 installed over either. Other versions, such as the one from the Epic Games Store, are not supported yet.

**[Download](https://github.com/trr-mod/flashlight/releases/latest)** · [Install](#install) · [Use](#use) · [Limits](#limits) · [How it works](#how-it-works)

## Install

You need [TRR Mod: Loader](https://github.com/trr-mod/loader) **1.1.0 or later** installed first (**1.2.0 or later** with the Gold Edition). The steps are the same for Steam, GOG and the Gold Edition. With the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/flashlight/releases/latest) and extract it anywhere outside the game's folder.
2. Copy the contents of `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II and `dist\3` into `3` for III. You only
   need to do this for the games you play. `flashlight.dll` ends up in their `mods` folder.
3. Start the game, press **F11**, open **Loader and mods** and switch on `flashlight.dll`.
4. Restart the game.

| | |
|---|---|
| **Update** | With the game closed, copy the new `flashlight.dll` over the old one in each `mods` folder. Your settings are kept. If you are coming from 1.0.0, update the loader to 1.1.0 first. |
| **Switch it off** | Press F11, open **Loader and mods**, switch off `flashlight.dll` and restart the game. |
| **Uninstall** | With the game closed, delete `flashlight.dll` from the `mods` folders. Your settings are in `mods\flashlight.ini`: delete it too if you do not want to keep them. The mod leaves nothing else behind. |

## Use

Press F while you play to switch the lamp on and off. It is always off when the game starts. Everything else is on the **Flashlight** page of
the menu (F11):

<p align="center"><img src="docs/colours.gif" width="640" alt="The flashlight's page in the menu: the light goes through its seven colours"></p>

<p align="center"><img src="docs/colours-pair.gif" width="886" alt="The seven colours of the light, with the new and with the classic graphics side by side"></p>

| Setting | |
|---|---|
| Light | switches the lamp on and off, like its key |
| Key | F by default |
| Shoulder | left or right |
| Brightness | from 25 to 200% |
| Reach (blocks) | how far the beam gets, from 4 to 20; a block is as long as the big cubes Lara climbs |
| Light to the sides | how strong the light around the beam is; 0% = the beam alone |
| Colour | warm, neutral, cold, red, green, blue or purple |
| Follows the view up and down | on, the lamp tilts with the camera; off, it only moves with Lara |
| Walls stop the light | off, the light goes through walls: try it if you see dark patches where there should be none |
| Click of the switch | how loud the click is; 0% = no sound |
| State | says whether the light could be added to the game's graphics; if it could not, `loader.log` says why |

<p align="center"><img src="docs/swim.gif" width="640" alt="Lara swims through a dark flooded tunnel with the flashlight on, first with the new and then with the classic graphics"></p>

The first time you enter a level, the game may freeze for a second or two while the graphics card prepares the light. After that it is
remembered, until the graphics driver, the game or the mod is updated.

## Limits

- Shadows come from the level's own blocks: walls, floors, ceilings and shut doors. Statues, thin columns, enemies and Lara herself are lit
  but cast no shadow.
- Walls stop the light up to about 12 blocks from Lara. With *Reach* set higher, the light goes through walls beyond that distance.
- A shut gate stops the light even if it is made of bars. Where two rooms overlap, a little light can get from one to the other.
- Water does not reflect the light, and things drawn as flat pictures, such as flames and splashes, are not lit.
- Enemies do not notice the flashlight: it changes only what you see, not how the game plays.

## How it works

The mod changes no file. In memory, it adds the light to the 32 kinds of shaders the game draws rooms, objects and characters with
(`src\shaders.cpp`) and has them compiled again (`src\gl.cpp`). With the lamp off the picture is identical to the game's. At every frame it tells
them where the lamp is and where it points (`src\beam.cpp`), and which sectors round Lara are solid (`src\walls.cpp`).

## Languages

The mod is available in the game's 20 languages and follows the one chosen in the game's options. The translations have not been reviewed by
native speakers yet: corrections are welcome.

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

This mod started from the flashlight of [Tomb Raider Remastered Remastered](https://github.com/linerec/tr1-remastered-remastered) by
[linerec](https://github.com/linerec), which was written for Tomb Raider I. Here it is extended, to Tomb Raider II and III as well, and made
into a stand-alone mod. Part of the addresses of Tomb Raider I come from that project too. Thank you for publishing it as open source!

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
