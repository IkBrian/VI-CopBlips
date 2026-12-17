<div align="center">

<img src="docs/modpage/icon.png" width="96" alt="VI-CopBlips icon">

# VI-CopBlips

**Police back on your GTA VI minimap.**

GTA VI took the cop dots off the minimap. VI-CopBlips puts them back as red and blue flashing dots, like in GTA V.
It's one small DLL with no other mods needed.

[**Download**](https://github.com/IkBrian/VI-CopBlips/releases/latest) ·
[Install](#install) ·
[What you get](#what-you-get) ·
[Build from source](#build-from-source)

[![Release](https://img.shields.io/github/v/release/IkBrian/VI-CopBlips?style=flat-square&color=c9349b&label=release)](https://github.com/IkBrian/VI-CopBlips/releases/latest)
[![License](https://img.shields.io/github/license/IkBrian/VI-CopBlips?style=flat-square&color=ff9b55)](LICENSE)
![C++](https://img.shields.io/badge/C++-00599C?style=flat-square&logo=cplusplus&logoColor=white)

<img src="docs/modpage/banner.png" width="640" alt="VI-CopBlips: red and blue cop dots on the minimap">

<sub>Images are illustrations, not game screenshots.</sub>

</div>

> [!IMPORTANT]
> VI-CopBlips works with **one game build only**: the Xbox Series ("Scarlett") version **1.0.2.1**. On any other build
> it doesn't start, and the game runs as normal. Use it with your own copy of the game, in **story mode only**.
>
> Made for **VODKA by Skuza**. Other runners haven't been tested, but should work if they run the same build and can
> load a DLL into the game.

## Install

1. Download `VI-CopBlips.dll` from the [latest release](https://github.com/IkBrian/VI-CopBlips/releases/latest).
2. Put it in the `mods` folder next to VODKA: `VODKA\mods\VI-CopBlips.dll`.
3. Start the game through VODKA as usual. The dots appear once you're in the world.

To remove it, close the game and delete `VI-CopBlips.dll` from the `mods` folder.

## What you get

<img src="docs/modpage/gallery-2-vehicles.png" width="640" alt="Cops in one car share a bigger dot; on foot each has their own">

- **Cop dots:** every police officer within 200 m gets a dot on the minimap and the map, which follows them around.
- **Red and blue:** the dots switch between red and blue every half second.
- **Police cars:** cops in the same car share one bigger dot. When they get out, each gets their own small dot.
- **Gone when it's over:** a dot disappears when its cop dies or moves out of range.
- **Minimap only:** nothing is drawn over the cops themselves in the world.

## Works with

- **VI Trainer** and **VI-Presence:** tested together, no problems.
- **VISE:** not compatible. Both hook the same part of the game, so VI-CopBlips doesn't start when VISE is installed,
  and says so in its log.

## Settings

The settings are at the top of `VI-CopBlips.cpp`: the range (200 m), the colour switch speed (500 ms), the size of
the shared car dot and the most dots at once (40). Change them and [build](#build-from-source) your own DLL.

## How it works

- Ten times a second, it looks for police in the game's list of people and moves their dots.
- Each person is checked once, when they appear, so the work per update stays tiny: about 0.02 ms in testing.
- The dots are the game's own map blips, with the game's person-dot style and its red and blue colours.
- It never touches your save files. A log is written to `mods\VI-CopBlips.log`.

## Build from source

You need Visual Studio (or the Build Tools) with the **C++ desktop** workload.

```bat
build.bat
```

This creates `VI-CopBlips.dll`. To install it straight into VODKA, set `VODKA_DIR` first:

```bat
set VODKA_DIR=C:\Games\VODKA
build.bat
```

`tools/make_modpage_images.py` draws the images in `docs/modpage` (needs Python with Pillow).

## Credits

- **[VISE](https://github.com/letilav0/VISE)** by letilav0 (MIT): the script interpreter hook point, the ped pool
  layout, and the map blip research for this game build.
- **[ragetools/vi-natives](https://github.com/ragetools/vi-natives):** native names and argument layouts.
- **[cop-blips](https://github.com/PhialsBasement/cop-blips)** by PhialsBasement: its README documents the game's
  person-dot blip style and red/blue colour values that VI-CopBlips uses. No code from it is used.
- The game-calling runtime comes from **[VI Trainer](https://github.com/IkBrian/VI-Trainer)**.

See [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). VI-CopBlips is released under the [MIT License](LICENSE).
It is a fan-made mod and is not affiliated with Rockstar Games or Take-Two Interactive.
