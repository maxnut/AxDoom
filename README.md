# AxDoom
AxDoom is a modern Doom source port with a GPU accelerated renderer.

It aims to maintain full gameplay compatibility for all complevels while providing massively improved performance
by scrapping the traditional Doom BSP renderer and instead using a modern Vulkan renderer.

It also aims to provide a similar user experience to ports such as DSDA-Doom (for more info see [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES.md)).

## Screenshots

![doom2_map01](screenshots/doom2_map01.png)
Doom2 MAP01

![jumpwad_map07](screenshots/jumpwad_map07.png)
JUMPWAD MAP07

![sunder_map21](screenshots/sunder_map21.png)
Sunder MAP21

![sunder_map20](screenshots/sunder_map20.png)
Sunder MAP20

![bluesbrothers_map06](screenshots/bluesbrothers_map06.png)
Blues Brothers MAP06

![sunlust_map30](screenshots/sunlust_map30.png)
sunlust MAP30

## Compatibility

AxDoom provides gameplay compatiblity for all complevels up to MBF21; it also supports DeHackEd.

AxDoom provides full demo recording and playback functionality.

The feature is however not fully stable yet, therefore I do not recommend recording any important demos with it (as they might break).

## The renderer

The renderer uses features such as instancing, bindless rendering and batching to massively improve rendering performance by utilizing the GPU as much as possible.

It tries to emulate the vanilla renderer's quirks as best as possible, however there may still be graphical differences. 

## Building

### Requirements

- CMake
- A C++23 compiler
- The Vulkan SDK, with the `VULKAN_SDK` environment variable pointing at it.
- Git (CMake fetches most dependencies at configure time)


Windows:

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Linux:

```sh
sudo apt install ninja-build libvulkan-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libegl-dev libwayland-dev wayland-protocols libxkbcommon-dev
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Audio backends

Each audio library can be set to one of three modes:

- `FETCH` (default): download and build the library during configure
- `LOCAL`: use a copy already installed on the system, found through CMake or pkg-config
- `OFF`: leave the library out, which disables that audio format

```powershell
cmake -B build -DAXDOOM_FLUIDSYNTH=LOCAL -DAXDOOM_XMP=OFF
```

| Option | Library |
| --- | --- |
| `AXDOOM_FLUIDSYNTH` | FluidSynth |
| `AXDOOM_XMP` | libxmp |
| `AXDOOM_MAD` | libmad |
| `AXDOOM_VORBIS` | Vorbis |

## Usage

| Option | Description |
| --- | --- |
| `--iwad <file>` | IWAD to load |
| `--skill <1-5>` | Skill level |
| `--warp <map>` | Start at a map, for example `1` or `01` |
| `--episode <n>` | Episode to warp to, for games with episodes |
| `--complevel <n>` | Compatibility level, for example `9` or `21` |
| `--record <file>` | Record a demo to the given file |
| `--fast` | Fast monsters |
| `--respawn` | Monster respawning |
| `--nomonsters` | Don't spawn monsters |
| `--file <files>` | Extra files to load |
| `-h`, `--help` | Print the help text |

### Files

Files can be given as plain arguments or with `--file`:

- Files ending in `.wad` are loaded as PWADs, in the order they are given
- A file ending in `.lmp` is played back as a demo.

Example:

```powershell
AxDoom.exe --iwad DOOM2.WAD mymod.wad --skill 4
AxDoom.exe --iwad DOOM2.WAD demo.lmp
```