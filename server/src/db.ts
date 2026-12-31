import { mkdirSync } from "node:fs";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";

// Until NetStick 1.0.0 there are no upgrades. If you change the tables, raise SCHEMA_VERSION. The server
// then refuses to start with a database that has other tables.
const SCHEMA_VERSION = 7;
const SCHEMA = `
  CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL) STRICT;

  CREATE TABLE sessions (
    token_hash TEXT PRIMARY KEY,
    expires_at INTEGER NOT NULL
  ) STRICT;

  CREATE TABLE trash (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    kind TEXT NOT NULL,
    item_id INTEGER NOT NULL,
    deleted_at INTEGER NOT NULL
  ) STRICT;

  CREATE TABLE folders (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    parent_id INTEGER REFERENCES folders(id) ON DELETE CASCADE,
    name TEXT NOT NULL,
    name_key TEXT NOT NULL,
    trash_id INTEGER REFERENCES trash(id) ON DELETE CASCADE
  ) STRICT;
  CREATE UNIQUE INDEX folder_names ON folders (ifnull(parent_id, 0), name_key) WHERE trash_id IS NULL;
  CREATE INDEX folder_trash ON folders (trash_id);

  CREATE TABLE files (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    folder_id INTEGER REFERENCES folders(id) ON DELETE CASCADE,
    name TEXT NOT NULL,
    name_key TEXT NOT NULL,
    size INTEGER NOT NULL,
    sha256 TEXT NOT NULL,
    updated_at INTEGER NOT NULL,
    trash_id INTEGER REFERENCES trash(id) ON DELETE CASCADE
  ) STRICT;
  CREATE UNIQUE INDEX file_names ON files (ifnull(folder_id, 0), name_key) WHERE trash_id IS NULL;
  CREATE INDEX file_contents ON files (sha256);
  CREATE INDEX file_trash ON files (trash_id);

  CREATE TABLE sticks (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    base_path TEXT NOT NULL DEFAULT '',
    root INTEGER NOT NULL DEFAULT 0,
    mirror INTEGER NOT NULL DEFAULT 0,
    root_left_out INTEGER NOT NULL DEFAULT 0,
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
    error TEXT,
    own_files TEXT,
    own_count INTEGER,
    own_at INTEGER,
    device TEXT,
    firmware_update TEXT,
    deleted_at INTEGER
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
  CREATE TABLE stick_folders_left_out (
    stick_id INTEGER NOT NULL REFERENCES sticks(id) ON DELETE CASCADE,
    folder_id INTEGER NOT NULL REFERENCES folders(id) ON DELETE CASCADE,
    PRIMARY KEY (stick_id, folder_id)
  ) STRICT;
  CREATE TABLE stick_files_left_out (
    stick_id INTEGER NOT NULL REFERENCES sticks(id) ON DELETE CASCADE,
    file_id INTEGER NOT NULL REFERENCES files(id) ON DELETE CASCADE,
    PRIMARY KEY (stick_id, file_id)
  ) STRICT;
`;

export function openDatabase(dataDir: string): DatabaseSync {
  mkdirSync(dataDir, { recursive: true });
  const db = new DatabaseSync(join(dataDir, "netstick.db"));
  db.exec("PRAGMA journal_mode = WAL; PRAGMA foreign_keys = ON; PRAGMA busy_timeout = 5000;");
  const { user_version: version } = db.prepare("PRAGMA user_version").get() as { user_version: number };
  if (version === 0) {
    transaction(db, () => db.exec(`${SCHEMA}; PRAGMA user_version = ${SCHEMA_VERSION};`));
  } else if (version !== SCHEMA_VERSION) {
    db.close();
    throw new Error("The database is from another version of NetStick. Go back to that version, or start with an empty data folder.");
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
