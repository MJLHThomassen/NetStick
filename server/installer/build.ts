// Builds an installer. Run "npm run build" first.
//   node installer/build.ts windows|mac|linux-amd64|linux-arm64
// Windows needs Inno Setup, Mac needs a Mac, and Linux needs dpkg-deb.
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { chmodSync, cpSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const NODE_VERSION = "v24.24.0";
const INSTALLER = dirname(fileURLToPath(import.meta.url));
const SERVER = dirname(INSTALLER);
const BUILD = join(INSTALLER, "build");
const version: string = JSON.parse(readFileSync(join(SERVER, "package.json"), "utf8")).version;

const run = (command: string, args: string[], cwd = INSTALLER) => execFileSync(command, args, { cwd, stdio: "inherit" });

/** Put the version in a file of the installer. */
function copyWithVersion(from: string, to: string): void {
  mkdirSync(dirname(to), { recursive: true });
  writeFileSync(to, readFileSync(join(INSTALLER, from), "utf8").replaceAll("{VERSION}", version));
}

/** Copy a script that the system runs. */
function copyScript(from: string, to: string): void {
  copyWithVersion(from, to);
  chmodSync(to, 0o755);
}

/** Download a file of Node.js and check that it is complete. */
async function downloadNode(name: string): Promise<Buffer> {
  const get = async (file: string) => {
    const response = await fetch(`https://nodejs.org/dist/${NODE_VERSION}/${file}`);
    if (!response.ok) throw new Error(`nodejs.org answered ${response.status} for ${file}`);
    return Buffer.from(await response.arrayBuffer());
  };
  const [file, list] = await Promise.all([get(name), get("SHASUMS256.txt")]);
  const sha256 = createHash("sha256").update(file).digest("hex");
  if (!list.toString().split("\n").includes(`${sha256}  ${name}`)) throw new Error(`${name} is not the file that Node.js published.`);
  return file;
}

/** Get the program "node" for Mac or Linux. */
async function addNode(platform: string, to: string): Promise<void> {
  const name = `node-${NODE_VERSION}-${platform}`;
  mkdirSync(dirname(to), { recursive: true });
  writeFileSync(join(BUILD, `${name}.tar.gz`), await downloadNode(`${name}.tar.gz`));
  run("tar", ["-xzf", `${name}.tar.gz`, `${name}/bin/node`], BUILD);
  renameSync(join(BUILD, name, "bin/node"), to);
}

/** Copy the server and the packages it needs. */
function addServer(to: string): void {
  mkdirSync(to, { recursive: true });
  for (const name of ["package.json", "package-lock.json", "src", "dist", "dist-mock/mock-stick.mjs"]) {
    cpSync(join(SERVER, name), join(to, name), { recursive: true });
  }
  // On Windows npm is a script, and those need a shell.
  execFileSync("npm ci --omit=dev --ignore-scripts --no-audit --no-fund", { cwd: to, stdio: "inherit", shell: true });
  cpSync(join(SERVER, "../LICENSE"), join(to, "LICENSE"));
  cpSync(join(SERVER, "../THIRD-PARTY-NOTICES.md"), join(to, "THIRD-PARTY-NOTICES.md"));
}

async function buildWindows(): Promise<void> {
  const app = join(BUILD, "app");
  addServer(join(app, "server"));
  writeFileSync(join(app, "node.exe"), await downloadNode("win-x64/node.exe"));
  // This compiler is a part of Windows.
  const compiler = join(process.env.windir ?? "", "Microsoft.NET/Framework64/v4.0.30319/csc.exe");
  const source = (name: string) => join(INSTALLER, "windows", name);
  run(compiler, [
    "/nologo", "/target:winexe", "/optimize", "/warnaserror", `/out:${join(app, "NetStick.exe")}`,
    `/win32icon:${source("netstick.ico")}`, `/win32manifest:${source("NetStick.manifest")}`,
    `/resource:${source("netstick.ico")},running.ico`, `/resource:${source("netstick-stopped.ico")},stopped.ico`,
    "/reference:System.Windows.Forms.dll,System.Drawing.dll", source("NetStick.cs"),
  ]);
  const innoSetup = join(process.env["ProgramFiles(x86)"] ?? "", "Inno Setup 6", "ISCC.exe");
  run(innoSetup, [`/DVersion=${version}`, join(INSTALLER, "windows/netstick.iss")]);
}

async function buildMac(): Promise<void> {
  const root = join(BUILD, "root");
  const app = join(root, "Library/NetStick");
  addServer(join(app, "server"));
  // One program for both kinds of Mac.
  await Promise.all([addNode("darwin-arm64", join(BUILD, "node-arm64")), addNode("darwin-x64", join(BUILD, "node-x64"))]);
  run("lipo", ["-create", join(BUILD, "node-arm64"), join(BUILD, "node-x64"), "-output", join(app, "node")]);
  copyWithVersion("mac/netstick.server.plist", join(root, "Library/LaunchDaemons/netstick.server.plist"));
  run("sh", ["mac/icon.sh", join(BUILD, "NetStick.icns")]);
  for (const [name, script] of [["NetStick", "open.sh"], ["Remove NetStick", "remove.sh"]] as const) {
    const contents = join(root, "Applications", `${name}.app`, "Contents");
    copyScript(`mac/${script}`, join(contents, "MacOS/run"));
    copyWithVersion("mac/Info.plist", join(contents, "Info.plist"));
    writeFileSync(join(contents, "Info.plist"), readFileSync(join(contents, "Info.plist"), "utf8").replaceAll("{NAME}", name).replaceAll("{ID}", name.toLowerCase().replaceAll(" ", "-")));
    cpSync(join(BUILD, "NetStick.icns"), join(contents, "Resources/NetStick.icns"));
  }
  for (const name of ["preinstall", "postinstall"]) copyScript(`mac/${name}`, join(BUILD, "scripts", name));
  copyWithVersion("mac/distribution.xml", join(BUILD, "distribution.xml"));
  run("pkgbuild", ["--root", root, "--component-plist", "mac/components.plist", "--scripts", join(BUILD, "scripts"), "--identifier", "netstick.server", "--version", version, "--ownership", "recommended", join(BUILD, "netstick.pkg")]);
  run("productbuild", ["--distribution", join(BUILD, "distribution.xml"), "--package-path", BUILD, "--resources", "mac/pages", join(BUILD, "NetStick-Mac.pkg")]);
}

async function buildLinux(architecture: "amd64" | "arm64"): Promise<void> {
  const root = join(BUILD, "root");
  const app = join(root, "usr/lib/netstick");
  addServer(join(app, "server"));
  await addNode(architecture === "amd64" ? "linux-x64" : "linux-arm64", join(app, "node"));
  copyScript("linux/netstick.sh", join(root, "usr/bin/netstick"));
  copyWithVersion("linux/netstick.service", join(root, "usr/lib/systemd/system/netstick.service"));
  copyWithVersion("linux/netstick.desktop", join(root, "usr/share/applications/netstick.desktop"));
  const icon = join(root, "usr/share/icons/hicolor/scalable/apps/netstick.svg");
  mkdirSync(dirname(icon), { recursive: true });
  cpSync(join(SERVER, "dashboard/public/icon.svg"), icon);
  copyWithVersion("linux/control", join(root, "DEBIAN/control"));
  writeFileSync(join(root, "DEBIAN/control"), readFileSync(join(root, "DEBIAN/control"), "utf8").replace("{ARCHITECTURE}", architecture));
  for (const name of ["postinst", "prerm", "postrm"]) copyScript(`linux/${name}`, join(root, "DEBIAN", name));
  // Everyone has to be able to read the files, whatever the settings of this computer are.
  run("chmod", ["-R", "u+rwX,go+rX,go-w", root]);
  run("dpkg-deb", ["--root-owner-group", "-Zxz", "--build", root, join(BUILD, `netstick-linux-${architecture}.deb`)]);
}

const builders: Record<string, () => Promise<void>> = {
  windows: buildWindows,
  mac: buildMac,
  "linux-amd64": () => buildLinux("amd64"),
  "linux-arm64": () => buildLinux("arm64"),
};
const build = builders[process.argv[2] ?? ""];
if (!build) throw new Error(`Choose one of: ${Object.keys(builders).join(", ")}`);
rmSync(BUILD, { recursive: true, force: true });
mkdirSync(BUILD, { recursive: true });
await build();
