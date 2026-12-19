# RTX Remix for standalone GTA III and Vice City

Scripts and one small ASI; no game or Remix files. Originals
(`Downloads\UC Grand Theft Auto`) are only read; the copies are
`C:\Games\GTA Multiverse\III RTX` and `Vice City RTX`. Remix 1.6.1 comes from
`downloads\remix-1.6.1\files`.

- `games.ts`: paths and per-game facts. `config/`: the settings (only home).
- `bun tools/classics/setup.ts [III|VC]`: copy, install, build the plugin.
- `bun tools/classics/setup.ts --live`: push `config/rtx.conf` to a running game.
- `bun tools/classics/run.ts <III|VC>`: off-screen muted run, Remix frame to
  `.verify\classics\<game>\*.png`; non-zero exit without one. Set `GAME_LOCK`
  to the shared lock folder when other agents launch games.
- `plugin/`: `multiverse_remix.asi`. Build log: `multiverse_remix.log` beside
  the game.

## What applies without a restart

Remix reads its config only at startup (its file watcher is for textures). The
plugin watches `rtx.conf` and sends changed keys through the bridge API
(`SetConfigVariable`, ABI read from the 1.6.1 client). Needs a restart:

- `bridge.conf` (including `exposeRemixApi`): read once by the bridge.
- A key removed from `rtx.conf`: the API can set a value, not restore a default.
- Options Remix only reads while starting (their description says so).
- The plugin itself, the Remix DLLs and the disabled shader plugins.

## Traps

- `d3d8.dll` must be Remix's `d3d8to9.dll`; `dinput8.dll` is the ASI loader.
- A kept-alive game inherits the launcher's output pipe: redirect to a file.
- The games stop drawing when not foreground; test mode posts `WM_ACTIVATEAPP`.
