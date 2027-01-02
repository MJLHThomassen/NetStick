import { appendFileSync } from "node:fs";
import type { DatabaseSync } from "node:sqlite";
import type { LogLevel, LogLine, LogPart } from "./types.ts";

const KEEP_MS = 30 * 24 * 60 * 60 * 1000;
const MAX_LINES = 10_000;

export interface LogFilter {
  levels: LogLevel[];
  /** Only lines from this time or later, in milliseconds since 1970. */
  from: number;
  /** Only lines from this time or earlier. */
  to: number;
  /** Only lines with this text. */
  search: string;
  sortBy: "time" | "level";
  /** True for oldest first, or for info first. */
  ascending: boolean;
  limit: number;
}

/**
 * Write a time as text.
 * @param zone For example "Europe/Amsterdam". Without it, this is the time zone of the server
 * @returns For example "2027-01-02 11:03:12"
 */
export const timeText = (at: number, zone?: string): string => new Date(at).toLocaleString("sv-SE", { timeZone: zone });

/**
 * Write a log line as text, for the output of the server and for the download.
 * @returns For example "2027-01-02 11:03:12 warning Sticks: Sewing room is offline"
 */
export function textOf({ at, level, part, text, details }: Omit<LogLine, "id">, zone?: string): string {
  const time = timeText(at, zone);
  return `${time} ${level.padEnd(7)} ${part}: ${text}${details ? `\n${details}` : ""}`;
}

/** What happened on the server. Never put a password, code, token or key in here. */
export class Log {
  #db: DatabaseSync;
  #print: (line: Omit<LogLine, "id">) => void;
  #listeners = new Set<(line: LogLine) => void>();

  constructor(db: DatabaseSync, print: (line: Omit<LogLine, "id">) => void = () => {}) {
    this.#db = db;
    this.#print = print;
  }

  #add(level: LogLevel, part: LogPart, text: string, details: string | null = null): void {
    const at = Date.now();
    this.#print({ at, level, part, text, details });
    try {
      const insert = this.#db.prepare("INSERT INTO logs (at, level, part, text, details) VALUES (?, ?, ?, ?, ?)");
      const id = Number(insert.run(at, level, part, text, details).lastInsertRowid);
      for (const listener of this.#listeners) listener({ id, at, level, part, text, details });
    } catch (error) {
      // A full disk must not break the work that we log.
      this.#print({ at, level: "error", part: "Server", text: `Can't save the log: ${(error as Error).message}`, details: null });
    }
  }

  /**
   * Get every new line from now on.
   * @returns A function that stops this
   */
  listen(listener: (line: LogLine) => void): () => void {
    this.#listeners.add(listener);
    return () => void this.#listeners.delete(listener);
  }

  info(part: LogPart, text: string): void {
    this.#add("info", part, text);
  }

  warning(part: LogPart, text: string): void {
    this.#add("warning", part, text);
  }

  /** Log a mistake in the server itself, with the place in the code. */
  error(part: LogPart, error: Error): void {
    this.#add("error", part, error.message, error.stack ?? null);
  }

  /** Log a line that Fastify writes itself. It is JSON, and level 50 and higher is an error. */
  write(json: string): void {
    const { level, msg, err } = JSON.parse(json);
    this.#add(level >= 50 ? "error" : "warning", "Server", msg || err?.message || "Unknown problem", err?.stack ?? null);
  }

  /**
   * Log the warnings and crashes of Node.js. Node.js writes them to the output itself.
   * @returns A function that stops this
   */
  watchProcess(): () => void {
    const onWarning = (warning: Error) => {
      if (warning.name !== "ExperimentalWarning") this.warning("Server", `${warning.name}: ${warning.message}`);
    };
    const onCrash = (error: unknown) => this.error("Server", error instanceof Error ? error : new Error(String(error)));
    process.on("warning", onWarning);
    process.on("uncaughtExceptionMonitor", onCrash);
    return () => {
      process.off("warning", onWarning);
      process.off("uncaughtExceptionMonitor", onCrash);
    };
  }

  /** Log something about a stick. The line starts with its name. */
  stick(id: number, text: string, level: "info" | "warning" = "info"): void {
    const row = this.#db.prepare("SELECT name FROM sticks WHERE id = ?").get(id);
    this.#add(level, "Sticks", `${row?.name ?? "A removed stick"}: ${text}`);
  }

  /** @returns The id of the newest line, or 0 if there are none */
  newestId(): number {
    return Number(this.#db.prepare("SELECT max(id) AS id FROM logs").get()!.id ?? 0);
  }

  /**
   * Get the first lines that fit a filter.
   * @returns The lines in the chosen order, and if there are more
   */
  list({ levels, from, to, search, sortBy, ascending, limit }: LogFilter): { lines: LogLine[]; hasMore: boolean } {
    const direction = ascending ? "ASC" : "DESC";
    // The clock of a computer can be set back, so the newest id doesn't always have the newest time.
    const order =
      sortBy === "level"
        ? `CASE level WHEN 'error' THEN 2 WHEN 'warning' THEN 1 ELSE 0 END ${direction}, at DESC, id DESC`
        : `at ${direction}, id ${direction}`;
    const lines = this.#db
      .prepare(
        `SELECT id, at, level, part, text, details FROM logs
         WHERE level IN (SELECT value FROM json_each(?)) AND at BETWEEN ? AND ? AND instr(lower(part || ': ' || text), lower(?)) > 0
         ORDER BY ${order} LIMIT ?`,
      )
      .all(JSON.stringify(levels), from, to, search, limit + 1) as unknown as LogLine[];
    return { lines: lines.slice(0, limit), hasMore: lines.length > limit };
  }

  /**
   * Get the whole log as text, with the times in a time zone.
   * @returns One line for each event, oldest first
   */
  text(zone?: string): string {
    const lines = this.#db.prepare("SELECT at, level, part, text, details FROM logs ORDER BY at, id").all() as unknown as LogLine[];
    return lines.map((line) => `${textOf(line, zone)}\n`).join("");
  }

  /** Delete old lines. */
  clean(): void {
    this.#db.prepare("DELETE FROM logs WHERE at < ? OR id <= (SELECT max(id) FROM logs) - ?").run(Date.now() - KEEP_MS, MAX_LINES);
  }
}

/** Write the log to the output, or only the problems to a file. */
export function printTo(file: string | undefined): (line: Omit<LogLine, "id">) => void {
  return (line) => {
    if (!file) console.log(textOf(line));
    else if (line.level !== "info") appendFileSync(file, `${textOf(line)}\n`);
  };
}
