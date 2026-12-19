/** What the setup scripts share: running commands and finding build tools. */
import { existsSync, readdirSync } from "node:fs";
import { join } from "node:path";

/** Runs a command and returns its raw output; throws with its output on failure. */
export function run(command: string[], cwd: string): Buffer {
  const result = Bun.spawnSync(command, { cwd, stderr: "pipe" });
  if (!result.success) {
    throw new Error(`${command.join(" ")}\n${result.stdout}${result.stderr}`);
  }
  return result.stdout;
}

/** `tool` in the newest version folder of `root` that has it; throws if none does. */
export function findNewest(root: string, tool: string, install: string): string {
  const found = readdirSync(root)
    .sort()
    .reverse()
    .map((version) => join(root, version, tool))
    .find((path) => existsSync(path));
  if (!found) {
    throw new Error(`${tool} not found under ${root}; install ${install}`);
  }
  return found;
}
