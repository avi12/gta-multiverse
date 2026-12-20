# gta-multiverse

Live portals between Grand Theft Auto games: walk from San Andreas into Vice
City or GTA III. An experimental doorway to GTA V (story mode) is in progress.

Unofficial fan project, not affiliated with Rockstar Games or Take-Two. It ships
no game files: you need your own copies. Inspired by the portal mod Dryxio
showed.

## Status

Work in progress, built and tried on one Windows PC. Some paths, such as the
Build Tools location, are fixed in the scripts.

| Portal | State |
| --- | --- |
| San Andreas, Vice City, GTA III | works |
| GTA V seen from San Andreas | experimental |
| GTA V seen from Vice City and III | untested |
| Portals inside GTA V | not started |

## Requirements

- Windows, Visual Studio Build Tools (C++, CMake, Ninja), [Bun](https://bun.sh)
- GTA San Andreas 1.0 US with an ASI loader
- GTA III and Vice City installs
- For GTA V: Script Hook V, with its SDK unpacked to `build/scripthookv/sdk`

## Build

```
git clone --recurse-submodules https://github.com/avi12/gta-multiverse
cd gta-multiverse
bun install
bun engines/setup.ts
engines\build.cmd re3
engines\build.cmd revc
tools\build.cmd x86-release "<San Andreas folder>"
```

Tell it where the other games are, in
`<San Andreas folder>\scripts\multiverse_portals.ini`:

```ini
[ViceCity]
GameDir=<Vice City folder>
[GTA3]
GameDir=<GTA III folder>
```

The portals appear on Grove Street. F7 places them where you stand.

## Layout

`CLAUDE.md` files describe each part and how to verify it; start with
[CLAUDE.md](CLAUDE.md).

## License

[Apache 2.0](LICENSE) for this project's own code; see [NOTICE](NOTICE).
