# src/sa: GTA San Andreas 1.0 US integration

The `multiverse_sa` static library. Everything that touches the game's memory.

| Where | What |
| --- | --- |
| `addresses.h` | every game address, with its source (sdk, disasm, scm) |
| `boot/` | skip movies, menu and opening missions; user files folder |
| `hooks/` | start-up, per-frame and render callbacks |
| `input/` | player input for guest worlds; Escape and stale key bits |
| `window/` | video mode, window shape, frame cap |
| `rtx/` | RTX Remix: sun, lamps and live options |
| `world/` | read and move the camera and player |
| `script/` | SCM script space and `CRunningScript` layout |
| `testing/` | harness and crash log, built only with `MULTIVERSE_TEST_HARNESS` (x86-test) |

## Invariants and traps

- New game addresses go in `addresses.h`, nowhere else, with their source.
  Struct offsets used by one file stay in that file.
- Patch only through `core/memory/patch.h`, which verifies the old bytes. A
  skipped patch returns false and is logged; never write blind.
- `Install*`, `Skip*` and `Run*` registrations run from `DllMain`, before
  WinMain. Each header says which.
- `world/` and `input/` calls are for the game thread only.
- The library is linked into each plugin separately, so its static state is
  per DLL. `multiverse_gameplay.dll` is swapped while the game runs: a hook
  into game code installed from it would dangle. Register hooks from the
  `.asi` plugins (a window subclass that removes itself is the exception).
- A new `.cc` file is listed in the root `CMakeLists.txt`.

## Verify

`tools\build.cmd x86-release`, `tools\build.cmd x86-test` (no folder argument,
so nothing is installed) and `bun run lint`. None of them starts the game.
