# Sync protocol, version 1

How a stick keeps its files in step with the server. The stick starts every request, over HTTP or HTTPS. `server/tools/sim-stick.ts` is a complete example.

After pairing, every request carries `Authorization: Bearer <token>`. A `401` means the stick was removed or paired again elsewhere: stop syncing, keep the files, and ask to be paired.

Errors have the form `{"error": "a sentence for a person"}`.

## 1. Pair: `POST /api/device/pair`

The dashboard shows a code that works once, for 15 minutes. The person enters the server's address and the code on the stick.

```json
{"code": "ABCD-EFGH", "board": "T-Dongle-S3", "firmware": "1.0.0"}
```

The answer is `{"token": "...", "name": "Sewing room"}`. Store the token. `403` means a wrong or expired code, `429` too many wrong codes from this address (wait 15 minutes).

## 2. Get the file list: `GET /api/device/manifest`

One JSON object per line, so a stick with little memory can read it line by line:

```json
{"netstick":1,"revision":"5f0c...","files":2,"pollSeconds":30}
{"path":"Flowers/rose.pes","size":48211,"sha256":"9b1d..."}
{"path":"notes.txt","size":27,"sha256":"c04a..."}
```

- `files` is the number of lines that follow. If fewer arrive, the answer was cut off: ignore all of it. Otherwise missing files would look unassigned and be deleted.
- `path` uses `/`, has at most 3 folders and 95 bytes, and is a valid FAT name. No two paths differ only in capitals.
- Send the `ETag` back as `If-None-Match`. `304` means nothing changed. Only keep an `ETag` after a sync that finished.
- Ask again after `pollSeconds`.

## 3. Make the drive match

1. Delete files that sync put there and that are no longer listed. **Never touch a file that sync didn't put there**, so keep a list of the ones it did.
2. Download what is new or has another `sha256`: `GET /api/device/files/<sha256>`. `Range: bytes=<start>-` continues a broken download.
3. Check the size and SHA-256 before the file takes its real name.

If a file that sync didn't put there is in the way, leave it and report an error, unless its contents are already the same.

## 4. Report: `POST /api/device/status`

```json
{"revision": "5f0c...", "totalBytes": 31000000, "freeBytes": 29000000, "error": null, "firmware": "1.0.0"}
```

Send `revision` only when the drive fully matches that list. When something went wrong, send `"revision": null` and an `error` sentence, which the dashboard shows. The answer is `204`.
