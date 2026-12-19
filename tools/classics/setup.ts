// Makes (or updates) the RTX Remix copies of GTA III and Vice City:
//   bun tools/classics/setup.ts [III] [VC]          everything, game closed
//   bun tools/classics/setup.ts --live [III] [VC]   settings only, game running
// The originals are only read.

import { $ } from "bun";
import { cp, exists, rename } from "node:fs/promises";
import { resolve } from "node:path";
import { chosenGames, type Game, REMIX_FILES } from "./games";

const HERE = import.meta.dir;
const BUILD = resolve(HERE, "../../build/classics");
const PLUGIN = "multiverse_remix.asi";

async function copyGame({ source, folder }: Game): Promise<void> {
  if (await exists(folder)) {
    return;
  }

  console.log(`copying ${source} -> ${folder}`);
  await cp(source, folder, { recursive: true, errorOnExist: true, force: false });
}

async function installRemix({ folder, shaderPlugins }: Game): Promise<void> {
  await cp(`${REMIX_FILES}/.trex`, `${folder}/.trex`, { recursive: true });
  await cp(`${REMIX_FILES}/d3d9.dll`, `${folder}/d3d9.dll`);
  // Replaces the copy's own Direct3D 8 wrapper.
  await cp(`${REMIX_FILES}/d3d8to9.dll`, `${folder}/d3d8.dll`);
  for (const bridge of [`${folder}/bridge.conf`, `${folder}/.trex/bridge.conf`]) {
    await cp(`${HERE}/config/bridge.conf`, bridge);
  }

  for (const plugin of shaderPlugins) {
    const path = `${folder}/scripts/${plugin}`;
    if (await exists(path)) {
      await rename(path, `${path}.off`);
    }
  }
}

// A running game applies this through multiverse_remix.asi.
async function installSettings({ folder }: Game): Promise<void> {
  await cp(`${HERE}/config/rtx.conf`, `${folder}/rtx.conf`);
}

const args = Bun.argv.slice(2);
const isLive = args.includes("--live");
const games = chosenGames(args.filter(arg => arg !== "--live"));
if (!isLive) {
  await $`cmd /d /c ${resolve(HERE, "plugin/build.cmd")} ${BUILD}`.quiet();
}

for (const [name, game] of games) {
  if (!isLive) {
    await copyGame(game);
    await installRemix(game);
    await cp(`${BUILD}/${PLUGIN}`, `${game.folder}/scripts/${PLUGIN}`);
  }

  await installSettings(game);
  console.log(`${name}: ${isLive ? "settings applied" : "installed"} in ${game.folder}`);
}
