// Proves that the stick and the server know the same pairing code, without sending the code.
// The proof includes the certificate of the server. Somebody in between has another certificate, so
// their proof is wrong. See docs/sync-protocol.md.
import { createHmac, pbkdf2, randomBytes, timingSafeEqual } from "node:crypto";
import { promisify } from "node:util";
import { cleanCode, sha256 } from "./auth.ts";

/** This makes it slow to guess the code from a proof. */
const ROUNDS = 10_000;
const derive = promisify(pbkdf2);

/**
 * Make the key that only somebody with the code can make.
 * @param codeHash The SHA-256 of the code
 * @param nonce A random text that the stick makes for every try
 */
const makeKey = (codeHash: string, nonce: string): Promise<Buffer> => derive(codeHash, nonce, ROUNDS, 32, "sha256");

/** @param certificate The server's own certificate, or an empty text if the stick doesn't use one */
function makeProof(key: Buffer, who: "stick" | "server", certificate: string, token = ""): string {
  return createHmac("sha256", key).update(`netstick-${who}\n${certificate && sha256(certificate)}\n${token}`).digest("hex");
}

/** Compare two texts. The time it takes says nothing about where they differ. */
function isSame(a: unknown, b: string): boolean {
  return typeof a === "string" && a.length === b.length && timingSafeEqual(Buffer.from(a.padEnd(b.length)), Buffer.from(b));
}

/**
 * Check the proof of a stick.
 * @returns A function that makes the proof of the server, or null if the stick used another code or certificate
 */
export async function checkStick(codeHash: string, certificate: string, nonce: string, proof: unknown): Promise<((token: string) => string) | null> {
  const key = await makeKey(codeHash, nonce);
  return isSame(proof, makeProof(key, "stick", certificate)) ? (token) => makeProof(key, "server", certificate, token) : null;
}

/**
 * Start pairing, as a stick.
 * @returns What to send to the server, and a function that checks if the answer is from a server with the code
 */
export async function startPairing(code: string, certificate = "") {
  const nonce = randomBytes(16).toString("hex");
  const key = await makeKey(sha256(cleanCode(code)), nonce);
  return {
    request: { nonce, proof: makeProof(key, "stick", certificate) },
    isServer: (answer: { token: string; proof: string }) => isSame(answer.proof, makeProof(key, "server", certificate, answer.token)),
  };
}
