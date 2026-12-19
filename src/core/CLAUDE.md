# src/core: engine-agnostic helpers

The `multiverse_core` static library. Knows nothing about any one game.

| Where | What |
| --- | --- |
| `memory/` | address conversion, reads, DLL exports and verified code patching |
| `files/` | log, fault reports, well-known folders, DLL shadow copies, BMP writing |
| `audio/` | which device Windows plays to by default |
| `geometry.h` | 3D types and vector maths shared by the games and the portals |
| `keys.h` | whether a Windows key state says "held" |
| `monitor.*` | the primary monitor's size and refresh rate |

## Invariants and traps

- `memory/memory.h` is the one place that reinterprets bits; no
  `reinterpret_cast` elsewhere.
- Patches check the expected bytes first and log a skip.
- `geometry.h` types are laid out like the games' own vectors: do not add or
  reorder members.
- Each DLL has its own log state: a plugin calls `InitLog` for its file, and the
  swappable gameplay DLL `AppendLog`s to the portals one.
- The guest engines compile `audio/default_device.cc` and use `geometry.h`
  and `memory/memory.h`: keep these free of other `.cc` files.
- `files/bitmap.cc` is also compiled by `tools/test_host/build.cmd` and the
  `test_host` CMake target without the rest of the library, so it must not
  depend on other `.cc` files.
- A new `.cc` file is listed in the root `CMakeLists.txt`.

## Verify

`tools\build.cmd x86-release`, `tools\build.cmd x86-test` (no folder argument)
and `bun run lint`.
