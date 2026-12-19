/**
 * Fetches the OpenAL Soft release the engines play through, into build/openal/.
 * It is renamed to multiverse_openal.dll, so a running game that still holds an
 * older OpenAL32.dll loads this one with the next engine swap.
 */
import { existsSync, mkdirSync, readdirSync, rmSync } from "node:fs";
import { join } from "node:path";

const VERSION = "1.25.2";
const SHA256 = "67a0c4b800bd860c93c04f38caf8cbe4875f9c84700ac430efc451f70e265434";
const RELEASE = `openal-soft-${VERSION}-bin`;
const URL = `https://github.com/kcat/openal-soft/releases/download/${VERSION}/${RELEASE}.zip`;
const NAME = "multiverse_openal";
const MSVC = "C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/MSVC";
/** Windows' tar, which unpacks zip files; a Unix tar on PATH would not. */
const TAR = `${process.env.SystemRoot}/System32/tar.exe`;
const OUTPUT = join(import.meta.dir, "../build/openal");

/** Runs a command; throws with its output on failure. */
function run(command: string[], cwd: string): void {
  const result = Bun.spawnSync(command, { cwd });
  if (!result.success) {
    throw new Error(`${command.join(" ")}\n${result.stdout}${result.stderr}`);
  }
}

/** The newest 32-bit library manager of the MSVC Build Tools. */
function findLibraryManager(): string {
  const manager = readdirSync(MSVC)
    .sort()
    .reverse()
    .map((version) => join(MSVC, version, "bin/Hostx86/x86/lib.exe"))
    .find((path) => existsSync(path));
  if (!manager) {
    throw new Error(`lib.exe not found under ${MSVC}; install the MSVC Build Tools`);
  }
  return manager;
}

/** Downloads, verifies and unpacks the release, unless it is already there. */
export async function fetchOpenAl(): Promise<void> {
  const library = join(OUTPUT, `${NAME}.lib`);
  if (existsSync(library)) {
    console.log("openal: already set up");
    return;
  }
  const bytes = await (await fetch(URL)).arrayBuffer();
  const digest = new Bun.CryptoHasher("sha256").update(bytes).digest("hex");
  if (digest !== SHA256) {
    throw new Error(`${URL}: unexpected sha256 ${digest}`);
  }
  rmSync(OUTPUT, { recursive: true, force: true });
  mkdirSync(OUTPUT, { recursive: true });
  const archive = join(OUTPUT, "release.zip");
  await Bun.write(archive, bytes);
  run([TAR, "-xf", archive], OUTPUT);
  const release = join(OUTPUT, RELEASE);
  await Bun.write(join(OUTPUT, `${NAME}.dll`), Bun.file(join(release, "bin/Win32/soft_oal.dll")));
  const exports = await Bun.file(join(release, "libs/Win32/OpenAL32.def")).text();
  const definitions = join(OUTPUT, `${NAME}.def`);
  const renamed = exports.replace(/^LIBRARY.*$/m, "").replace(/^/, `LIBRARY ${NAME}.dll\n`);
  await Bun.write(definitions, renamed);
  run(
    [findLibraryManager(), "/nologo", "/machine:x86", `/def:${definitions}`, `/out:${library}`],
    OUTPUT,
  );
  console.log(`openal: ${VERSION} ready`);
}

if (import.meta.main) {
  await fetchOpenAl();
}
