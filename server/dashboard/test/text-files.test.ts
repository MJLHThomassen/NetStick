import assert from "node:assert/strict";
import { test } from "node:test";
import { readText, writeText } from "../src/lib/text-files.ts";

const bytes = (...numbers: number[]) => new Uint8Array(numbers);
const utf8 = (text: string) => new TextEncoder().encode(text);

test("find out if a file is text", () => {
  const textFrom = (contents: Uint8Array, isCut = false) => readText(contents, isCut)?.text;
  assert.equal(textFrom(utf8("<b>hé</b>")), "<b>hé</b>");
  assert.equal(textFrom(utf8("abé").slice(0, 3), true), "ab", "the last letter is cut in half");
  assert.equal(textFrom(bytes(0xff, 0xfe, 0x68, 0, 0x69, 0)), "hi");
  assert.equal(textFrom(bytes(99, 97, 102, 0xe9)), "café");
  assert.equal(textFrom(bytes(80, 75, 3, 4, 0, 0)), undefined);
  assert.equal(textFrom(bytes(0xff, 1, 2, 3)), undefined);
});

test("keep the encoding and line endings of an edited file", () => {
  /** Edit a file like the text editor does: it only has "\\n" as line ending. */
  const edit = (contents: Uint8Array, change = (text: string) => text) => {
    const { text, format } = readText(contents, false)!;
    return writeText(change(text.replace(/\r\n?/g, "\n")), format);
  };
  for (const contents of [
    utf8("one\r\ntwo\r\n"), utf8("one\ntwo"), utf8("one\rtwo"), utf8("\ufeffhé\r\n"), utf8(""),
    bytes(0xff, 0xfe, 0x68, 0, 13, 0, 10, 0), bytes(0xfe, 0xff, 0, 0x68, 0, 10), bytes(99, 0xe9, 0x80, 13, 10),
  ]) assert.deepEqual(edit(contents), contents);
  assert.deepEqual(edit(utf8("one\r\n"), (text) => `${text}two\n`), utf8("one\r\ntwo\r\n"));
  assert.deepEqual(edit(bytes(0xe9), (text) => `${text}€`), bytes(0xe9, 0x80));
  assert.deepEqual(edit(bytes(0xe9), (text) => `${text}Ω`), utf8("éΩ"), "the old encoding doesn't have this letter");
});
