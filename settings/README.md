# Settings

Two hand-authored, checked-in config files that the `armyoftworecomp`
binary loads automatically at startup, plus a downloaded controller mapping
database, this README and reference pages copied from the SDK.

| File | Covers |
|---|---|
| [`hardware.toml`](hardware.toml) | Renderer/backend, window, vsync, resolution, debug output, gameplay patches, language, split-screen |
| [`mapping.toml`](mapping.toml) | Input backend selection (gamepad/keyboard+mouse), mouse look, keybinds |
| [`button_icons.toml`](button_icons.toml) | Where the game's textures have button icons, for the `button_icons` setting. Not a settings file: nothing to change here |
| [`gamecontrollerdb.txt`](gamecontrollerdb.txt) | SDL gamepad mappings for controllers it doesn't already recognize - not hand-authored, see below |
| [`faq.md`](faq.md) | Every graphics option (upscaling, sharpening, backends incl. D3D11, native renderer `native_*`, accuracy, debugging) - copy of the SDK's `docs/graphics-options.md` |
| [`split-screen.md`](split-screen.md) | Local players and device assignment - copy of the SDK's `docs/split-screen.md` |
| [`texture-replacement.md`](texture-replacement.md) | HD texture packs - copy of the SDK's `docs/texture-replacement.md` |
The three `.md` pages are verbatim SDK docs; re-copy them from
`thirdparty/rexglue-sdk/docs/` whenever the submodule is bumped.

Split in two on purpose: rendering/perf tweaks and input tweaks are separate
concerns you'll want to touch independently, and both stay tiny because
they only list the cvars this project actually cares about, not the full
~80-flag surface the SDK exposes.

**Format: flat `key = value` only, no `[Table]` headers.** Confirmed via
`rex::cvar::SerializeToTOML()`, which itself dumps a flat list - the loader
reads root-level keys, it does not recurse into nested tables. A key put
under a `[Section]` header is silently ignored (found the hard way: values
under `[Display]`/`[GPU]` headers never took effect until the headers were
removed).

## How the binary consumes them

`ReXApp` (the SDK base class) already auto-loads a single `<exe_dir>/<name>.toml`
config file via `rex::cvar::LoadConfig()`. `ArmyoftworecompApp::
OnConfigurePaths()` in [`src/armyoftworecomp_app.h`](../src/armyoftworecomp_app.h)
redirects that single slot to `settings/hardware.toml`, then loads both files
a **second time** in `OnPostSetup()`. Both paths are resolved by walking up
from the exe's folder until an `assets/` directory is found, so it works from
any build preset's output directory.

The second pass exists because not every cvar is registered when
`OnConfigurePaths` runs: window/fullscreen/resolution/monitor (`rex::ui`)
are available immediately, but GPU-backend cvars like `vsync`,
`resolution_scale`, `d3d12_debug` (`rex::graphics`) only register once the
runtime/GPU backend spins up, which happens later. `LoadConfig()` is a
one-shot read, not a live watch, so without the second pass those keys would
be silently dropped (confirmed via `rex::cvar::GetFlagSource()` returning
`kDefault` for them after the first pass, `kConfig` after the second).
Re-applying an already-set value on the second pass is a harmless no-op.

## Why `game_data_root` isn't a key in `hardware.toml`

Unlike every other cvar here, `game_data_root` is read by the SDK (`ReXApp::
SetupEnvironment()`) *before* any config file loads at all - so a
`game_data_root = "..."` line in `hardware.toml` would silently have no
effect, the same one-shot-too-early problem as the two-pass cvars above but
with no later pass to catch it. Instead, `OnConfigurePaths()` defaults
`paths.game_data_root` directly to `<repo_root>/assets` in code whenever
`--game_data_root`/`REX_GAME_DATA_ROOT` didn't already set it, so
`armyoftworecomp.exe` with no flags at all just works from this repo
layout. `--game_data_root <path>` still overrides it for a game dump kept
elsewhere.

Precedence (highest wins), same as any other cvar:

```
--flag=value (CLI)  >  REX_FLAG=value (env var)  >  settings/*.toml  >  compiled-in default
```

So a `--vsync=false` on the command line, or `REX_VSYNC=false` in the
environment, always overrides whatever is in `hardware.toml`.

## Caveat: the in-game Settings overlay writes to `hardware.toml`

The SDK's built-in Settings overlay's "Save to config" button writes *every*
modified cvar into the one path `OnConfigurePaths` redirected
(`hardware.toml`), including anything you changed at runtime through the
overlay. If you experiment there, expect `git diff` to show more than the
hand-picked keys below - `git checkout -- settings/hardware.toml` reverts it
to the committed defaults.

## The launcher edits these files too

`armyoftworecomp_launcher` (see root [README](../README.md#run)) writes the
rows it shows into `hardware.toml` / `mapping.toml` in place: only the changed
lines differ, comments and order stay. Its rows (the SDK's common ones plus
this title's `ao2_*`, `max_local_users`, `user_language`) are declared in
[`../launcher/launcher.toml`](../launcher/launcher.toml); its "Reset all
settings" puts back the `default` given there, not the committed file.

## Caveat: engine hotkeys aren't in `mapping.toml`

`mapping.toml` only covers static-flag input cvars (table below). The
console/debug/achievements overlay toggle keys ("Keybinds" category) are
registered by the SDK *after* these files load (once the window and
overlays exist), so a key added to `mapping.toml` for one of those would
silently have no effect. Rebind those from the in-game Settings overlay
instead - that persists through the same save mechanism described above.

## Keyboard, mouse, and gamepad all work at once

The SDK always merges every input device assigned to a guest player rather
than picking one active source (`rex::input::MergeInto` - buttons OR'd,
sticks/triggers take whichever device pushed further), and the keyboard as a
gamepad ("MnK") driver marks itself a synthetic device that's always folded
into player one alongside any physical pad, never competing with it for a
slot. So there's no "backend" to choose between keyboard and gamepad the way
`input_backend` chooses between `sdl`/`xinput` - it's `mnk_mode`/`mnk_mouse`
turning the keyboard/mouse side on or off, independent of whatever pad is
also plugged in.

Per-action keybinds (`keybind_a`, `keybind_lstick_up`, ...) already ship with
sensible WASD-style defaults and aren't repeated in `mapping.toml` -
add any of them the same way as everything else here if you want to rebind
one. The full list isn't in the SDK headers (source-only, defined in
`thirdparty/rexglue-sdk/src/input/mnk/mnk_input_driver.cpp`) - the easiest way
to see every current default is `rex::cvar::SerializeToTOML()`'s dump, or the
in-game Settings overlay's control rebinding screen.

## `hardware.toml` reference

The "Default" column shows the value committed in `hardware.toml` (what the
build actually ships with), not the SDK's compiled-in default. Only the keys
this project cares about are listed; the rest of `hardware.toml`
(`present_effect`, `swap_post_effect`, readback/texture-cache tuning,
`d3d12_*` / `vulkan_*` / `d3d11_*` backend keys, ...) is SDK surface
documented in [`faq.md`](faq.md).

| Key | Type | Default | Effect |
|---|---|---|---|
| `gpu_plugin` | string | `"native"` | GPU plugin to load: `"native"` (SDK's native Vulkan renderer `rexgpu-native`) or `"xenos"` (GPU emulation `rexgpu-xenos`); both are built and staged (`GPU_PLUGINS xenos native` in [`CMakeLists.txt`](../CMakeLists.txt)). Set here rather than on the command line - see root [README](../README.md#run). A `--gpu_plugin` flag still overrides this file. |
| `graphics_backend` | string | `"vulkan"` | Graphics API backend for `xenos`: `"any"` (D3D12 first on Windows), `"d3d12"`, `"vulkan"`, or `"d3d11"` (experimental, Windows only - see [`faq.md`](faq.md#direct3d-11-experimental)); `native` always uses Vulkan and logs a warning for other values. Project-defined cvar (not from the SDK), wired up in `OnPreSetup()` in [`src/armyoftworecomp_app.h`](../src/armyoftworecomp_app.h) - it loads the plugin itself with the requested backend before the SDK's own auto-load (which only ever requests `"any"`) runs. Falls back to automatic selection with a warning if the requested backend isn't compiled into `rexgpu-xenos`. |
| `vsync` | bool | `true` | Vertical sync. |
| `resolution_scale` | int | `2` | Internal render-target supersampling, independent of window/guest resolution. The native renderer reads it at start only. |
| `native_resolution_scale` | float | commented out (`0` = `resolution_scale`) | Native renderer only: fractional scale, 1-4 in steps of 0.25 (e.g. `2.25`). See [`faq.md`](faq.md). |
| `async_shader_compilation` | bool | `true` | Compile shaders on a background thread instead of blocking the render thread - reduces hitches when new shaders are first seen. |
| `native_2x_msaa` | bool | `false` | Native 2x MSAA on the emulated render targets. |
| `anisotropic_override` | int | `5` | Forces anisotropic texture filtering to this level (e.g. `16`); `0` leaves the game's own setting alone. |
| `occlusion_query` | string | `"async"` | How the game's visibility queries are answered (SDK setting, all modes in [`faq.md`](faq.md)). `async`: the GPU's real answer, read as "not ready" until it comes. The SDK default `fast` answers at once with a guess and rewrites it later: the weapon shop's board and weapon flickered or were not drawn. `strict` works too, but waits for the GPU. |
| `window_width` / `window_height` | int | `1920` / `1080` | Host window size. |
| `fullscreen` | bool | `true` | Host window fullscreen. |
| `monitor` | int | `0` | Host monitor index for fullscreen. |
| `resolution` | string | `"1920x1080"` | Output size, also reported to the game as its video mode. In borderless fullscreen it is the shape `display_aspect = "auto"` draws for: pick an ultrawide size here (launcher: Display > Resolution) to get an ultrawide picture. |
| `display_aspect` | string | `"auto"` | Ultrawide (SDK setting, launcher: Display > Aspect ratio). `"auto"`: the shape of `resolution` (the screen's or window's when it is empty), `"64:27"` (21:9), `"32:9"` or another ratio: that shape, `"original"`: 16:9. From 16:9 to 32:9. The cameras see more at the sides, also in in-game cutscenes; HUD, menus, movies and loading screens keep their 16:9 shape in the middle; scopes black out the sides. Name tags and markers show in the middle part only. Changes while the game runs. See [`src/render/aspect`](../src/render/aspect). |
| `present_letterbox` | bool | `true` | Letterbox instead of stretch when window and guest aspect ratios differ. |
| `d3d12_debug` | bool | `false` | D3D12 debug layer. Leave off - noticeably slower. || `unregistered_function_log` | string | `"unregistered_functions.txt"` | SDK runtime cvar: before the fatal "unregistered function" error, appends the guest address as a ready `0x... = {}` line for `[functions]` in [`default_functions.toml`](../default_functions.toml). |
| `frame_stats_interval` | int | commented out (`0`) | Logs frame times and per-frame renderer statistics every N seconds; uncomment (`5`) to compare `native` against `xenos`. See [`faq.md`](faq.md#debugging). |
| `ao2_fps_unlock` | int | `60` | Frame-rate cap (launcher: Display > Framerate limit): `0` = the console's 30 FPS, otherwise the game is unlocked up to this many FPS (30-1000). Ported "Unlock FPS" patch (mid-asm hooks, see [`patches.toml`](../patches.toml)). |
| `ao2_frame_time_fix` | bool | `true` | Simulation steps by the real frame time instead of the game's average made for 30 FPS: game speed no longer follows FPS. Not in network games. |
| `ao2_limiter_sleep` / `ao2_limiter_spin_us` | bool / int | `true` / `600` | The unlocked limiter sleeps until the frame's time; the last microseconds are left to the game's loop. |
| `ao2_render_idle_sleep` | bool | `true` | The rendering thread sleeps while it has no commands. |
| `ao2_occlusion_no_wait` | bool | `true` | Occlusion results not ready yet count as visible instead of the rendering thread waiting for them; the GPU no longer runs out of work. Hot-reloadable. |
| `ao2_fov` / `ao2_fov_aim` / `ao2_fov_scope` | double | `70` / `1` / `25` | Drawn field of view on foot; how much aiming narrows it; under `ao2_fov_scope` degrees (sniper scope) the game's view is kept. F6 opens a slider. |
| `ao2_fov_crosshair_fix` | bool | `true` | With another FOV the picture is shifted so the hip-fire crosshair stays over the shots. |
| `ao2_ui_blur_fix` | bool | `true` | Turns off a menu blur left on after its message box closed. |
| `ao2_audio_listener_guard` | bool | `true` | Clears a dead audio listener volume before garbage collection (crash fix). |
| `ao2_pad_poll_main_thread_only` | bool | `true` | Only the main thread sends pad input to the engine (movie-thread polls crashed). |
| `ao2_skip_cutscenes` / `ao2_skip_unskippable` | bool | `true` / `true` | Enter, Space or Start skips cutscenes and movies (not online); also the ones the game does not let skip, but never its loading screens. |
| `ao2_disable_msaa` | bool | `true` | Ported "Black Shading Fix". |
| `ao2_anisotropic_16x` | bool | `false` | Ported "16x Anisotropic Filtering" (mid-asm hook, see [`patches.toml`](../patches.toml)). |
| `ao2_gpu_wait_mode` | int | `1` | Render-thread wait for command-buffer space: `0`=busy spin (original), `1`=yield, `2`=sleep 200us, `3`=64 CPU pauses (stays on the core, sees the free space soonest). Hot-reloadable. |
| `user_language` | int | `1` | Game language: `1` English, `2` Japanese, `3` German, `4` French, `5` Spanish, `6` Italian. SDK cvar; the game reads it through `ExGetXConfigSetting`, and [`src/language_hook.cpp`](../src/language_hook.cpp) forces anything not on the disc back to English. Restart after changing it. |
| `max_local_users` | int | `2` | Local (split-screen) players that can sign in, 1-4. SDK cvar, see [`split-screen.md`](split-screen.md). |
| `keyboard_own_player` | bool | commented out (`false`) | Keyboard + mouse as player 1 on their own, gamepads start at player 2 - uncomment for co-op with one gamepad. See [`split-screen.md`](split-screen.md). |

## `mapping.toml` reference

| Key | Type | Default | Effect |
|---|---|---|---|
| `input_backend` | string | `"sdl"` | `""` is rejected by validation (logs a warning, falls back to default) - must be an explicit `"sdl"`, `"xinput"`, or `"nop"` (input disabled). |
| `hid_mappings_file` | string | `"gamecontrollerdb.txt"` | Extra SDL gamepad mappings loaded for controllers SDL doesn't already recognize, or `""` to skip. `gamecontrollerdb.txt` next to the exe is staged by `CMakeLists.txt` from [`gamecontrollerdb.txt`](gamecontrollerdb.txt) in this folder, sourced from [mdqinc/SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) - re-copy that file from upstream any time to refresh it. |
| `button_icons` | string | `"auto"` | Button icons in the game's prompts: `original` (Xbox), `playstation`, `keyboard` (your key bindings; of several keys the first in the list) or `auto` (the device used last). Changes while the game runs. The textures they are in are listed in [`button_icons.toml`](button_icons.toml). |
| `guide_button` | bool | `true` | Whether the controller Guide/PS button is routed to the guest. |
| `mnk_mode` | bool | `true` | Enables keyboard-as-controller input, merged in alongside any physical gamepad (see below). |
| `mnk_mouse` | bool | `true` | Routes mouse movement to the right stick when `mnk_mode` is on. Off means the right stick only comes from the `keybind_rstick_*` keys. |
| `mnk_sensitivity` | double | `1.0` | Mouse sensitivity for the right stick, range `0.01`-`10.0`. |
| `ao2_mouse_look` | bool | `true` | Raw 1:1 mouse into the game camera on foot and on turrets; stick emulation (`mnk_mouse`) handles the rest (driving, menus), so keep that on. |
| `ao2_mouse_sensitivity` | double | `2.0` | Camera turn per mouse count = 0.022° × this (Source-games scale). |
| `ao2_mouse_invert_x` / `_y` | bool | `false` | Invert mouse axes; `_y` is on top of the in-game Invert Y option. |
| `ao2_mouse_zoom_scaling` | bool | `true` | Scale the turn with camera FOV (vs. 70°) so zoomed aim moves the picture the same amount per count. |
| `ao2_mouse_zoom_sensitivity` | double | `1.0` | Extra factor while zoomed in. |
| `ao2_menu_mouse` | bool | `true` | Mouse in the menus: pointing focuses an item, the left button selects it (left or right of an option's middle changes it), the right button goes back, the wheel moves up / down. Works on the screen's menus (pause) and on the 3D front end's (main menu, mission setup, options, weapons), whose menus are found where the camera sees their quad. [`src/ui/menu_mouse`](../src/ui/menu_mouse). |

Gamepad button layout itself (DualShock 4, DualSense, Xbox, Switch Pro, ...)
isn't a setting here - SDL auto-detects the controller and maps it to the
Xbox 360 layout the game expects.

## Adding more cvars

Any cvar declared with `REXCVAR_DECLARE` under
`thirdparty/rexglue-sdk/include/rex/**/flags.h` can be added the same way: pick
the file matching its concern (hardware vs. input), add `key = value`. If it
needs to apply before the window/overlays exist (true for everything
currently listed), it belongs in one of these two files loaded from
`OnConfigurePaths`; if it's a Keybinds-category hotkey, see the caveat above
instead.

`graphics_backend` isn't an SDK cvar - it's defined with
`REXCVAR_DEFINE_STRING` in
[`src/game_cvars.cpp`](../src/game_cvars.cpp),
registering at static-init time just like the SDK's own, so it loads fine on
the first pass. This is the pattern to follow for any other
project-specific toggle (all `ao2_*` cvars follow it): define it in the project sources,
read it with `REXCVAR_GET(name)` wherever it's needed, and document it in
this table.
