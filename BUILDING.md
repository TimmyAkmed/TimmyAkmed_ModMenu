# Building TimmyAkmed's Mod Menu

The mod is a `winmm.dll` that the game loads from its own folder. It is built with MinGW-w64 (cross-compiling from Linux or WSL works well).

## Requirements

- MinGW-w64 with posix threads: `x86_64-w64-mingw32-g++-posix`
  (on Debian/Ubuntu: `sudo apt install g++-mingw-w64-x86-64-posix`)

## Build

```sh
bash build.sh       # Tomb Raider I-III Remastered -> winmm.dll
bash build456.sh    # Tomb Raider IV-VI Remastered -> winmm456.dll (rename it to winmm.dll)
```

Copy the DLL next to `tomb123.exe` (I-III) or `tomb456.exe` (IV-VI). See the README for the supported game builds.

## Layout

- `src/` - the mod itself:
  - `main.cpp` - entry point: loads the real `winmm.dll`, hooks the game and draws the menu.
  - `ui.inc` - the whole menu (Dear ImGui).
  - `games.inc`, `games456.inc` - memory addresses for each supported game build.
  - `practice.inc`, `setup.inc`, `compare.inc`, `speedrun.inc`, ... - one file per feature.
  - `community.inc` - the community browser: downloads the list and files from the community server and sends shared files for review.
  - `winmm.def`, `winmm_stubs.S`, `winmm_names.cpp` - forward the real `winmm.dll` functions to Windows.
- `third_party/imgui/` - [Dear ImGui](https://github.com/ocornut/imgui) 1.91.5 (MIT, see `third_party/imgui/LICENSE.txt`).
- `third_party/fonts/` - subsets of the [Inter](https://rsms.me/inter/) typeface (SIL Open Font License, see `third_party/fonts/LICENSE.txt`).
- `docs/` - screenshots used by the README.

## Community server

Downloads and shares go through the project's community server. Every shared file is checked by the
server and reviewed by hand before it appears in the community list. Builds made from this source
can download and share like the official one.

## License

The mod is licensed under the GNU General Public License version 3 (see `LICENSE`).
Dear ImGui is MIT-licensed and Inter is under the SIL Open Font License; both keep their own license files.
