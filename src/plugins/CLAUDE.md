# src/plugins: the DLLs the game loads

| Where | What |
| --- | --- |
| `quickstart/` | `multiverse_quickstart.asi`: straight into free roam |
| `portals/` | `multiverse_portals.asi`: hooks only; swaps in the gameplay DLL |
| `portals/gameplay/` | `multiverse_gameplay.dll`: everything the portals do |
| `portals/gameplay/swap/` | what carries over an engine or gameplay swap |
| `portals/gameplay/hooks/` | the hook the gameplay DLL installs itself |
| `audio_follow/` | `dsoal-aldrv.dll`: moves the game's sound with Windows |

## Contracts and traps

- `portals/gameplay_api.h` is the only thing the `.asi` and the gameplay DLL
  share. Changing it, `host.*` or `plugin_main.cc` needs a game restart.
- `portals/session.h` is private to the gameplay DLL and may change freely;
  what must survive a swap goes through `swap/handover.cc`.
- Every hook the gameplay DLL installs must be removed in
  `MultiverseGameplayStop`.

## Verify

`tools\build.cmd x86-release` and `bun run lint`.
