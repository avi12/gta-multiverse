// Lets a 32-bit game use 4 GB instead of 2 GB (the PE "large address aware"
// flag): three games' worth of worlds and engine swaps do not fit in 2 GB.
// Keeps a backup beside the file. Run with the game closed:
//   bun tools/large_address/large_address.ts "<game>\gta_sa.exe"

import { copyFileSync, existsSync, readFileSync, writeFileSync } from "node:fs";

const PE_OFFSET_AT = 0x3c;
/** Offset of FileHeader.Characteristics from the "PE\0\0" signature. */
const CHARACTERISTICS_AT = 22;
const LARGE_ADDRESS_AWARE = 0x20;

const path = process.argv[2];
if (!path) {
  throw new Error("usage: large_address.ts <exe>");
}
const image = readFileSync(path);
const flagsAt = image.readUInt32LE(PE_OFFSET_AT) + CHARACTERISTICS_AT;
const flags = image.readUInt16LE(flagsAt);
if (flags & LARGE_ADDRESS_AWARE) {
  console.log("large address: already set");
} else {
  const backup = `${path}.before-large-address`;
  if (!existsSync(backup)) {
    copyFileSync(path, backup);
  }
  image.writeUInt16LE(flags | LARGE_ADDRESS_AWARE, flagsAt);
  writeFileSync(path, image);
  console.log("large address: set");
}
