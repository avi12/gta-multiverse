// One unattended, off-screen, muted run that dumps Remix's frame as a PNG:
//   bun tools/classics/run.ts <III|VC> [--frame 900] [--seconds 90] [--keep]
// Exits non-zero when no frame was dumped.

import { $ } from "bun";
import { cp, mkdir, rm } from "node:fs/promises";
import { homedir, tmpdir } from "node:os";
import { resolve } from "node:path";
import { parseArgs } from "node:util";
import { chosenGames } from "./games";

const HERE = import.meta.dir;
const WATCH = `${homedir()}/.claude/scratch-library/launch-watch/watch.ps1`;
const OUTPUT = resolve(HERE, "../../.verify/classics");
// Shared with every other script that launches a game.
const LOCK = process.env.GAME_LOCK ?? `${tmpdir()}/gta-multiverse-gamelock`;
const LOCK_RETRY_MS = 5000;

const { values, positionals } = parseArgs({
  args: Bun.argv.slice(2),
  options: {
    frame: { type: "string", default: "900" },
    seconds: { type: "string", default: "90" },
    keep: { type: "boolean", default: false }
  },
  allowPositionals: true
});
if (positionals.length !== 1) {
  throw new Error("usage: run.ts <III|VC> [--frame n] [--seconds n] [--keep]");
}

const [[name, game]] = chosenGames(positionals);
const shots = `${OUTPUT}/${name}`;

async function takeLock(): Promise<void> {
  while (true) {
    try {
      await mkdir(LOCK);
      return;
    } catch {
      await Bun.sleep(LOCK_RETRY_MS);
    }
  }
}

await takeLock();
try {
  await rm(shots, { recursive: true, force: true });
  await mkdir(shots, { recursive: true });
  await rm(`${game.folder}/multiverse_remix.log`, { force: true });
  await cp(`${game.folder}/${game.executable}`, `${game.folder}/${game.testExecutable}`);
  const env = {
    ...process.env,
    MULTIVERSE_TEST: "1",
    DXVK_DUMP_SCREENSHOT_FRAME: values.frame,
    DXVK_SCREENSHOT_PATH: `${shots.replaceAll("/", "\\")}\\`
  };
  const keep = values.keep ? ["-KeepRunning"] : [];
  await $`pwsh -NoProfile -File ${WATCH} -Exe ${`${game.folder}/${game.testExecutable}`} -WorkDir ${game.folder} -Desktop quiet -Seconds ${values.seconds} ${keep}`.env(
    env
  );
} finally {
  await rm(LOCK, { recursive: true, force: true });
}

const dumps = [...new Bun.Glob("**/*.dds").scanSync(shots)];
for (const dump of dumps) {
  const png = `${shots}/${dump.replace(/\.dds$/, ".png")}`;
  await $`python -I ${HERE}/dds_to_png.py ${`${shots}/${dump}`} ${png}`.quiet();
  console.log(png);
}

process.exit(dumps.length > 0 ? 0 : 1);
