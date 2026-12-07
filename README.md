# TimmyAkmed's Mod Menu

A practice and speedrun mod menu for **Tomb Raider I-III Remastered** and **Tomb Raider IV-VI Remastered** (Steam).

Save states, recorded setups and glitches with input playback, a 3D level map, route comparison,
a speedrun timer with ghosts and a community browser, all from an in-game menu (press **INSERT**).

![The menu](docs/menu.png)

## Download

**[Get the latest version from the Releases page](../../releases/latest)**, then follow the install steps below.

## Features

- **Overview and Lara:** level timers and stats, health, weapons, ammo, items, fly mode, and a search bar for every action (Ctrl+K).
- **3D Map:** the level's real rooms with enemies, items and triggers. Click a tile to teleport Lara there or fire its trigger.
- **Saves:** practice save states, quick spots, and automatic reload when you fail.
- **Compare and Training:** race two routes from the same save, and drill hard parts with Training Scenarios and their clear rate.
- **Learn:** record setups, sequences and glitches (up to 1:30) and replay them with the inputs on screen. Take over at any moment.
- **Speedrun:** a level-start timer, rankings for each category and ghosts to race (up to 20 minutes).
- **Community:** download setups, sequences, glitches and ghosts shared by other players, and share your own. Every upload is reviewed before it appears.
- **Chaos:** enemy ambushes, room warps, speed roulette and more.

| 3D map | Learn | Speedrun |
| --- | --- | --- |
| ![3D map](docs/map.png) | ![Learn](docs/learn.png) | ![Speedrun](docs/speedrun.png) |

## Required game version

The mod is made for these Steam builds:

| Game | Patch | Build |
| --- | --- | --- |
| Tomb Raider I-III Remastered | 15 August 2025 | 19617537 |
| Tomb Raider IV-VI Remastered | 19 September 2025 | 19923088 |

If your game is on a newer build, download the required one through the Steam console:

1. **Open the console:** press **Win + R**, enter `steam://open/console` and press **Enter**. This opens the Console tab in Steam.
2. **Download the depot:** type the command below and press **Enter**. There may not be a progress bar, so wait until a completion message prints in the console.
   - Tomb Raider I-III Remastered: `download_depot 2478970 2478971 5075321733709810017`
3. **Swap the files:** find the downloaded files inside `Steam\steamapps\content`. Back up your current game folder, then copy the downloaded files into your game's `steamapps\common\<Game Name>` folder.
4. **Stop auto-updates:** right-click the game in Steam > **Properties > Updates** and set it to **Only update this game when I launch it** (or launch from the executable / keep Steam offline) so Steam doesn't overwrite your files.

## Install

1. In Steam, right-click the game, then **Manage > Browse local files**. This opens the game's
   folder (the one with `tomb123.exe` for I-III, or `tomb456.exe` for IV-VI).
2. Copy the `winmm.dll` from the matching folder of the zip into that game folder:
   - `Tomb Raider I-III/winmm.dll` goes next to `tomb123.exe`
   - `Tomb Raider IV-VI/winmm.dll` goes next to `tomb456.exe`
3. Start the game from Steam as usual and press **INSERT** to open the menu.

The mod keeps its saves, setups, glitches and ghosts in a `TimmyAkmed Mod Menu` folder it creates
inside the game folder.

## Update

Replace `winmm.dll` with the one from the new zip. Your `TimmyAkmed Mod Menu` folder is kept.

## Uninstall

Delete `winmm.dll` from the game folder. The `TimmyAkmed Mod Menu` folder can be kept or deleted.

## Notes

- Tomb Raider I-III Remastered must be using Patch (15 August 2025 / build 19617537)
- Tomb Raider IV-VI Remastered is using Current Patch (19 September 2025 / Build 19923088)
- On any other game build, the menu shows "Unsupported game version" and its game features stay off.
- Setups (`.tsetup`), sequences (`.tseq`), glitches (`.tglitch`), training scenarios (`.ttrick`) and ghosts (`.tghost`)
  are single files you can share: put them in the matching subfolder of `TimmyAkmed Mod Menu`, inside
  the folder of their game (`TR1`, `TR2` or `TR3`).
- Hotkeys can be changed in the menu's Settings page.

## For developers

The mod is a `winmm.dll` built with MinGW-w64. See [BUILDING.md](BUILDING.md) for how to build it and what each file does.

The community browser talks to a server run by the project. It only lists files that were reviewed by hand,
and nothing downloaded is ever run: files are checked and read as data.

## License and credits

TimmyAkmed's Mod Menu is free software under the [GNU General Public License v3](LICENSE).

- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut (MIT, see `third_party/imgui/LICENSE.txt`)
- [Inter](https://rsms.me/inter/) typeface by The Inter Project Authors (SIL Open Font License, see `third_party/fonts/LICENSE.txt`)

Tomb Raider is a trademark of its owners. This is an unofficial fan project, not affiliated with or endorsed by them.
