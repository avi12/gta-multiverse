# engines/

The GTA III (re3) and Vice City (reVC) engines, built as guest DLLs that San
Andreas steps and draws into its own device.

## What is where

- `guest/multiverse_guest/`: our code, compiled into both engines. `engine/`
  holds the exports of `src/engine_api/engine_api.h`.
- `patches/<engine>/`: our edits to the upstream sources.
- `setup.ts`: pinned commits and which patch holds which file.
- `openal.ts`: the pinned OpenAL Soft, fetched into `build/openal/`; `setup.ts`
  runs it. Its version also appears in `build.cmd`.
- `toolchain.ts`: running commands and finding build tools, for the two above.
- `build.cmd`: builds one engine into `build/engines/<engine>`.
- `checkout/`: fetched sources, ignored by git. Never commit them.

## Patch workflow

1. `bun engines/setup.ts` fetches a missing checkout and applies the patches. An
   existing checkout is left as it is, so delete it to pick up patch changes.
2. Edit files in `checkout/<engine>`.
3. `bun engines/setup.ts --export` rewrites every patch from the checkouts.
   Commit the patches; edits that were not exported exist on this machine only.

`setup.ts` is the source of truth for the split:

| Patch | Files it covers |
| --- | --- |
| re3 `librw-external-device` | `vendor/librw` |
| re3 `guest-hooks` | everything else |
| revc `modded-map-limits` | `src/core/{World.h,config.h,main.h,main.cpp}` |
| revc `guest-hooks` | everything else |

So in reVC any hook in `src/core/main.cpp` lands in `modded-map-limits`.

## Traps

- **C++ standard:** the guest builds with the engines' default standard. Only
  `exit_door.cpp`, `audio_device.cpp` and the shared `src/portal` sources build as C++20 (listed in
  each checkout's `src/CMakeLists.txt`). Keep newer C++ out of every other guest
  file and out of the headers they include.
- **Camera Beta:** re3 and reVC measure it opposite ways round. Read the sign
  off the live camera, as `PlaceCamera` in `engine/player.cpp` does.
- **One source, two engines:** every change here must build in both.
- Symbols the patches define for the guest are declared once, in
  `engine/patched_symbols.h`.

## Graphics settings

- **Live:** the guest re-reads the graphics keys of `re3.ini` / `reVC.ini`
  within a second of a change (`engine/graphics_watch.cpp`; the key list is
  `MultiverseGuestReloadGraphics` in `core/re3.cpp`) and logs what is on.
  Controls and sound are not re-read.
- **Neo effects** need `neo/neo.txd` or, as modded installs have it,
  `scripts/neo/`. Without it the neo menu options do not exist and their ini
  keys are ignored.
- **MSAA** does nothing in a guest: the host owns the render target.
- The ini parser never overwrites a key it holds: reset it before a re-read.

## Verify

```
engines\build.cmd re3
engines\build.cmd revc
bun run lint
```

`bun run lint` needs a guest build to exist. None of these start a game.
