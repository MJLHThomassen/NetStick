import assert from "node:assert/strict";
import { test } from "node:test";
import type { Stick } from "../../src/types.ts";
import { byUrgency, stateOf } from "../src/lib/stick-state.ts";

const stick = (change: Partial<Stick>) =>
  ({ paired: true, online: true, upToDate: true, error: null, progress: null, lastSeenAt: Date.now(), ...change }) as Stick;
const progress = { files: 2, bytes: 10, filesDone: 1, bytesDone: 5, path: "a.pes" };

const off = stick({ online: false });
const good = stick({});
const fresh = stick({ paired: false, online: false, upToDate: false });
const waiting = stick({ upToDate: false });
const failed = stick({ upToDate: false, error: "The stick is full" });

test("describe how a stick is doing", () => {
  assert.deepEqual([off, good, fresh, waiting, failed].map((one) => stateOf(one).type), [null, "good", "new", "warn", "bad"]);
  assert.equal(stateOf(failed).help, "The stick is full");
  assert.equal(stateOf(off).text, "Offline, last seen just now");
  assert.equal(stateOf(stick({ online: false, upToDate: false })).type, "warn", "it still has to get files");
  assert.equal(stateOf(stick({ progress, error: "Old problem" })).text, "Syncing", "it is trying again");
});

test("put the sticks that need attention first", () => {
  assert.deepEqual(byUrgency([off, good, fresh, waiting, failed]), [failed, waiting, fresh, good, off]);
});
