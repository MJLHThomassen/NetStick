// Signs the firmware of a release, so that sticks accept it over Wi-Fi.
//
//   FIRMWARE_SIGNING_KEY="..." node tools/sign.mjs <folder> <version> <board> <board>...
//
// The folder has the files netstick-<board>-update.bin. This adds firmware.json, which tells the
// server what is in the release. Without a folder, it only checks the key.
import { createHash, createPrivateKey, createPublicKey, sign } from "node:crypto";
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";

const KEY_FILE = new URL("../components/firmware_update/firmware_update_key.h", import.meta.url);

/**
 * Read the secret key, and check that the sticks have the public key that belongs to it.
 * @returns The secret key
 */
function readKey() {
  const secret = process.env.FIRMWARE_SIGNING_KEY?.trim();
  if (!secret) throw new Error("FIRMWARE_SIGNING_KEY is missing. Add it to the secrets of the repository.");

  const key = createPrivateKey(secret);
  if (key.asymmetricKeyDetails?.namedCurve !== "prime256v1") throw new Error("The key has to use the curve P-256.");

  // The last 65 bytes of this format are the key itself.
  const publicKey = createPublicKey(key).export({ type: "spki", format: "der" }).subarray(-65).toString("base64");
  const known = /FIRMWARE_UPDATE_KEY "(.*)"/.exec(readFileSync(KEY_FILE, "utf8"))?.[1];
  if (known !== publicKey) {
    throw new Error(`The sticks don't know this key. Put this in firmware_update_key.h:\n${publicKey}`);
  }

  return key;
}

/**
 * Sign the firmware of one board.
 * @returns What the server and the stick have to know about it
 */
function signBoard(key, folder, version, board) {
  const file = `netstick-${board}-update.bin`;
  const data = readFileSync(join(folder, file));
  const sha256 = createHash("sha256").update(data).digest("hex");

  // firmware_update_signature.c checks the same text.
  const text = `netstick-firmware\n${board}\n${version}\n${data.length}\n${sha256}\n`;
  const signature = sign("sha256", Buffer.from(text), { key, dsaEncoding: "ieee-p1363" }).toString("base64");
  return { file, size: data.length, sha256, signature };
}

const [folder, version, ...boards] = process.argv.slice(2);
const key = readKey();
console.log("The key is right.");

if (folder) {
  const signed = Object.fromEntries(boards.map((board) => [board, signBoard(key, folder, version, board)]));
  writeFileSync(join(folder, "firmware.json"), JSON.stringify({ version, boards: signed }, null, 2) + "\n");
  console.log(`Signed ${version} for ${boards.join(", ")}.`);
}
