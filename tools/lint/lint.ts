// The C++ gate: `bun run lint [--fix | --staged]`.
//
// Builds one compile database out of the plugin build and the guest engine
// build, then runs avi12-lint's C++ steps (clang-format, clang-tidy, the
// ast-grep house rules and the text check) over src/, tools/ and engines/guest/.

import { $ } from "bun";
import { resolve } from "node:path";

const ROOT = resolve(import.meta.dir, "../..").replaceAll("\\", "/");
// The preset with the test harness in, so its sources are analysed too.
const PRESET = "x86-test";
const PLUGIN_BUILD = `${ROOT}/build/${PRESET}`;
// Both guest engines compile the same guest sources; either database serves.
const GUEST_BUILDS = ["revc", "re3"].map(engine => `${ROOT}/build/engines/${engine}`);
const DATABASE = `${ROOT}/.verify/compile_commands.json`;
// The game is 32-bit, and clang would otherwise parse for the machine it runs on.
const TARGET = "--target=i686-pc-windows-msvc";

type Entry = { directory: string; file: string; command: string };

/** Entries of the guest engine build, for the sources under engines/guest. */
async function guestEntries(): Promise<Entry[]> {
  for (const build of GUEST_BUILDS) {
    const cache = Bun.file(`${build}/CMakeCache.txt`);
    if (!(await cache.exists())) {
      continue;
    }

    const ninja = /^CMAKE_MAKE_PROGRAM:\w+=(.+?)\r?$/m.exec(await cache.text())?.[1];
    if (!ninja) {
      throw new Error(`${build} is not a Ninja build`);
    }

    const entries: Entry[] = await $`${ninja} -C ${build} -t compdb`.json();
    return entries.filter(({ file }) => file.replaceAll("\\", "/").includes("/engines/guest/"));
  }

  throw new Error('No guest engine build: run "engines\\build.cmd revc" first');
}

async function writeDatabase(): Promise<void> {
  await $`cmd /d /c tools\\build.cmd ${PRESET} --configure-only`.cwd(ROOT).quiet();
  const plugins: Entry[] = await Bun.file(`${PLUGIN_BUILD}/compile_commands.json`).json();
  const entries = [...plugins, ...(await guestEntries())].map(entry => ({
    ...entry,
    command: entry.command.replace(/^("[^"]+"|\S+)/, `$1 ${TARGET}`)
  }));
  await Bun.write(DATABASE, JSON.stringify(entries, null, 2));
}

/** House rules that neither clang-tidy nor the ast-grep pack states. */
async function findRestrictedSyntax(): Promise<string[]> {
  const listed = await $`git ls-files src tools engines/guest`.cwd(ROOT).text();
  const sources = listed.split("\n").filter(file => /\.(cc|cpp|h)$/.test(file));
  const findings = await Promise.all(
    sources.map(async file => {
      const lines = (await Bun.file(`${ROOT}/${file}`).text()).split("\n");
      return lines.flatMap((line, i_line) => {
        const isEndlessFor = /for\s*\(\s*;\s*;\s*\)/.test(line.replace(/\/\/.*$/, ""));
        return isEndlessFor ? [`${file}:${i_line + 1}: write an endless loop as while (true)`] : [];
      });
    })
  );
  return findings.flat();
}

await writeDatabase();
const findings = await findRestrictedSyntax();
for (const finding of findings) {
  console.log(finding);
}

const lint = await $`bun run avi12-lint --only=cpp ${Bun.argv.slice(2)}`
  .cwd(ROOT)
  .env({ ...process.env, AVI12_LINT_REQUIRE_CPP: "1" })
  .nothrow();
process.exit(findings.length > 0 ? 1 : lint.exitCode);
