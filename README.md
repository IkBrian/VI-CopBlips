<div align="center">

<img src="docs/modpage/banner.png" width="100%" alt="VI-CopBlips: red and blue cop dots on the GTA VI minimap">

### Police back on your GTA VI minimap

GTA VI took the cop dots off the minimap. VI-CopBlips puts them back as red and blue flashing dots, like in GTA V.

<a href="https://github.com/IkBrian/VI-CopBlips/releases/latest"><img src="https://img.shields.io/badge/Download-VI--CopBlips.dll-c9349b?style=for-the-badge&logo=github&logoColor=white" alt="Download VI-CopBlips.dll"></a>

[![Release](https://img.shields.io/github/v/release/IkBrian/VI-CopBlips?style=flat-square&color=c9349b&label=release)](https://github.com/IkBrian/VI-CopBlips/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/IkBrian/VI-CopBlips/total?style=flat-square&color=8e2a8c)](https://github.com/IkBrian/VI-CopBlips/releases)
[![License](https://img.shields.io/github/license/IkBrian/VI-CopBlips?style=flat-square&color=ff9b55)](LICENSE)
![C++](https://img.shields.io/badge/C++-00599C?style=flat-square&logo=cplusplus&logoColor=white)

**[Install](#install)** · **[What you get](#what-you-get)** · **[Works with](#works-with)** ·
**[Settings](#settings)** · **[More mods](#more-gta-vi-mods)**

<table>
<tr>
<td align="center" width="25%">🚨<br><b>Red and blue</b><br><sub>Flashing dots, like in GTA V</sub></td>
<td align="center" width="25%">🚓<br><b>Police cars</b><br><sub>One bigger dot per car</sub></td>
<td align="center" width="25%">⚡<br><b>Tiny cost</b><br><sub>About 0.02 ms per update</sub></td>
<td align="center" width="25%">🧩<br><b>One DLL</b><br><sub>Drop it in, no other mods needed</sub></td>
</tr>
</table>

</div>

> [!IMPORTANT]
> VI-CopBlips works with **one game build only**: the Xbox Series ("Scarlett") version **1.0.2.1**. On any other build
> it doesn't start, and the game runs as normal. Use it with your own copy of the game, in **story mode only**.
>
> It works with any runner that runs this build and can load a DLL into the game.

## Install

> [!TIP]
> Three steps, about a minute.

1. **Download** `VI-CopBlips.dll` from the [latest release](https://github.com/IkBrian/VI-CopBlips/releases/latest).
2. **Drop it** in your runner's `mods` folder, for example `VODKA\mods\VI-CopBlips.dll`.
3. **Play.** Start the game as usual. The dots appear once you're in the world.

To remove it, close the game and delete `VI-CopBlips.dll` from the `mods` folder.

## What you get

<table>
<tr>
<td width="50%"><img src="docs/modpage/gallery-1-minimap.png" alt="Every officer within 200 m gets a dot that follows them"></td>
<td width="50%"><img src="docs/modpage/gallery-3-flash.png" alt="The dots switch between red and blue every half second"></td>
</tr>
<tr>
<td colspan="2" align="center"><img src="docs/modpage/gallery-2-vehicles.png" width="640" alt="Cops in one car share a bigger dot; on foot each has their own"></td>
</tr>
</table>

<p align="center"><sub>Images are illustrations, not game screenshots.</sub></p>

- **Cop dots:** every police officer within 200 m gets a dot on the minimap and the map, which follows them around.
- **Red and blue:** the dots switch between red and blue every half second.
- **Police cars:** cops in the same car share one bigger dot. When they get out, each gets their own small dot.
- **Gone when it's over:** a dot disappears when its cop dies or moves out of range.
- **Minimap only:** nothing is drawn over the cops themselves in the world.

## Works with

| Mod | Status |
| --- | --- |
| **[VI Trainer](https://github.com/IkBrian/VI-Trainer)** | ✅ Tested together, no problems |
| **[VI&#8209;Presence](https://github.com/IkBrian/VI-Presence)** | ✅ Tested together, no problems |
| **[VISE](https://github.com/letilav0/VISE)** | Use the optional VISE `.asi` build below. |

## Settings

The settings are at the top of `VI-CopBlips.cpp`. Change them and [build](#for-developers) your own DLL.

| Setting | Default |
| --- | --- |
| Range | 200 m |
| Colour switch speed | 500 ms |
| Shared car dot size | 1.4× |
| Most dots at once | 40 |

## For developers

<details>
<summary><b>How it works</b></summary>

<br>

- Ten times a second, it looks for police in the game's list of people and moves their dots.
- Each person is checked once, when they appear, so the work per update stays tiny: about 0.02 ms in testing.
- The dots are the game's own map blips, with the game's person-dot style and its red and blue colours.
- It never touches your save files. A log is written to `mods\VI-CopBlips.log`.

</details>

<details>
<summary><b>Build from source</b></summary>

<br>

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


### VISE build

The VISE build uses VISE's script tick and native dispatcher, with the same police detection and map blips. It targets GTA VI Scarlett 1.0.2.1 and VISE ABI 1.7 (tested with VISE 0.6.2).

Download the [VISE Developer SDK](https://github.com/letilav0/VISE/releases/tag/v0.6.2), then set `VISE_SDK_INCLUDE` to the folder containing `vise.h`:

```bat
set "VISE_SDK_INCLUDE=C:\path\to\vise-sdk\include"
build.bat vise
```

With the game closed, put `VI-CopBlips.asi` in the runner's `plugins` folder. If you previously installed `VI-CopBlips.dll`, move it out of `mods` before launching. To remove the VISE version, close the game and remove the ASI from `plugins`.

</details>

<div align="center">

## More GTA VI mods

<sub>All free and open source, and they work together on game build 1.0.2.1.</sub>

<table>
<tr>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-Trainer"><img src="https://raw.githubusercontent.com/IkBrian/VI-Trainer/main/docs/store/banner.png" alt="VI Trainer"></a><br>
<b><a href="https://github.com/IkBrian/VI-Trainer">VI Trainer</a></b><br>
<sub>God mode, noclip, 329 vehicles, 106 weapons, a gravity gun and teleports</sub><br><br>
<a href="https://github.com/IkBrian/VI-Trainer/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI Trainer"></a>
</td>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-Presence"><img src="https://raw.githubusercontent.com/IkBrian/VI-Presence/main/docs/modpage/banner.png" alt="VI-Presence"></a><br>
<b><a href="https://github.com/IkBrian/VI-Presence">VI-Presence</a></b><br>
<sub>Discord Rich Presence: your mission, vehicle, wanted stars and character</sub><br><br>
<a href="https://github.com/IkBrian/VI-Presence/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-Presence"></a>
</td>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-CopBlips"><img src="docs/modpage/banner.png" alt="VI-CopBlips"></a><br>
<b>VI-CopBlips</b><br>
<sub>Red and blue flashing cop dots back on the minimap</sub><br><br>
<img src="https://img.shields.io/badge/you're_here-555?style=flat-square" alt="You're here">
</td>
</tr>
</table>

</div>

## Credits

- **[VISE](https://github.com/letilav0/VISE)** by letilav0 (MIT): the script interpreter hook point, the ped pool
  layout, and the map blip research for this game build.
- **[ragetools/vi-natives](https://github.com/ragetools/vi-natives):** native names and argument layouts.
- The game-calling runtime comes from **[VI Trainer](https://github.com/IkBrian/VI-Trainer)**.

See [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

---

<div align="center">

<sub>Made by <a href="https://github.com/IkBrian">IkBrian</a> · Released under the <a href="LICENSE">MIT License</a>.</sub><br>
<sub>VI-CopBlips is a fan-made mod and is not affiliated with Rockstar Games or Take-Two Interactive.</sub>

<sub>PortWatch verification: portwatch-verify-m6642jpaqcep</sub>

</div>
