// Compiles the screen of the real stick to WebAssembly, for the mock stick.
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { commands } from "@yowasp/clang";

type Tree = { [name: string]: Tree | Uint8Array };

const PROJECT = fileURLToPath(new URL("../../../", import.meta.url));
const COMPONENTS = "firmware/components";
const MOCK = "server/tools/mock-stick/screen";
/** screen.c is a part of mock_screen.c. The others need the chip. */
const NOT_COMPILED = ["screen.c", "screen_files.c", "screen_none.c", "screen_panel.c", "screen_settings_json.c", "screen_state.c"];

function readFolder(path: string): Tree {
  const entries = readdirSync(path, { withFileTypes: true });
  return Object.fromEntries(
    entries.map((entry) => {
      const full = join(path, entry.name);
      return [entry.name, entry.isDirectory() ? readFolder(full) : new Uint8Array(readFileSync(full))];
    }),
  );
}

/**
 * Compile the screen.
 * @returns The WebAssembly
 */
export async function buildScreen(): Promise<Uint8Array> {
  const components: Tree = {};
  for (const name of ["screen", "network", "settings", "sync"]) components[name] = readFolder(join(PROJECT, COMPONENTS, name));
  const files: Tree = {
    firmware: { components },
    server: { tools: { "mock-stick": { screen: readFolder(join(PROJECT, MOCK)) } } },
  };
  const sources = Object.keys(components.screen as Tree)
    .filter((name) => name.endsWith(".c") && !NOT_COMPILED.includes(name))
    .map((name) => `${COMPONENTS}/screen/${name}`);
  const folders = [`${MOCK}/include`, ...["screen", "screen/include", "screen/assets", "network/include", "settings/include", "sync/include"].map((name) => `${COMPONENTS}/${name}`)];

  // "reactor" is a program without main(), that keeps its memory between calls.
  const options = ["-std=gnu23", "-Os", "-D_GNU_SOURCE", "-mexec-model=reactor", "-Wl,--strip-all", `--embed-dir=${COMPONENTS}/screen/assets`];
  const result = await commands.clang(
    [...options, ...folders.map((folder) => `-I${folder}`), `${MOCK}/mock_screen.c`, ...sources, "-o", "screen.wasm"],
    files,
  );
  return (result as Tree)["screen.wasm"] as Uint8Array;
}
