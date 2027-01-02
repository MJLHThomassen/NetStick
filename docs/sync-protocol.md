# Sync protocol

This is how a stick syncs its files with the server. The stick sends all requests, over HTTP or HTTPS. See `server/tools/sim-stick.ts` for an example.

After pairing, send `Authorization: Bearer <token>` with every request. If you get a `401`, the stick was removed or the token was replaced. Stop syncing, keep the files and ask the user to pair again.

Errors look like this: `{"error": "Message for the user"}`.

## 1. Pair: `POST /api/device/pair`

The dashboard shows a pairing code that is valid for 15 minutes and works once. The user enters the server address and the code on the stick.

### Find the server

The user can leave out `http://` and `https://`. Then try `https://` first, and after that `http://`.

With an `http://` address, use exactly that address. Nothing is encrypted then. If the server answers with a redirect, tell the user to enter an `https://` address.

With an `https://` address:

- The certificate is from a known provider: use it like a browser does.
- It isn't: ask for the server's own certificate with `GET /api/device/certificate`, without checking the certificate of the connection. Then only accept the certificate in the answer. Don't send anything secret before that.

```json
{"certificate": "-----BEGIN CERTIFICATE-----..."}
```

The name in this certificate is always `NetStick`, because the server doesn't know its own address. You get a `404` if the server has no certificate of its own, or if it is behind a reverse proxy.

### Get the server together with the firmware

The dashboard can put the server on a new stick when it flashes the firmware over USB. It writes this as JSON in the partition `server`, at `0xb000`. The rest of that partition stays `0xff`.

```json
{"server": "https://192.168.1.10:7843", "certificate": "-----BEGIN CERTIFICATE-----...", "code": "ABCDEFGHJKMNPQRSTUVWXYZ2", "name": "Sewing room", "wifiName": "Home", "wifiPassword": "..."}
```

`wifiName` is empty if the user wants to choose the Wi-Fi on the setup page. The dashboard adds the Wi-Fi itself, so the password never goes to the server.

The stick moves this to its settings if it isn't paired yet, and erases the partition. It pairs when it has Wi-Fi. If there is a `certificate`, it only accepts that one. This code stays valid until it is used, replaced, or until the user removes the stick in the dashboard.

### Prove that you know the code

Never send the code. Both sides prove that they know it, and the proof includes the certificate. Somebody in between has another certificate, so their proof is wrong.

```json
{"nonce": "5f0c...", "proof": "9b1d...", "board": "T-Dongle-S3", "firmware": "1.0.0"}
```

- `nonce` is 16 random bytes as 32 hex letters. Make a new one for every try.
- The key is PBKDF2 with HMAC-SHA256, 10000 rounds and 32 bytes. The password is the SHA-256 of the code in hex letters, and the salt is the `nonce` as text. Before you hash the code, make it uppercase and only keep letters and numbers.
- `proof` is the HMAC-SHA256 with that key, in hex letters, of this text: `netstick-stick\n<certificate hash>\n`.
- The certificate hash is the SHA-256 of the text in `certificate`, in hex letters. Leave it empty if you don't use the server's own certificate, so also with `http://`.

The answer is `{"token": "...", "name": "Sewing room", "proof": "c04a..."}`. This proof is made with the text `netstick-server\n<certificate hash>\n<token>`. Check it, and only store the token if it is right.

You get a `403` if the code is wrong or expired, or if the certificate is not from this server. After too many wrong codes you get a `429`. In that case, wait 15 minutes. With a status of 500 or higher the code is still valid, so try again.

The mock stick does the same, but it can't use the server's own certificate.

### Disconnect: `POST /api/device/disconnect`

Send `{}` when the user disconnects the stick on the stick itself. The answer is `204`, and the token stops working. Don't wait for the answer: if the server can't be reached, disconnect anyway. The dashboard then only shows that the stick is offline.

The dashboard shows the stick as "Disconnected" and keeps its choice of files. The user can pair it again with a new code.

## 2. Get the file list: `GET /api/device/manifest`

The list has one JSON object per line, so a stick with little memory can read it line by line:

```json
{"netstick":1,"revision":"5f0c...","files":2,"pollSeconds":30}
{"path":"Flowers/rose.pes","size":48211,"sha256":"9b1d...","changed":1767225600}
{"path":"notes.txt","size":27,"sha256":"c04a...","changed":1767312000}
```

- `files` is the number of lines that follow. If you receive fewer lines, ignore the whole list. Otherwise you would delete files that are still assigned.
- `path` uses `/`, has at most 3 folders and 95 bytes, and is a valid FAT name. No two paths differ only in capitals.
- A path never starts with `netstick.`, in any mix of capitals. The stick can use those names at the top of the drive for its own files.
- `changed` is when the contents of the file last changed, in whole seconds since 1970 (UTC).
- Send the `ETag` back as `If-None-Match`. You get a `304` if nothing changed. Only save the `ETag` when the sync is complete.
- Sync again after `pollSeconds`.

## 3. Update the files

First tell the server how much you are going to download, with `POST /api/device/progress`:

```json
{"files": 12, "bytes": 523000, "totalBytes": 31000000, "freeBytes": 29000000}
```

Only count what you are going to download, so not the files that are blocked by the user's own files. The server uses this to show the progress on the dashboard. It counts the downloads itself, so you don't have to send anything else. `totalBytes` and `freeBytes` are the size of the drive and the free space on it. Skip this request if there is nothing to download. The response is `204`. If it fails, continue with the sync.

Then update the drive:

1. Delete synced files that are not in the list anymore. **Never delete the user's own files.** Keep a list of the files you synced to know the difference.
2. Download new and changed files with `GET /api/device/files/<sha256>`. Use `Range: bytes=<start>-` to resume a download.
3. Download to a temporary file. Check the size and SHA-256, give it the date from `changed`, then rename it.

If the user already has a different file with the same name, don't overwrite it. Report an error.

The user can also change a synced file on the machine. Before you replace or delete it, check its SHA-256. If it is different, keep the user's version under a new name.

## 4. Report: `POST /api/device/status`

```json
{"revision": "5f0c...", "totalBytes": 31000000, "freeBytes": 29000000, "error": null, "firmware": "1.0.0"}
```

Send this after every sync. It also ends the progress on the dashboard. Send the `revision` when the sync is complete. If it failed, send `"revision": null` and an `error` message to show on the dashboard. The response is `204`.

## 5. Send the user's own files: `POST /api/device/own-files`

The dashboard also shows the files on the stick that NetStick didn't put there. Send them as `application/x-ndjson`, with one JSON object per line. The last line has the number of files:

```json
{"path":"Flowers/old rose.pes","size":48211}
{"path":"notes.txt","size":27}
{"files":2,"more":0}
```

- Leave out files that you synced, your own files (`netstick.*`), names that start with a dot, and hidden or system files and folders. Ignore capitals when you compare paths.
- Send at most 2000 files and 1 MB. Put the number of files you left out in `more`.
- If there are no files, only send the last line.
- Send the list after starting, after pairing, and after each sync if it changed. Also send it if the sync failed.

The response is `204`. If the list is incomplete or the connection is lost, the server keeps the old list. You get a `400` for an incomplete list.

## 6. Send the settings of the stick: `POST /api/device/settings`

People can change these settings on the dashboard too:

```json
{"name": "Sewing room", "ip": "192.168.1.23", "hostname": "netstick-1a2b", "screen": {"turn": 90, "seconds": 5, "hidden": ["file"]}, "firmware": {"board": "t_dongle_s3", "version": "0.8.0"}}
```

- Send this after starting, after pairing, after a change, and when the IP address changes.
- `name` is the name that the stick has now. If the dashboard has another name, the server sends it as a task.
- `hostname` is without `.local`.
- `port` is optional. The mock stick sends it, because its page is not on port 80.
- `screen` is `null` if the stick has no screen. `turn` is 0, 90, 180 or 270. `seconds` is 3 to 60. The pages for `hidden` are `links`, `wifi`, `server`, `space`, `file`, `open` and `name`.
- In `firmware`, `board` is the name in the release: `t_dongle_s3`, `s3_zero`, `generic` or `generic_8mb`. After an update, send this only when the new firmware checked itself.

The response is `204`.

## 7. Wait for tasks: `GET /api/device/tasks?wait=25`

Use this instead of sleeping between two syncs. The server answers right away if there is something to do:

```json
{"tasks": [
  {"id": "5f0c9b1d2a3e4f60", "type": "send-file", "path": "Flowers/old rose.pes"},
  {"id": "60a1b2c3d4e5f607", "type": "settings", "name": "Attic", "hostname": "attic", "screen": {"turn": 0, "seconds": 5, "hidden": []}},
  {"id": "71b2c3d4e5f60718", "type": "open-page", "code": "0123456789abcdef0123456789abcdef"}
]}
```

- You get at most 8 tasks. You get a task again until you answer it, so ask again after you did them.
- `settings` only has the settings that have to change. An empty `hostname` means the standard name.
- `open-page` comes when somebody opens the page of the stick from the dashboard. Keep the `code` in memory for 60 seconds. The dashboard opens `http://<stick>/#open=<code>`, and the page sends the code to `POST /api/access` on the stick. The right code gives the access key once, without a press on the button. Forget the code after 3 wrong tries.
- The page of the stick can also link to a file in the dashboard: `http://<server>/#file/<hostname>/<path>`. The path is the one on the stick, as one part made with `encodeURIComponent`.
- Otherwise you get a `204` after `wait` seconds, with a maximum of 25. You get it earlier if something changed for this stick. The server waits until nothing changed for 3 seconds, because each update disconnects the USB drive. After a `204`, get the file list.

### Answer a task: `POST /api/device/tasks/<id>`

| Task | Body |
| --- | --- |
| `send-file` | The file, as `application/octet-stream` with a `Content-Length` |
| `settings` | `{}`. Send this before you restart |
| `open-page` | `{}` |
| `install-firmware` | `{}` when the firmware is ready, see [part 9](#9-update-the-firmware) |
| It didn't work | `{"error": "Message for the user"}` |

If the file changes while you send it, answer with an error. If you lose the connection, the task stays, so you can try again. Only send files that are in the list of own files. The response is `204`, or `404` if the server doesn't need it anymore.

The server gives up if it hears nothing from the stick for 45 seconds.

## 8. Put an own file on the server: `POST /api/device/files?path=<path>`

Send the file as `application/octet-stream` with a `Content-Length`. The server puts it in the library, makes the folders, and chooses the file for this stick. At the next sync it is in the file list, with the SHA-256 of the file that you already have. Then it is a synced file.

If the stick has a folder on the dashboard, like `EMB/Embf`, and the file is not in it, the file is only added to the library.

| Status | Meaning |
| --- | --- |
| `204` | It worked. Also if the same file was already there |
| `400` | This path can't be synced |
| `409` | There is something else with this name. With `"canReplace": true` you can ask the user, and send the file again with `&replace=1` |
| `413` | The file is too large |
| `507` | The server is full |

## 9. Update the firmware

The server looks for a new release on GitHub, every 2 minutes while the dashboard is open. After a click on **Update**, the stick gets this task:

```json
{"id": "82c3d4e5f6071829", "type": "install-firmware", "version": "0.8.0", "size": 1390000, "sha256": "...", "signature": "..."}
```

1. Download the firmware from [GitHub](#releases). Send `POST /api/device/tasks/<id>/progress` with `{"bytesDone": 123456}` about every 5 seconds, so the dashboard can show the progress. The answer is `204`. A `404` means that somebody cancelled the update.
2. Check the size, SHA-256 and signature. Refuse a version that is older than the one on the stick.
3. Answer the task with `{}`. The dashboard shows that the stick waits for the machine. Save the task id, so you can go on after a restart.
4. Wait until the machine hasn't used the drive for 1 minute. Then send `POST /api/device/tasks/<id>/start`. After a `204`, restart with the new firmware. After a `404`, somebody cancelled the update.
5. When the new firmware checked itself, send the settings with the new version. Then the update is done.

If something goes wrong, also after the restart, answer the same task with `{"error": "Message for the user"}`. If the settings arrive with the old version after `/start`, the update failed too. After 5 minutes without an answer, the dashboard says that the stick didn't come back. The server never tries a failed update again by itself.

### Start the update on the stick

The stick can also look for new firmware on GitHub itself, and install it. The server has nothing to do with that, so it also works without a server. The dashboard shows the new version when the stick sends its settings.

### Releases

A release has the tag `firmware-v0.8.0`. The text of the release is the list of changes. It has these files:

- `netstick-<board>.bin` to install with the cable.
- `netstick-<board>-update.bin` to update over Wi-Fi. This is only the app.
- `firmware.json` with the files for updates, and what is new in each version, newest first. A board can be missing.

The files are at `https://github.com/MJLHThomassen/NetStick/releases/download/firmware-v0.8.0/<file>`. The newest `firmware.json` is at `https://github.com/MJLHThomassen/NetStick/releases/latest/download/firmware.json`.

```json
{"version": "0.8.0", "boards": {"t_dongle_s3": {"file": "netstick-t_dongle_s3-update.bin", "size": 1390000, "sha256": "...", "signature": "..."}}, "notes": [{"version": "0.8.0", "text": "- What is new"}]}
```

The signature is ECDSA with P-256 and SHA-256, as 64 bytes (r and s) in base64. The signed text has these lines, each with `\n` at the end:

```
netstick-firmware
t_dongle_s3
0.8.0
1390000
<sha256 in lowercase hex>
```
