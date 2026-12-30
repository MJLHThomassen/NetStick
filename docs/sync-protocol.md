# Sync protocol, version 1

This is how a stick syncs its files with the server. The stick sends all requests, over HTTP or HTTPS. See `server/tools/sim-stick.ts` for an example.

After pairing, send `Authorization: Bearer <token>` with every request. If you get a `401`, the stick was removed or the token was replaced. Stop syncing, keep the files and ask the user to pair again.

Errors look like this: `{"error": "Message for the user"}`.

## 1. Pair: `POST /api/device/pair`

The dashboard shows a pairing code that is valid for 15 minutes and works once. The user enters the server address and the code on the stick.

```json
{"code": "ABCD-EFGH", "board": "T-Dongle-S3", "firmware": "1.0.0"}
```

The answer is `{"token": "...", "name": "Sewing room"}`. Store the token. You get a `403` if the code is wrong or expired, and a `429` after too many wrong codes. In that case, wait 15 minutes.

## 2. Get the file list: `GET /api/device/manifest`

The list has one JSON object per line, so a stick with little memory can read it line by line:

```json
{"netstick":1,"revision":"5f0c...","files":2,"pollSeconds":30}
{"path":"Flowers/rose.pes","size":48211,"sha256":"9b1d..."}
{"path":"notes.txt","size":27,"sha256":"c04a..."}
```

- `files` is the number of lines that follow. If you receive fewer lines, ignore the whole list. Otherwise you would delete files that are still assigned.
- `path` uses `/`, has at most 3 folders and 95 bytes, and is a valid FAT name. No two paths differ only in capitals.
- A path never starts with `netstick.`, in any mix of capitals. The stick can use those names at the top of the drive for its own files.
- Send the `ETag` back as `If-None-Match`. You get a `304` if nothing changed. Only save the `ETag` when the sync is complete.
- Sync again after `pollSeconds`.

## 3. Update the files

1. Delete synced files that are not in the list anymore. **Never delete the user's own files.** Keep a list of the files you synced to know the difference.
2. Download new and changed files with `GET /api/device/files/<sha256>`. Use `Range: bytes=<start>-` to resume a download.
3. Download to a temporary file. Check the size and SHA-256, then rename it.

If the user already has a different file with the same name, don't overwrite it. Report an error.

The user can also change a synced file on the machine. Before you replace or delete it, check its SHA-256. If it is different, keep the user's version under a new name.

## 4. Report: `POST /api/device/status`

```json
{"revision": "5f0c...", "totalBytes": 31000000, "freeBytes": 29000000, "error": null, "firmware": "1.0.0"}
```

Send the `revision` when the sync is complete. If it failed, send `"revision": null` and an `error` message to show on the dashboard. The response is `204`.
