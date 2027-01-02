<div align="center">

<img src="docs/modpage/banner.png" width="100%" alt="VI-CopBlips: red and blue cop dots on the GTA VI minimap">

# VI-CopBlips

**Police back on the minimap in *Grand Theft Auto VI* on PC (game build `1.0.2.1`)**<br>
*GTA VI took the cop dots off the minimap. VI-CopBlips puts them back as red and blue dots, and shows which cops see you.*

<a href="https://github.com/IkBrian/VI-CopBlips/releases/latest"><img src="https://img.shields.io/badge/Download-VI--CopBlips.dll-c9349b?style=for-the-badge&logo=github&logoColor=white" alt="Download VI-CopBlips.dll"></a>

[![Release](https://img.shields.io/github/v/release/IkBrian/VI-CopBlips?style=flat-square&color=c9349b&label=release&labelColor=1d0a33)](https://github.com/IkBrian/VI-CopBlips/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/IkBrian/VI-CopBlips/total?style=flat-square&color=8e2a8c&labelColor=1d0a33)](https://github.com/IkBrian/VI-CopBlips/releases)
![One DLL](https://img.shields.io/badge/install-one_DLL-ff9b55?style=flat-square&labelColor=1d0a33)
![Runner compatible](https://img.shields.io/badge/runner-compatible-b56bff?style=flat-square&labelColor=1d0a33)
[![License](https://img.shields.io/github/license/IkBrian/VI-CopBlips?style=flat-square&color=f36a78&labelColor=1d0a33)](LICENSE)

**[Preview](#preview)** · **[Features](#features)** · **[Install](#install)** · **[Update](#update)** ·
**[Settings](#settings)** · **[Troubleshooting](#troubleshooting)** · **[More mods](#more-gta-vi-mods)**

</div>

---

## Preview

<div align="center">

<table>
<tr>
<td width="50%"><img src="docs/modpage/gallery-1-minimap.png" alt="Every officer within 200 m gets a dot that follows them"></td>
<td width="50%"><img src="docs/modpage/gallery-3-flash.png" alt="A cop's dot is red when they see you and blue when they don't; it flashes when you're wanted and out of their sight"></td>
</tr>
<tr>
<td colspan="2" align="center"><img src="docs/modpage/gallery-2-vehicles.png" width="640" alt="Cops in one car share a bigger dot; on foot each has their own"></td>
</tr>
</table>

<sub>Images are illustrations, not game screenshots.</sub>

</div>

---

## Features

- **Cop dots:** every police officer within 200 m gets a dot on the minimap and the big map, and it follows them around.
- **Who sees you:** the colour tells you what each cop knows.
  - **Red:** this cop sees you: you're within 60 m, in front of them, with nothing solid in between. Crouching or lying
    down behind something low hides you.
  - **Flashing red and blue:** you're wanted, but this cop doesn't see you right now.
  - **Blue:** you're not wanted, and this cop doesn't see you.
- **Police cars:** cops in the same car share one bigger dot, which turns red if any of them sees you. When they get out, each gets their own small dot.
- **Gone when it's over:** a dot disappears when its cop dies or moves out of range.
- **Minimap only:** nothing is drawn over the cops themselves in the world.
- **Light:** police are looked for ten times a second, each cop's sight is checked about twice a second, and moving the
  dots every frame is quick.
- **One DLL:** drop it in, no other mods needed. It never touches your save files.

---

## Compatibility

| | |
| :--- | :--- |
| **Game** | GTA VI PC, build **1.0.2.1** only (on any other build it doesn't start and the game runs as normal) |
| **Mode** | Story mode, with your own copy of the game |
| **Runner** | Any runner that runs this build and loads DLLs from its `mods` folder, or VISE (with the `.asi`) |
| **System** | Windows 10 or 11 |

### Works with

| Mod | Status |
| --- | --- |
| **[VI Trainer](https://github.com/IkBrian/VI-Trainer)** | ✅ Tested together, no problems |
| **[VI&#8209;Presence](https://github.com/IkBrian/VI-Presence)** | ✅ Tested together, no problems |
| **[VISE](https://github.com/letilav0/VISE)** | ✅ Use the VISE version, `VI-CopBlips.asi` ([see Install](#install)) |

---

## Install

> [!TIP]
> Three steps, about a minute.

1. **Download** from the [latest release](https://github.com/IkBrian/VI-CopBlips/releases/latest):
   - **Without VISE:** `VI-CopBlips.dll`
   - **With VISE:** `VI-CopBlips.asi`
2. **With the game closed, drop it in:**
   - `VI-CopBlips.dll` goes in your runner's `mods` folder.
   - `VI-CopBlips.asi` goes in your runner's `plugins` folder.
3. **Play.** Start the game as usual. The dots appear once you're in the world.

> [!IMPORTANT]
> **Running VISE? Only add `VI-CopBlips.asi` to your runner's `plugins` folder.** Don't put `VI-CopBlips.dll` in `mods`
> as well, and if it's already there from before, delete it.

To remove it, close the game and delete `VI-CopBlips.dll` from `mods` (or `VI-CopBlips.asi` from `plugins`).

## Update

1. Close the game.
2. Replace `VI-CopBlips.dll` in `mods` (or `VI-CopBlips.asi` in `plugins`) with the new one.

---

## Settings

Optional. Put `VI-CopBlips.ini` beside the mod (`plugins` with VISE, `mods` without) to change these. A change counts
within a second or so, without restarting the game. Without the file, the defaults are used.

| Setting | Values | Default |
| --- | --- | --- |
| `show` | `0` never, `1` only while the police look for you, `2` always | `2` |
| `flash` | `1` cops who are after you but don't see you flash red and blue, `0` they stay blue | `1` |
| `sight` | `1` a dot turns red when that cop sees you, `0` the colour says nothing and all dots flash (as before 1.3.0) | `1` |
| `range` | 25 to 500 metres | `200` |
| `minimap` | `1` a minimap set to dynamic stays on screen while the police look for you, `0` the game decides | `0` |

**In the game's own Settings menu:** with [Native Settings](https://gitlab.com/rdtg/native-settings) by rdtg, players can
change them from the game's Settings menu. With the game closed, paste the section from
[`docs/native-settings.xml`](docs/native-settings.xml) into `NativeSettings.xml`, before the last `</tab>` of the "Mods" tab
(the file says what to do if you don't have one), and keep `VI-CopBlips.ini` beside it.

The other settings are at the top of `VI-CopBlips.cpp`. Change them and [build](#for-developers) your own version.

| Setting | Default |
| --- | --- |
| Colour switch speed (wanted, not seen) | 500 ms |
| How far cops see | 60 m |
| How wide cops see | 75° to either side |
| Always noticed within | 3 m |
| Shared car dot size | 1.4× |
| Most dots at once | 40 |

---

## Troubleshooting

<details>
<summary><b>Common problems</b></summary>

<br>

- **No dots at all:** check that your game is build 1.0.2.1. If you use VISE, you need `VI-CopBlips.asi` in `plugins`
  instead of the DLL: the DLL doesn't start when VISE is running.
- **"only game build 1.0.2.1 is supported" in VISE's log:** this also happened on build 1.0.2.1 with runners that start the
  game natively. Update to 1.4.0.
- **Black screen after the loading screen:** you probably have VISE and `VI-CopBlips.dll` from before 1.3.0. Delete the DLL
  from `mods` and use `VI-CopBlips.asi` in `plugins`.
- **No dots right after starting:** they appear once you're in the world, not in the menus or loading screens.
- **Something else:** look in `mods\VI-CopBlips.log` (the VISE version writes to VISE's log) and [open an issue](https://github.com/IkBrian/VI-CopBlips/issues)
  with it.

</details>

---

## For developers

<details>
<summary><b>How it works</b></summary>

<br>

- Ten times a second, it looks for police in the game's list of people. In between, it moves their dots on every
  game frame, so they glide instead of jumping.
- Whether someone is a cop is checked once, when they appear, so the work per update stays small.
- A cop sees you when you're in front of them and a straight line from their eyes to yours hits nothing solid. Glass,
  wire fences, people, held guns and the vehicles you're both in don't block it. While you're wanted, the game also
  knows whether any cop has you in view; when it says none does, no dot is red.
- The dots are the game's own map blips, with the game's person-dot style and its red and blue colours.
- It never touches your save files. A log is written to `mods\VI-CopBlips.log`.
- **VISE version:** it doesn't hook the game itself. It runs on VISE's script tick and calls the game through VISE's
  native dispatcher, so it works alongside your other VISE plugins. It first asks VISE which game build is running and
  does nothing (with a warning in VISE's log) on anything other than 1.0.2.1.

</details>

<details>
<summary><b>Build from source</b></summary>

<br>

You need Visual Studio (or the Build Tools) with the **C++ desktop** workload.

```bat
build.bat
```

This creates `VI-CopBlips.dll`. To also copy it into a runner's `mods` folder, set `VODKA_DIR` to the runner's folder first:

```bat
set VODKA_DIR=C:\Games\YourRunner
build.bat
```

`tools/make_modpage_images.py` draws the images in `docs/modpage` (needs Python with Pillow).

</details>

<details>
<summary><b>Build the VISE version</b></summary>

<br>

The VISE version uses VISE's script tick and native calls instead of its own hook, with the same police detection and
dots. It targets game build 1.0.2.1 (Xbox Series "Scarlett") and VISE ABI 1.7 or newer. Tested in game with
VISE 0.6.2, and it also builds with the 0.9.1 SDK.

Download the VISE Developer SDK ([0.6.2](https://github.com/letilav0/VISE/releases/tag/v0.6.2), the tested one, or the
[latest](https://github.com/letilav0/VISE/releases/latest)), then set `VISE_SDK_INCLUDE` to the folder containing `vise.h`:

```bat
set "VISE_SDK_INCLUDE=C:\path\to\vise-sdk\include"
build.bat vise
```

This creates `VI-CopBlips.asi` for the runner's `plugins` folder.

</details>

<div align="center">

## More GTA VI mods

<sub>All free and open source, and they work together on game build 1.0.2.1.</sub>

<table>
<tr>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-Trainer"><img src="https://raw.githubusercontent.com/IkBrian/VI-Trainer/main/docs/store/banner.png" alt="VI Trainer"></a><br>
<b><a href="https://github.com/IkBrian/VI-Trainer">VI Trainer</a></b><br>
<sub>God mode, noclip, 329 vehicles, 106 weapons, a gravity gun and teleports</sub><br><br>
<a href="https://github.com/IkBrian/VI-Trainer/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI Trainer"></a>
</td>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-Presence"><img src="https://raw.githubusercontent.com/IkBrian/VI-Presence/main/docs/modpage/banner.png" alt="VI-Presence"></a><br>
<b><a href="https://github.com/IkBrian/VI-Presence">VI-Presence</a></b><br>
<sub>Discord Rich Presence: where you are, your mission, vehicle, weather and character</sub><br><br>
<a href="https://github.com/IkBrian/VI-Presence/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-Presence"></a>
</td>
</tr>
<tr>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-CopBlips"><img src="docs/modpage/banner.png" alt="VI-CopBlips"></a><br>
<b>VI-CopBlips</b><br>
<sub>Red and blue cop dots back on the minimap</sub><br><br>
<img src="https://img.shields.io/badge/you're_here-555?style=flat-square" alt="You're here">
</td>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-SeaLevel"><img src="https://raw.githubusercontent.com/IkBrian/VI-SeaLevel/main/docs/banner.png" alt="VI-SeaLevel"></a><br>
<b><a href="https://github.com/IkBrian/VI-SeaLevel">VI-SeaLevel</a></b><br>
<sub>Flood the streets, or drain the sea to walk the seabed</sub><br><br>
<a href="https://github.com/IkBrian/VI-SeaLevel/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-SeaLevel"></a>
</td>
</tr>
<tr>
<td align="center" colspan="2" valign="top">
<a href="https://github.com/IkBrian/VI-Snow"><img src="https://raw.githubusercontent.com/IkBrian/VI-Snow/main/docs/banner.png" width="50%" alt="VI-Snow"></a><br>
<b><a href="https://github.com/IkBrian/VI-Snow">VI-Snow</a></b><br>
<sub>Let it snow in Leonida: snow on the ground and falling snow, on and off with F11</sub><br><br>
<a href="https://github.com/IkBrian/VI-Snow/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-Snow"></a>
</td>
</tr>
</table>

</div>

## Credits

- **[VISE](https://github.com/letilav0/VISE)** by letilav0 (MIT): the script interpreter hook point, the ped pool
  layout, and the map blip research for this game build.
- **[ragetools/vi-natives](https://github.com/ragetools/vi-natives):** native names and argument layouts.
- The game-calling runtime comes from **[VI Trainer](https://github.com/IkBrian/VI-Trainer)**.
- The VISE version was contributed by **[OGShotz](https://github.com/OGShotz)**.
- Smooth, every-frame dot movement was contributed by **[FluidExtractor](https://github.com/FluidExtractor)**.
- The settings file, and dots that no longer stay behind on the map with VISE, were contributed by
  **[JGtm](https://github.com/JGtm)**.
- The option that keeps a dynamic minimap on screen while the police look for you was contributed by
  **[JGtm](https://github.com/JGtm)**. How to do that in the game follows
  **[Open Carry](https://github.com/inerthel-agi/open-carry)** by inerthel-agi.
- Colours that show which cops see you were contributed by **[FluidExtractor](https://github.com/FluidExtractor)**.
- In-game settings use **[Native Settings](https://gitlab.com/rdtg/native-settings)** by rdtg (optional, not included).
- How the mod tells whether a cop sees you follows the Police sight option of
  **[VINCØ](https://github.com/BattleOnTheRock/VINCO)** by BattleOnTheRock: the viewing angle, the 3 m rule and the
  game's own answer while you're wanted. **[The Contractor](https://github.com/ZazaTsar/the-contractor)** by ZazaTsar
  noted that the game's per-person check sees through walls. No code from either is included.
- See [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) for all licenses.
- Made by **[IkBrian](https://github.com/IkBrian)**.

---

<div align="center">

<sub>Released under the <a href="LICENSE">MIT License</a>.</sub><br>
<sub>VI-CopBlips is a fan project and isn't affiliated with Rockstar Games or Take-Two Interactive.</sub>

<sub>PortWatch verification: portwatch-verify-m6642jpaqcep</sub>

</div>
