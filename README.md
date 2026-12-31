# Sprixie

A lower-screen touch companion for **Super Mario 3D World + Bowser’s Fury** on [Peanuts Native](https://github.com/igawa6/peanuts-native). Browse courses, check collectibles and drop your reserve item while the game stays on the top screen.

[Download Sprixie 0.3.1 for Android arm64](https://github.com/Borealising/Sprixie-Companion/raw/refs/heads/main/downloads/010028600EBDA000-Sprixie-0.3.1.dsmod.zip)

## Course badges

Course badges follow the [game’s world list](https://www.mariowiki.com/Super_Mario_3D_World#Worlds). Chargin' Chuck Blockade is 1-A and Mount Beanpole is 1-3. Captain Toad, houses, trains, tanks, castles and Champion’s Road use symbols from the local game font or text when unavailable. Completion leaves the badge visible.

<img src="docs/screenshots/world-1.png" alt="World 1 preview showing the 1-A blockade, 1-3 Mount Beanpole and the Captain Toad badge" width="560">

## Live view

Leave **Live** open when you enter a 3D World course. The world totals give way to a row of collectibles with a gold ring around the first missing one. The row shows checklist order, not your physical position in the course. The landscape behind it is drawn locally and tinted by world.

- Tap a collectible for its hint. Tap the hint card to hide it and resume following missing items.
- Arrow buttons move through groups of five. **Checklist** opens the matching page.
- Tap the current or reserve panel to open **Items**. Only the Reserve panel on Items sends a game input.

## On AYN Thor

| World selection | In a course |
| --- | --- |
| ![World map with live totals](docs/screenshots/thor-worlds.png) | ![Current form and usable reserve](docs/screenshots/thor-items.png) |

The companion reads the map texture, display lettering, power-ups and other icons from your installed game at runtime. The panels, routes and touch layout are drawn by Sprixie. When artwork is unavailable, Sprixie uses its own icons, drawn panels, text labels and bundled Baloo 2 font. The download includes no game files.

| Default world map | Default Cat Shine list |
| --- | --- |
| ![Drawn world map](docs/screenshots/map.png) | ![Lake Lapcat checklist](docs/screenshots/lake.png) |

<img src="docs/screenshots/live.png" alt="Live view with sample data and fallback artwork" width="420">

## Install

1. Use the Switch game updated to **1.2.2** (010028600EBDA000) and a compatible Android arm64 Peanuts Native build with DSMod runtime 25 or later. The module checks the game build ID.
2. Copy the intact .dsmod.zip to the device. Open **Settings → App → Companions → Import a file** and choose it.
3. Review the native code warning. Only install packages you trust. Save and restart the game to load the companion.

SHA-256 for 0.3.1 is `9f34cbeb248a52da86cc05197b9837056aaee698067f829cfe3cbd29e6cfc006`.

## Touch controls

- **Worlds** opens 12 worlds with course checklists for 380 Green Stars and 80 course stamps. Each world shows its own totals and highlights the active course in gold. World Crown includes the five character stamps.
- **Checklist** shows progress for the active 3D World course. Saved course records and detected in-course pickups contribute to the totals. Tap a name for a hint, then use Previous or Next to browse without going back. Tap the circle to toggle a personal checkmark when the game hasn't confirmed a pickup.
- **Cat Shines** groups all 100 objectives by island or region. Cat Shines and character stamps are manual. Personal marks persist locally per title and can be shared across save slots. They never change game progress.
- **Items** shows Player 1's current power-up and reserve. During active 3D World gameplay, tap the reserve panel to send D-pad Up, then catch the falling item. Unpause first. The game handles the drop. The companion never writes inventory or save data.

Tested on an AYN Thor with Peanuts Native 0.2.3 in World 1 and Super Bell Hill, including a Super Bell drop. Other forms, later courses and multiplayer have limited or no hardware coverage. The two-slot display is for 3D World only. Brief loading transitions may show the map loadout. The map is a navigation menu, not a live position display.

## Languages

Sprixie follows the language the game is running in. Spanish (Latin America and Spain) is included; every other language shows English.

To add one, copy lang/es.json, translate the values and set game_languages to the game's codes (EuFr, UsFr, EuDe, EuIt, EuNl, EuPt...). The build stops if a string is missing. Text is limited to Latin-1, and the game's display lettering only has the Spanish accents composed so far (accents() in src/art.h).

## Build

Use Python 3.11 or later with Pillow, a host C++17 compiler with zlib and Android NDK 28.2.13676358. Point DSMOD_HEADERS at the [Peanuts Native module headers](https://github.com/igawa6/peanuts-native/tree/cd676cc6d68d/engine/peanuts/rt/mods) containing dsmod_module_abi.h and dsmod_module_extensions.h.

```sh
python3 -m pip install -r requirements.txt
export ANDROID_NDK_HOME=/path/to/ndk/28.2.13676358
export DSMOD_HEADERS=/path/to/peanuts-native/engine/peanuts/rt/mods
python3 build.py
```

The build checks all 565 checklist entries and Reserve availability, writes fallback previews and produces a DSMod ZIP under dist/. No game dump is needed to compile.

## Credits

Design references include [Spira](https://github.com/Borealising/Spira-Companion) and the [Super Mario Bros. Wonder companion in Eden Duo](https://github.com/igawa6/eden-duo-companions#super-mario-bros-wonder). Course names, objectives and hint research reference [Super Mario Wiki](https://www.mariowiki.com/Super_Mario_3D_World) and its [Lake Lapcat](https://www.mariowiki.com/Lake_Lapcat) and individual course pages.

Unofficial fan project. Game imagery in device screenshots belongs to its respective owners. Source code is distributed under GPL-3.0. Baloo 2 is bundled under the SIL Open Font License in fonts/OFL.txt.
