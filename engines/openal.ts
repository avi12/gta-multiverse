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

/** DSOAL, DirectSound on top of OpenAL Soft, which San Andreas plays through. */
const DSOAL = {
  build: "DSOAL_r699",
  sha256: "a668d82d0e1b60eae438570de6e83f4fd425200e04fe90d2686d0dc0b1e7a5d6",
  output: join(import.meta.dir, "../build/dsoal"),
};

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

/** Downloads `url`; throws unless its contents have the pinned digest. */
async function download(url: string, sha256: string): Promise<ArrayBuffer> {
  const bytes = await (await fetch(url)).arrayBuffer();
  const digest = new Bun.CryptoHasher("sha256").update(bytes).digest("hex");
  if (digest !== sha256) {
    throw new Error(`${url}: unexpected sha256 ${digest}`);
  }
  return bytes;
}

/** Fetches DSOAL, naming its OpenAL dsoal_openal.dll so our shim can stand in front. */
export async function fetchDsoal(): Promise<void> {
  const { build, sha256, output } = DSOAL;
  const library = join(output, "dsoal_openal.dll");
  if (existsSync(library)) {
    console.log("dsoal: already set up");
    return;
  }
  const url = `https://github.com/kcat/dsoal/releases/download/archive/${build}.zip`;
  const bytes = await download(url, sha256);
  rmSync(output, { recursive: true, force: true });
  mkdirSync(output, { recursive: true });
  // A zip inside the zip.
  await Bun.write(join(output, "release.zip"), bytes);
  run([TAR, "-xf", "release.zip"], output);
  run([TAR, "-xf", `${build}.zip`], output);
  const files = join(output, "DSOAL/Win32");
  await Bun.write(join(output, "dsound.dll"), Bun.file(join(files, "dsound.dll")));
  await Bun.write(library, Bun.file(join(files, "dsoal-aldrv.dll")));
  console.log(`dsoal: ${build} ready`);
}

/** Downloads, verifies and unpacks the release, unless it is already there. */
export async function fetchOpenAl(): Promise<void> {
  const library = join(OUTPUT, `${NAME}.lib`);
  if (existsSync(library)) {
    console.log("openal: already set up");
    return;
  }
  const bytes = await download(URL, SHA256);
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
  await fetchDsoal();
}
