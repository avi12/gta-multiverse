/**
 * Prepares the guest engines. This repository holds only our patches; the
 * engine sources are fetched at a pinned commit into engines/checkout/, which
 * git ignores.
 *
 *   bun engines/setup.ts            fetch the engines and apply the patches
 *   bun engines/setup.ts --export   write checkout edits back to the patches
 */
import { existsSync, mkdirSync, readdirSync, rmSync } from "node:fs";
import { join } from "node:path";
import { fetchDsoal, fetchOpenAl } from "./openal";

const UPSTREAM = "https://github.com/Cai1Hsu/re3.git";
const KITS_BIN = "C:/Program Files (x86)/Windows Kits/10/bin";
const CHECKOUTS = join(import.meta.dir, "checkout");
const PATCHES = join(import.meta.dir, "patches");
const BYTES_PER_ROW = 12;

/** One patch file and the upstream paths it covers. */
interface Patch {
  name: string;
  paths: string[];
}

/** An engine: its pinned upstream commit, our patches, and missing shaders. */
interface Engine {
  name: string;
  commit: string;
  patches: Patch[];
  shaders: string[];
}

const ENGINES: Engine[] = [
  {
    name: "re3",
    commit: "19d2deaa36a4b51e577d69514f5dc39d92b87427",
    patches: [
      { name: "librw-external-device", paths: ["vendor/librw"] },
      { name: "guest-hooks", paths: [".", ":!vendor/librw"] },
    ],
    shaders: [],
  },
  {
    name: "revc",
    commit: "e19f40616349938de2ae02912a17813cc86ced15",
    patches: [
      {
        name: "modded-map-limits",
        paths: ["src/core/World.h", "src/core/config.h", "src/core/main.h", "src/core/main.cpp"],
      },
      {
        name: "guest-hooks",
        paths: [
          ".",
          ":!src/core/World.h",
          ":!src/core/config.h",
          ":!src/core/main.h",
          ":!src/core/main.cpp",
        ],
      },
    ],
    // Upstream ignores its compiled shaders, so these two are not in the source.
    shaders: ["colourfilterVC_PS", "neoWorldVC_PS"],
  },
];

/** Runs a command and returns its raw output; throws with stderr on failure. */
function run(command: string[], cwd: string): Buffer {
  const result = Bun.spawnSync(command, { cwd, stderr: "pipe" });
  if (!result.success) {
    throw new Error(`${command.join(" ")}\n${result.stdout}${result.stderr}`);
  }
  return result.stdout;
}

/** Path of a patch file. */
function patchPath(engine: Engine, patch: Patch): string {
  return join(PATCHES, engine.name, `${patch.name}.patch`);
}

/** Finds the newest x86 shader compiler in the Windows SDK. */
function findShaderCompiler(): string {
  const compiler = readdirSync(KITS_BIN)
    .sort()
    .reverse()
    .map((version) => join(KITS_BIN, version, "x86", "fxc.exe"))
    .find((path) => existsSync(path));
  if (!compiler) {
    throw new Error(`fxc.exe not found under ${KITS_BIN}; install the Windows SDK`);
  }
  return compiler;
}

/** Compiles the pixel shaders and writes the byte arrays the engine includes. */
async function compileShaders(engine: Engine, checkout: string): Promise<void> {
  if (engine.shaders.length === 0) {
    return;
  }
  const compiler = findShaderCompiler();
  const folder = join(checkout, "src/extras/shaders");
  for (const shader of engine.shaders) {
    const object = join(folder, "obj", `${shader}.cso`);
    run([compiler, "/nologo", "/T", "ps_2_0", "/Fo", object, `${shader}.hlsl`], folder);
    const bytes = [...new Uint8Array(await Bun.file(object).arrayBuffer())];
    const rows: string[] = [];
    for (let start = 0; start < bytes.length; start += BYTES_PER_ROW) {
      rows.push(`  ${bytes.slice(start, start + BYTES_PER_ROW).join(", ")}`);
    }
    await Bun.write(
      join(folder, "obj", `${shader}.inc`),
      `static unsigned char ${shader}_cso[] = {\n${rows.join(",\n")}\n};\n`,
    );
  }
}

/** Fetches one engine and applies its patches, unless it is already there. */
async function setUp(engine: Engine): Promise<void> {
  const checkout = join(CHECKOUTS, engine.name);
  if (existsSync(checkout)) {
    console.log(`${engine.name}: already set up`);
    return;
  }
  mkdirSync(checkout, { recursive: true });
  try {
    run(["git", "init", "-q"], checkout);
    run(["git", "config", "core.autocrlf", "false"], checkout);
    run(["git", "fetch", "-q", "--depth", "1", UPSTREAM, engine.commit], checkout);
    run(["git", "checkout", "-q", "--detach", engine.commit], checkout);
    for (const patch of engine.patches) {
      run(["git", "apply", "--whitespace=nowarn", patchPath(engine, patch)], checkout);
    }
    await compileShaders(engine, checkout);
  } catch (error) {
    // A half-made checkout would look finished on the next run.
    rmSync(checkout, { recursive: true, force: true });
    throw error;
  }
  console.log(`${engine.name}: ready`);
}

/** Writes the checkout's edits back to the engine's patch files. */
async function exportPatches(engine: Engine): Promise<void> {
  const checkout = join(CHECKOUTS, engine.name);
  run(["git", "add", "--intent-to-add", "."], checkout);
  for (const patch of engine.patches) {
    // One context line is enough at a pinned commit and carries little upstream code.
    const diff = run(
      ["git", "diff", "--binary", "-U1", engine.commit, "--", ...patch.paths],
      checkout,
    );
    await Bun.write(patchPath(engine, patch), diff);
  }
  console.log(`${engine.name}: patches exported`);
}

const action = process.argv.includes("--export") ? exportPatches : setUp;
await Promise.all(ENGINES.map(action));
await fetchOpenAl();
await fetchDsoal();
