// The two games and every path the setup and test scripts share.

export const INSTALL_ROOT = "C:/Games/GTA Multiverse";
export const REMIX_FILES = `${INSTALL_ROOT}/downloads/remix-1.6.1/files`;
const ORIGINALS = `${process.env.USERPROFILE}/Downloads/UC Grand Theft Auto`;

export type Game = {
  source: string;
  folder: string;
  executable: string;
  // Named apart, so that the test run's saved audio mute never reaches the game.
  testExecutable: string;
  // scripts/*.asi that draw with their own shaders, which Remix cannot trace.
  shaderPlugins: string[];
};

export const GAMES = {
  III: {
    source: `${ORIGINALS}/Grand Theft Auto III`,
    folder: `${INSTALL_ROOT}/III RTX`,
    executable: "gta3.exe",
    testExecutable: "gta3_test.exe",
    shaderPlugins: ["skygfx.asi", "sharptrails.asi"]
  },
  VC: {
    source: `${ORIGINALS}/Grand Theft Auto Vice City`,
    folder: `${INSTALL_ROOT}/Vice City RTX`,
    executable: "gta-vc.exe",
    testExecutable: "gta-vc_test.exe",
    shaderPlugins: ["skygfx.asi", "sharptrails.asi", "VCWaterEx.asi"]
  }
} as const satisfies Record<string, Game>;

export type GameName = keyof typeof GAMES;

/** The games named on the command line, or both. */
export function chosenGames(names: string[]): [GameName, Game][] {
  const all = Object.entries(GAMES) as [GameName, Game][];
  const unknown = names.filter(name => !(name in GAMES));
  if (unknown.length > 0) {
    throw new Error(`Unknown game ${unknown.join(", ")}; use III or VC`);
  }

  return names.length === 0 ? all : all.filter(([name]) => names.includes(name));
}
