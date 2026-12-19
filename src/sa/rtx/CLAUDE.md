# src/sa/rtx: San Andreas under RTX Remix

`loader.cc` is `multiverse_rtx.asi`; everything else is
`multiverse_rtx_live.dll`, swapped into the running game when reinstalled.

| Where | What |
| --- | --- |
| `remix_abi.h` | the Remix API structs and table slots in use |
| `settings.*` | `scripts\multiverse_rtx.ini`, reread when it changes |
| `sun.*` | sun or moon, from clock and weather |
| `lamps.*` | a sphere light on every night-time corona |

## Contracts and traps

- No Remix SDK header is here. The layouts were read from Remix 1.6.1's bridge
  and runtime; check them again before trusting another Remix version.
- `exposeRemixApi = True` is needed in `bridge.conf` and `.trex\bridge.conf`
  (`tools/rtx/setup.ps1` sets it). Without it the log says so.
- Hot swap: rebuild, then `tools/rtx/setup.ps1`. The loader, `live_api.h` and
  `*.conf` need a restart.
- The live DLL must destroy every light it made (`MultiverseRtxStop`), or a
  swap leaves them in the scene.

- A Remix dome light (a sky from a texture) lost the GPU device in most runs
  through the 1.6.1 bridge and was removed. Do not bring it back without
  repeated crash-free runs.
- Options that rebuild GPU resources (`rtx.graphicsPreset`) have crashed Remix
  when changed live: put them in `rtx.conf`.

## Verify

`scripts\multiverse_rtx.log` in the copy: the connection, each option applied
and the frame rate every 5 seconds.
