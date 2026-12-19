# gta-multiverse

Portals inside GTA San Andreas into Vice City and GTA III.

## Agent-oriented codebase

The codebase is maintained by agents. Keep it so that one with no prior context
can find, change and verify anything, and check that each change leaves it so.

- **Findable:** every directory holds one concern, and every file opens with a
  comment saying what it is for. At most 8-10 files per directory and 400 lines
  per file.
- **Mapped:** a directory with its own contracts or traps has a short `CLAUDE.md`
  saying what lives there, what must stay true and how to verify it.
- **One source of truth:** contracts, addresses and constants live in one place
  that the rest reads. Keep docs beside what they describe, and update them in
  the same commit.
- **Verifiable without a person:** every behaviour can be built, linted and
  exercised by a command that exits non-zero on failure and opens nothing on
  screen. Add the command with the behaviour.
- **Readable failures:** log what failed, with which input, to a file an agent
  can read. Never leave a dialog waiting.
- **No hidden steps:** anything done by hand or with a scratch script becomes a
  script in `tools/`.

## Rules

- The repository holds our code and our patches, never a game's files or
  decompiled source. Never push.
- C++ follows the Google C++ Style Guide: `bun run lint`.
- Hot swap: all portal state lives in `multiverse_gameplay.dll`; engines and
  gameplay reload in the running game, and a gameplay swap hands the running
  guests over, leaving their place and settings alone. Only `multiverse_portals.asi` and
  `gameplay_api.h` need a restart, so keep them small. Never close a running
  game to apply a change that can swap.

After launching the game, run `tools/watch_game/watch_game.ps1` in the
background: it exits on an error dialog, a logged fault or the game ending.
