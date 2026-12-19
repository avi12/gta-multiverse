# src/core: engine-agnostic helpers

The `multiverse_core` static library. Knows nothing about any one game.

| Where | What |
| --- | --- |
| `memory/` | address/pointer conversion and verified code patching |
| `files/` | log, well-known folders, DLL shadow copies, BMP writing |
| `geometry.h` | 3D types shared by the games and the portals |
| `monitor.*` | the primary monitor's size and refresh rate |

## Invariants and traps

- `memory/memory.h` is the one place that reinterprets bits; no
  `reinterpret_cast` elsewhere.
- Patches check the expected bytes first and log a skip.
- `geometry.h` types are laid out like the games' own vectors: do not add or
  reorder members.
- Each DLL has its own log state: a plugin calls `InitLog` for its file, and the
  swappable gameplay DLL `AppendLog`s to the portals one.
- `files/bitmap.cc` is also compiled by `tools/test_host/build.cmd` and the
  `test_host` CMake target without the rest of the library, so it must not
  depend on other `.cc` files.
- A new `.cc` file is listed in the root `CMakeLists.txt`.

## Verify

`tools\build.cmd x86-release`, `tools\build.cmd x86-test` (no folder argument)
and `bun run lint`.
