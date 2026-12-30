import { mkdirSync } from "node:fs";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";

// Each entry upgrades the database by one version. Never edit one that has shipped: add another.
const MIGRATIONS = [
  `
  CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL) STRICT;

  CREATE TABLE sessions (
    token_hash TEXT PRIMARY KEY,
    expires_at INTEGER NOT NULL
  ) STRICT;

  CREATE TABLE folders (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    parent_id INTEGER REFERENCES folders(id) ON DELETE CASCADE,
    name TEXT NOT NULL,
    name_key TEXT NOT NULL
  ) STRICT;
  CREATE UNIQUE INDEX folder_names ON folders (ifnull(parent_id, 0), name_key);

  CREATE TABLE files (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    folder_id INTEGER REFERENCES folders(id) ON DELETE CASCADE,
    name TEXT NOT NULL,
    name_key TEXT NOT NULL,
    size INTEGER NOT NULL,
    sha256 TEXT NOT NULL,
    updated_at INTEGER NOT NULL
  ) STRICT;
  CREATE UNIQUE INDEX file_names ON files (ifnull(folder_id, 0), name_key);
  CREATE INDEX file_contents ON files (sha256);

  CREATE TABLE sticks (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    base_path TEXT NOT NULL DEFAULT '',
    token_hash TEXT UNIQUE,
    pair_code_hash TEXT UNIQUE,
    pair_expires_at INTEGER,
    board TEXT,
    firmware TEXT,
    last_seen_at INTEGER,
    synced_revision TEXT,
    synced_at INTEGER,
    total_bytes INTEGER,
    free_bytes INTEGER,
    error TEXT
  ) STRICT;

  CREATE TABLE stick_folders (
    stick_id INTEGER NOT NULL REFERENCES sticks(id) ON DELETE CASCADE,
    folder_id INTEGER NOT NULL REFERENCES folders(id) ON DELETE CASCADE,
    PRIMARY KEY (stick_id, folder_id)
  ) STRICT;

  CREATE TABLE stick_files (
    stick_id INTEGER NOT NULL REFERENCES sticks(id) ON DELETE CASCADE,
    file_id INTEGER NOT NULL REFERENCES files(id) ON DELETE CASCADE,
    PRIMARY KEY (stick_id, file_id)
  ) STRICT;
  `,
];

export function openDatabase(dataDir: string): DatabaseSync {
  mkdirSync(dataDir, { recursive: true });
  const db = new DatabaseSync(join(dataDir, "netstick.db"));
  db.exec("PRAGMA journal_mode = WAL; PRAGMA foreign_keys = ON; PRAGMA busy_timeout = 5000;");
  const { user_version: version } = db.prepare("PRAGMA user_version").get() as { user_version: number };
  if (version > MIGRATIONS.length) {
    throw new Error("This data was written by a newer NetStick. Update the server instead of going back.");
  }
  for (let v = version; v < MIGRATIONS.length; v++) {
    transaction(db, () => db.exec(`${MIGRATIONS[v]}; PRAGMA user_version = ${v + 1};`));
  }
  return db;
}

export function transaction<T>(db: DatabaseSync, work: () => T): T {
  db.exec("BEGIN IMMEDIATE");
  try {
    const result = work();
    db.exec("COMMIT");
    return result;
  } catch (error) {
    db.exec("ROLLBACK");
    throw error;
  }
}
