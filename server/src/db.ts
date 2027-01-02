import { mkdirSync } from "node:fs";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";

// Each entry upgrades the database by one version. Don't edit released entries, add a new one.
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
  `
  CREATE TABLE trash (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    kind TEXT NOT NULL,
    item_id INTEGER NOT NULL,
    deleted_at INTEGER NOT NULL
  ) STRICT;
  ALTER TABLE folders ADD COLUMN trash_id INTEGER REFERENCES trash(id) ON DELETE CASCADE;
  ALTER TABLE files ADD COLUMN trash_id INTEGER REFERENCES trash(id) ON DELETE CASCADE;
  CREATE INDEX folder_trash ON folders (trash_id);
  CREATE INDEX file_trash ON files (trash_id);
  DROP INDEX folder_names;
  DROP INDEX file_names;
  CREATE UNIQUE INDEX folder_names ON folders (ifnull(parent_id, 0), name_key) WHERE trash_id IS NULL;
  CREATE UNIQUE INDEX file_names ON files (ifnull(folder_id, 0), name_key) WHERE trash_id IS NULL;

  ALTER TABLE sticks ADD COLUMN root INTEGER NOT NULL DEFAULT 0;
  `,
  `
  ALTER TABLE sticks ADD COLUMN mirror INTEGER NOT NULL DEFAULT 0;
  ALTER TABLE sticks ADD COLUMN deleted_at INTEGER;
  `,
  `
  ALTER TABLE sticks ADD COLUMN own_files TEXT;
  ALTER TABLE sticks ADD COLUMN own_count INTEGER;
  ALTER TABLE sticks ADD COLUMN own_at INTEGER;
  `,
  `
  ALTER TABLE sticks ADD COLUMN root_left_out INTEGER NOT NULL DEFAULT 0;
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
  `,
  `
  ALTER TABLE sticks ADD COLUMN device TEXT;
  `,
  `ALTER TABLE sticks ADD COLUMN firmware_update TEXT;`,
  `
  CREATE TABLE logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    at INTEGER NOT NULL,
    level TEXT NOT NULL,
    part TEXT NOT NULL,
    text TEXT NOT NULL,
    details TEXT
  ) STRICT;
  `,
];

export function openDatabase(dataDir: string): DatabaseSync {
  mkdirSync(dataDir, { recursive: true });
  const db = new DatabaseSync(join(dataDir, "netstick.db"));
  db.exec("PRAGMA journal_mode = WAL; PRAGMA foreign_keys = ON; PRAGMA busy_timeout = 5000;");
  const { user_version: version } = db.prepare("PRAGMA user_version").get() as { user_version: number };
  if (version > MIGRATIONS.length) {
    throw new Error("The database is from a newer version of NetStick. Update the server.");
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
