# Army Of Two XBOX360 Recompilation

<img src="assets/icon.png"
     alt="Army of Two"
     width="400"
     align="right"
     style="margin-left: 24px;">

A static recompilation of [**Army of Two**](https://en.wikipedia.org/wiki/Army_of_Two) (2008, EA Montreal / Electronic Arts, Xbox 360;
Title ID `4541084C`, retail hash `AA1EA03FEC9A549C`) to native x86-64 / ARM64
(Windows / Linux / macOS),
built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk).

Static recompilation translates the Xbox 360 PowerPC code inside the game's
`default.xex` into native C++ that compiles and runs on a PC. There is no
emulator and no interpreter in the loop; file I/O, GPU commands, audio and
threading go through the ReXGlue runtime.

<br clear="right">

## Status

Everything works smoothly - codegen runs clean, the build compiles, and the
executable boots to real GPU rendering.

> TU-version with multiplayer is [ArmyOfTwoRecompilation](https://github.com/OpenPortroid/ArmyOfTwoRecompilation). 
> My project keep cross-OS native GPU renderer and won't be able to keep up with the development of the fork. If you need multiplayer, you're better off using [ArmyOfTwoRecompilation](https://github.com/OpenPortroid/ArmyOfTwoRecompilation) project instead.

Project-side additions on top of the plain recompilation:

- **Launcher** - `armyoftworecomp_launcher(.exe)` next to the game: pick the
  main settings and press Play.
- **Framerate limit** - 30 (console), 60, 100, 120, 144 or 240 FPS
  (`ao2_fps_unlock`); the game speed stays the same at any of them.
- **Ultrawide** - 21:9 up to 32:9 (`display_aspect`): more of the world at the
  sides, HUD, menus and movies unstretched. `auto` follows the Resolution picked
  in the launcher.
- **Mouse look** - raw 1:1 mouse aiming on foot, with zoom-aware sensitivity;
  LMB fires, RMB aims (`ao2_mouse_*`).
- **Mouse in menus** - point and click in the main menu, the front end and the
  pause menu, right button = back, wheel = up / down (`ao2_menu_mouse`).
- **Field of view** - F6 opens a slider (`ao2_fov`); the hip-fire crosshair
  stays over the shots.
- **Cutscene and movie skip** - Enter, Space or Start (not in online games).
- **Split-screen / local co-op** - `max_local_users = 2` lets a second local
  player sign in, up to 4 players; see
  [`settings/split-screen.md`](settings/split-screen.md).
- **Language** - `user_language`: `1` English, `2` Japanese, `3` German,
  `4` French, `5` Spanish, `6` Italian.
- **Two renderers** - the native Vulkan renderer (default) or the Xenos GPU
  emulation (`gpu_plugin = "xenos"`) on D3D12, Vulkan or experimental D3D11;
  image quality options are in [`settings/faq.md`](settings/faq.md).
- **Game patches** - black shading fix (`ao2_disable_msaa`) and 16x
  anisotropic filtering (`ao2_anisotropic_16x`).
- **Fixes** - hangs and crashes, the
  weapon shop showing its weapons, a menu blur that stayed on; CPU threads
  sleep instead of spinning while they wait.
- **Xbox / PlayStation / Keyboard+Mouse hints**: the original key-press prompts have been replaced by an automatic detection mode.

Where the settings live: [Configuration](#configuration).

## Project completion

The project has reached its intended final state and is playable from start to finish.

As a personal hobby project, it is maintained on a best-effort basis, with fixes and improvements made as time permits.

Bug reports are welcome. Please follow the README instructions before reporting an issue and include relevant logs, reproduction steps, and system specifications. Individual technical support is not provided.

## Requirements

- CMake 3.25+
- Git (SDK submodule + patches)
- Ninja
- Clang / LLVM
- [ABGX360](https://github.com/BakasuraRCE/abgx360) to dump the Xbox 360 disc,
  or [extract-xiso](https://github.com/XboxDev/extract-xiso/releases) to
  unpack an existing ISO
- Your own legally-owned copy of Army of Two, extracted from the Xbox 360 disc/ISO

The ReXGlue SDK is a git submodule - see [Getting the SDK](#getting-the-sdk).

## Getting the SDK

The ReXGlue SDK is pinned as a git submodule in `thirdparty/rexglue-sdk` and
built together with the game:

```bash
git clone --recursive <this repo>
# or, in an existing clone:
git submodule update --init --recursive
```

The submodule is used as-is; no local patches are applied on top of it.

## Game data installation

1. Verify your own legal copy of game by [ABGX360](https://github.com/BakasuraRCE/abgx360) with provided hashes.
2. Extract the Xbox 360 ISO with [extract-xiso](https://github.com/XboxDev/extract-xiso/releases) `-x disk.iso`, then copy the contents into `assets/` (gitignored), so `default.xex` sits at `assets/default.xex` alongside the rest of the disc's files.

Target retail release (verify your dump matches):

| Field | Value |
|---|---|
| Title ID | `4541084C` |
| Module Hash | `AA1EA03FEC9A549C` |
| Media ID | `7E3E9BEA` |

## Build

```powershell
cmake --preset win-amd64-release
cmake --build --preset win-amd64-release
```

```bash
cmake --preset linux-amd64-release
cmake --build --preset linux-amd64-release
```

```bash
cmake --preset mac-amd64-release
cmake --build --preset mac-amd64-release
```

Other presets (`*-debug`, `*-relwithdebinfo`, `*-arm64`) are listed in
[`CMakePresets.json`](CMakePresets.json).

Codegen (translating `assets/default.xex` into `generated/default/*.cpp`) runs
automatically as a build step (`armyoftworecomp_codegen` CMake target)
whenever `armyoftworecomp_manifest.toml` or an included `.toml`
changes. It can also be built on its own:
`cmake --build --preset win-amd64-release --target armyoftworecomp_codegen`.

Building the game also builds the launcher (`armyoftworecomp_launcher`) and
stages `launcher/` next to it. 

## Run

```powershell
cd out\build\win-amd64-release
.\armyoftworecomp_launcher.exe   # settings + Play
.\armyoftworecomp.exe            # or the game directly
```

```bash
cd out/build/linux-amd64-release
./armyoftworecomp
```

```bash
cd out/build/mac-amd64-release
./armyoftworecomp
```

Both `--game_data_root` and `--gpu_plugin` are optional: `OnConfigurePaths()`
in [`src/armyoftworecomp_app.h`](src/armyoftworecomp_app.h)
defaults `game_data_root` to `<repo_root>/assets` when it isn't set via
flag/env var, and `gpu_plugin = "native"` already lives in
[`settings/hardware.toml`](settings/hardware.toml).

Useful extra flags/env vars while developing:

| Flag / env var | Effect |
|---|---|
| `--game_data_root <path>` | Overrides the default `<repo_root>/assets` game-files location. |
| `--gpu_plugin native\|xenos` | Overrides `settings/hardware.toml`'s `gpu_plugin` (`native` shipped). `xenos` falls back to the GPU emulation. |
| `--graphics_backend d3d11\|d3d12\|vulkan\|any` | Forces the graphics API `rexgpu-xenos` uses (cvar, shipped `"vulkan"`; `"any"` picks D3D12 first on Windows). `d3d11` is experimental, Windows only. `rexgpu-native` always draws with Vulkan and ignores other values. See [`settings/README.md`](settings/README.md) and [`settings/faq.md`](settings/faq.md). |
| `--ao2_disable_msaa=true` | Ported xenia-canary `game-patches` "Black Shading Fix" (disables MSAA). Enabled by default in [`settings/hardware.toml`](settings/hardware.toml). |
| `--ao2_anisotropic_16x=true` | Ported xenia-canary `game-patches` "16x Anisotropic Filtering". Off by default. |
| `--ao2_gpu_wait_mode=0\|1\|2\|3` | Render-thread wait for command-buffer space: `0`=busy spin (original), `1`=yield (default), `2`=sleep 200us, `3`=64 CPU pauses (stays on the core, sees the free space soonest; try it where the render thread limits the frame). |
| `--max_local_users=1\|2\|3\|4` | Number of local (split-screen) players that can sign in. Shipped as `2` in [`settings/hardware.toml`](settings/hardware.toml). See [`settings/split-screen.md`](settings/split-screen.md). |
| `--keyboard_own_player=true\|false` | Keyboard + mouse as player 1 on their own, gamepads start at player 2. Shipped commented out in [`settings/hardware.toml`](settings/hardware.toml), so the SDK default `false` applies. |

Logs are written to `out\build\<preset>\logs\*.log` (the exe is built `WIN32`,
so nothing prints to the console).

## Configuration

Rendering/window/vsync and input-backend defaults are checked in under
[`settings/`](settings/README.md) (`hardware.toml` / `mapping.toml`), loaded
automatically at startup. CLI flags and `REX_*` environment variables always
override them - see [`settings/README.md`](settings/README.md) for the full
reference and precedence rules. Local multiplayer (split-screen) players and
their controllers are configured there too; see
[`settings/split-screen.md`](settings/split-screen.md).

Reference pages copied from the SDK's `docs/` (keep them in sync when the
submodule is bumped):

| Page | SDK source |
|---|---|
| [`settings/faq.md`](settings/faq.md) - graphics options, backends, native renderer, accuracy and debug settings | `docs/graphics-options.md` |
| [`settings/split-screen.md`](settings/split-screen.md) - local players and device assignment | `docs/split-screen.md` |
| [`settings/texture-replacement.md`](settings/texture-replacement.md) - HD texture packs | `docs/texture-replacement.md` |
> This is an unofficial, non-commercial fan project. It is not affiliated
> with, endorsed, sponsored or approved by Electronic Arts Inc., EA Montreal
> or Microsoft Corporation. *Army of Two* is a trademark of Electronic Arts
> Inc.; Xbox and Xbox 360 are trademarks of Microsoft Corporation. All
> trademarks belong to their respective owners.
>
> This repository contains no game files, code or data from the game and
> does not distribute any. To use it you need your own legally owned copy of
> the game. Do not request or share game files in this project. The cover
> image is the property of Electronic Arts Inc. and is used for
> identification purposes only.

> [IMPORTANT] This is DEMO of [rexglue-sdk](https://github.com/rexglue/rexglue-sdk) usage. It is a fan home-made research project.

## Credits

- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) ([releases](https://github.com/rexglue/rexglue-sdk/releases))
- [ABGX360](https://github.com/BakasuraRCE/abgx360) - used to dump the Xbox 360 disc
- [extract-xiso](https://github.com/XboxDev/extract-xiso) ([releases](https://github.com/XboxDev/extract-xiso/releases)) -
  used to unpack the Xbox 360 ISO into the file tree copied into `assets/`
- [xenia](https://github.com/xenia-project/xenia) / [xenia-canary](https://github.com/xenia-canary/xenia-canary) -
  ReXGlue's runtime is derived from Xenia's
- [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches) -
  source of the ported `ao2_fps_unlock` / `ao2_disable_msaa` /
  `ao2_anisotropic_16x` patches
- [mdqinc/SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) -
  `settings/gamecontrollerdb.txt`
- [OpenPortroid](https://github.com/OpenPortroid/ArmyOfTwoRecompilation) - patches and fixes for original game.

