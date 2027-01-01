import { createHash, randomBytes, randomInt, scrypt, timingSafeEqual } from "node:crypto";
import type { DatabaseSync } from "node:sqlite";
import { promisify } from "node:util";
import { HttpError } from "./errors.ts";

const scryptAsync = promisify<string, Buffer, number, Buffer>(scrypt);
const SESSION_MS = 30 * 24 * 60 * 60 * 1000;
const PASSWORD_KEY = "password";

export const sha256 = (text: string): string => createHash("sha256").update(text).digest("hex");
export const newToken = (): string => randomBytes(32).toString("base64url");

// Without 0/O and 1/I/L, because people have to type these codes over.
const CODE_LETTERS = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
export function newCode(length = 8): string {
  let code = "";
  for (let i = 0; i < length; i++) code += CODE_LETTERS[randomInt(CODE_LETTERS.length)];
  return code;
}
export const cleanCode = (input: unknown): string =>
  typeof input === "string" ? input.toUpperCase().replace(/[^A-Z0-9]/g, "") : "";
/** @returns The code in groups of 4, like "ABCD-EFGH" */
export const showCode = (code: string): string => code.replace(/(.{4})(?=.)/g, "$1-");

/** Block an address after too many wrong passwords or codes. */
export class FailureLimiter {
  #failures = new Map<string, { count: number; until: number }>();
  #max: number;
  #windowMs: number;

  constructor(max = 10, windowMs = 15 * 60 * 1000) {
    this.#max = max;
    this.#windowMs = windowMs;
  }

  check(address: string): void {
    const entry = this.#failures.get(address);
    if (entry && entry.until > Date.now() && entry.count >= this.#max) {
      throw new HttpError(429, "Too many failed attempts. Try again in 15 minutes.");
    }
  }

  fail(address: string): void {
    const now = Date.now();
    for (const [key, entry] of this.#failures) if (entry.until <= now) this.#failures.delete(key);
    const entry = this.#failures.get(address) ?? { count: 0, until: 0 };
    this.#failures.set(address, { count: entry.count + 1, until: now + this.#windowMs });
  }

  succeed(address: string): void {
    this.#failures.delete(address);
  }
}

export class Auth {
  #db: DatabaseSync;
  #setupCode: string | null = null;
  #announce: (code: string | null) => void;

  /** @param announceSetupCode Gets a new setup code, or null if it is not needed anymore */
  constructor(db: DatabaseSync, announceSetupCode: (code: string | null) => void) {
    this.#db = db;
    this.#announce = announceSetupCode;
  }

  #passwordHash(): string | null {
    const row = this.#db.prepare("SELECT value FROM settings WHERE key = ?").get(PASSWORD_KEY);
    return row ? String(row.value) : null;
  }

  /**
   * Check if a password still has to be chosen. If so, a setup code is written to the log.
   * The code prevents strangers from claiming a new server that is on the internet.
   */
  setupNeeded(): boolean {
    if (this.#passwordHash() !== null) return false;
    if (!this.#setupCode) {
      this.#setupCode = newCode();
      this.#announce(showCode(this.#setupCode));
    }
    return true;
  }

  async setup(code: unknown, password: unknown): Promise<void> {
    if (!this.setupNeeded()) throw new HttpError(409, "NetStick is already set up.");
    if (cleanCode(code) !== this.#setupCode) throw new HttpError(403, "Wrong setup code.");
    const hash = await hashPassword(password);
    // Check again, someone else can finish the setup while the password is hashed.
    if (!this.setupNeeded()) throw new HttpError(409, "NetStick is already set up.");
    this.#savePassword(hash);
    this.#setupCode = null;
    this.#announce(null);
  }

  async checkPassword(password: unknown): Promise<boolean> {
    const stored = this.#passwordHash();
    if (!stored || typeof password !== "string" || password.length > 1000) return false;
    const [salt, hash] = stored.split(":");
    const actual = await scryptAsync(password, Buffer.from(salt!, "hex"), 32);
    return timingSafeEqual(actual, Buffer.from(hash!, "hex"));
  }

  /** Change the password and sign out all browsers. */
  async changePassword(password: unknown): Promise<void> {
    this.#savePassword(await hashPassword(password));
    this.#db.exec("DELETE FROM sessions");
  }

  #savePassword(hash: string): void {
    this.#db.prepare("INSERT OR REPLACE INTO settings (key, value) VALUES (?, ?)").run(PASSWORD_KEY, hash);
  }

  newSession(): { token: string; maxAgeSeconds: number } {
    const token = newToken();
    this.#db.prepare("DELETE FROM sessions WHERE expires_at < ?").run(Date.now());
    this.#db.prepare("INSERT INTO sessions VALUES (?, ?)").run(sha256(token), Date.now() + SESSION_MS);
    return { token, maxAgeSeconds: SESSION_MS / 1000 };
  }

  sessionValid(token: string | undefined): boolean {
    if (!token) return false;
    const row = this.#db.prepare("SELECT 1 FROM sessions WHERE token_hash = ? AND expires_at > ?");
    return row.get(sha256(token), Date.now()) !== undefined;
  }

  endSession(token: string | undefined): void {
    if (token) this.#db.prepare("DELETE FROM sessions WHERE token_hash = ?").run(sha256(token));
  }
}

/** Remove the password, so the setup starts again. */
export function forgetPassword(db: DatabaseSync): void {
  db.prepare("DELETE FROM settings WHERE key = ?").run(PASSWORD_KEY);
  db.exec("DELETE FROM sessions");
}

async function hashPassword(password: unknown): Promise<string> {
  if (typeof password !== "string" || password.length < 10 || password.length > 1000) {
    throw new HttpError(400, "The password must be at least 10 characters.");
  }
  const salt = randomBytes(16);
  return `${salt.toString("hex")}:${(await scryptAsync(password, salt, 32)).toString("hex")}`;
}
