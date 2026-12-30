# NetStick

A USB stick over Wi-Fi. Self-hosted server and ESP32-S3 firmware for embroidery machines and anything else that reads a USB drive.

You put files in a library on your server and choose which sticks get them. Each stick copies its files to its own storage, and the machine sees an ordinary USB drive.

## Status

| Part | State |
| --- | --- |
| Server and dashboard | Works, tested with a simulated stick |
| Stick firmware (ESP32-S3) | Not started yet |

Until the firmware exists, you can try everything with the [simulated stick](#try-it-without-a-stick).

## What the server does

- **File library** with folders, for any type of file. Embroidery designs (PES, PEC, JEF, DST, EXP) show a preview, size, stitch count and thread colours. Pictures and text files have previews too.
- **Several sticks**, each with its own files. Give a folder to one stick, or share it between several.
- **Follows changes.** Add, replace, rename or delete a file and every stick that has it follows.
- **Works at home or in the cloud.** Sticks always connect to the server, never the other way round, so a stick behind a home router works with a server on the internet.

## Install

You need Docker with Compose.

### With Portainer

1. Choose **Stacks**, then **Add stack**, and name it `netstick`.
2. Choose **Repository** and enter `https://github.com/MJLHThomassen/NetStick`. Leave the compose path at `docker-compose.yml`. The reference is `refs/heads/main`.
3. Choose **Deploy the stack**. The first time takes a few minutes, because it builds the image.
4. Open `http://<your server>:8080`.
5. Enter the setup code and choose a password. The code is in the container's **Logs**.

### With the command line

```sh
git clone https://github.com/MJLHThomassen/NetStick
cd NetStick
docker compose up -d --build
docker compose logs netstick    # shows the setup code
```

### Settings

Set these as environment variables of the stack, or in a `.env` file next to `docker-compose.yml`.

| Variable | Default | Meaning |
| --- | --- | --- |
| `NETSTICK_PUBLISH` | `8080` | Port on your server |
| `NETSTICK_MAX_UPLOAD_MB` | `100` | Largest file you can upload |
| `NETSTICK_TRUST_PROXY` | `0` | Number of reverse proxies in front of NetStick |

### On the internet

Don't open port 8080 to the internet directly: your password and files would travel unencrypted. Put a reverse proxy with HTTPS in front, such as Caddy, Traefik or Nginx Proxy Manager, and set `NETSTICK_TRUST_PROXY` to `1`. The proxy must pass on the `X-Forwarded-For` and `X-Forwarded-Proto` headers and allow uploads as large as `NETSTICK_MAX_UPLOAD_MB`.

### Backup and lost password

Everything is in the `netstick-data` volume. Stop the container before you copy it.

If you lose the password, run this and look in the log for a new setup code after you open the dashboard. Your files and sticks stay.

```sh
docker compose exec netstick node src/reset-password.ts
```

## Limits of a stick

Names follow the rules of a FAT drive, the file system that USB sticks use: no `\ / : * ? " < > |`, and capitals don't make a name different. A path on a stick has at most 3 folders and 95 bytes. The dashboard shows which files don't fit.

## Development

The server needs Node.js 22.18 or later. It runs its TypeScript directly, so there is no build step.

```sh
cd server
npm install
npm run dev          # http://localhost:8080, data in server/data
npm test
npm run typecheck
```

### Try it without a stick

Choose **Add stick** in the dashboard, then use the code it shows:

```sh
cd server
npm run sim -- http://localhost:8080 ./data/sim ABCD-EFGH
```

The files appear in `data/sim/drive`. Leave out the code the next time you start it.

### Where things are

| Path | What it is |
| --- | --- |
| `server/src` | The server: `app.ts` has the routes, `library.ts` the files, `sticks.ts` what goes on each stick |
| `server/public` | The dashboard. `previews.js` is where support for other file types goes |
| `server/tools/sim-stick.ts` | The simulated stick |
| `docs/sync-protocol.md` | How a stick and the server talk to each other |

## Licence

MIT, see [LICENSE](LICENSE). The embroidery previews come from [Embroidery Connect](https://github.com/deantonious/embroidery-connect), see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
