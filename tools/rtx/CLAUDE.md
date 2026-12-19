# tools/rtx: the RTX Remix copy of San Andreas

`setup.ps1` makes or refreshes a copy of the game that runs under Remix, never
the player's own. `config/rtx.conf` is read at start; `config/multiverse_rtx.ini`
also applies to a running game. The code is in `src/sa/rtx/`.

The repository holds no game files and no Remix binaries: pass `-Source` and
`-Remix`. Remix's frame is captured with the environment variables
`DXVK_DUMP_SCREENSHOT_FRAME` and `DXVK_SCREENSHOT_PATH`; the test harness's own
captures come out blank.
