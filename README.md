# NetStick

A USB stick over Wi-Fi. Self-hosted server and ESP32-S3 firmware for embroidery machines and anything else that reads a USB drive.

Upload files to your server and choose which sticks they go to. The sticks download their files over Wi-Fi, and your machine sees a normal USB drive.

New to this? The [guide](docs/guide.md) explains every step, from installing the server to using a stick on your machine.

## Status

| Part | State |
| --- | --- |
| Server and dashboard | Works |
| [Stick firmware](firmware/README.md) (ESP32-S3) | Works on the LilyGO T-Dongle-S3, other boards are not tested yet |

See [firmware](firmware/README.md) to put it on a board. You can also try the server with a [simulated stick](#simulated-stick).

## Features

- Upload any type of file and organise them in folders.
- See previews of embroidery files (PES, PEC, JEF, DST, EXP) with the size, stitch count and thread colours. Play how a design is sewn. You can also open pictures, text, web pages, audio, video and PDF files.
- Edit text files in the browser.
- Show your files as a list, icons or large pictures.
- See how much storage space the server has left.
- Use several sticks. Choose the files and folders for each stick, or mirror the whole server to it and leave out what you don't need.
- See how far a stick is with syncing.
- Drag files and folders to move them.
- Undo a delete. Deleted files are kept for 30 days in "Recently deleted".
- Changes to your files are synced to the sticks automatically.
- See which other files are on a stick, open them, and put them on the server with one click.
- Change the name, address and screen of a stick from the dashboard.
- Open the page of a stick from the dashboard, without pressing the button on the stick.
- Update the firmware of a stick over Wi-Fi with one click, or flash it via USB from the dashboard.
- Run the server at home or in the cloud. The sticks connect to the server, so you don't need to open ports on your router for them.

## Install

You need Docker with Compose.

### With Portainer

1. Choose **Stacks**, then **Add stack**, and name it `netstick`.
2. Choose **Repository** and enter `https://github.com/MJLHThomassen/NetStick`. Leave the compose path at `docker-compose.yml`. The reference is `refs/heads/main`.
3. Choose **Deploy the stack**. The first time takes a few minutes to build.
4. Open `http://<your server>:8080`.
5. Enter the setup code from the container **Logs** and choose a password.

### With the command line

```sh
git clone https://github.com/MJLHThomassen/NetStick
cd NetStick
docker compose up -d --build
docker compose logs netstick    # shows the setup code
```

### Update

In Portainer, open the stack and choose **Pull and redeploy**. On the command line:

```sh
git pull
docker compose up -d
```

This builds the new version. Your files and sticks are kept.

### Settings

Set these as environment variables in Portainer, or in a `.env` file next to `docker-compose.yml`.

| Variable | Default | Meaning |
| --- | --- | --- |
| `NETSTICK_PUBLISH` | `8080` | Port on your server |
| `NETSTICK_PUBLISH_HTTPS` | `8443` | Port for https on your server. Change it if another program uses port 8443 |
| `NETSTICK_MAX_UPLOAD_MB` | `100` | Maximum upload size in MB |
| `NETSTICK_TRUST_PROXY` | `0` | Number of reverse proxies in front of NetStick |
| `NETSTICK_FIRMWARE_URL` | The releases of NetStick | Where the server looks for new stick firmware. It looks every 2 minutes while the dashboard is open, and otherwise every hour. Leave it empty to turn that off |

### Flash a stick via USB

Choose **Sticks** and **Flash via USB** in the dashboard, on a computer in Chrome, Edge or Firefox.

Browsers only allow USB on a secure page. That's why the server also has an https address, `https://<your server>:8443`. It makes the certificate itself, so your browser shows a warning the first time. Choose **Advanced** and then **Proceed** or **Continue**. You don't need this address if you already use a reverse proxy with HTTPS.

### Use it over the internet

Don't open port 8080 or 8443 to the internet. Port 8080 is not encrypted, and browsers can't check the certificate of port 8443. Use a reverse proxy with HTTPS, like Caddy, Traefik or Nginx Proxy Manager, and set `NETSTICK_TRUST_PROXY` to `1`. The proxy has to send the `X-Forwarded-For` and `X-Forwarded-Proto` headers. Check its upload limit too.

### Backup

All data is in the `netstick-data` volume. Stop the container before you copy it.

### Reset your password

Run this command and open the dashboard. You can find a new setup code in the logs. Your files and sticks are kept.

```sh
docker compose exec netstick node src/reset-password.ts
```

## File names

USB sticks use the FAT file system, which has some rules for names. You can't use `\ / : * ? " < > |`, and `Rose.pes` and `rose.pes` count as the same name. A stick has the same folders as your library. Files can be at most 3 folders deep, with a path of up to 95 bytes. The dashboard shows which files can't be synced.

## Development

You need Node.js 22.18 or later. The server runs without a build step. The dashboard is made with [Vue](https://vuejs.org) and built with [Vite](https://vite.dev). Docker does this for you.

```sh
cd server
npm install
npm run dev              # the server, data in server/data
npm run dev:dashboard    # the dashboard on http://localhost:5173, run this in a second terminal
npm test
npm run typecheck
```

To run everything from one address, use `npm run build` and `npm start`, and open http://localhost:8080.

### Mock stick

You can try NetStick without a real stick. Click **Add stick** in the dashboard, get a pairing code and open **Use a mock stick on your computer**. There you find a download and the command to start it.

A window opens with the screen of the stick, drawn by the code of the real screen. Its button works like the one on a real stick. The mock stick also has the page of a real stick, but only on the computer where it runs. To try a firmware update, add `--board=t_dongle_s3` to the command. To try a stick without a server, open its page and choose **Settings** and **Disconnect**.

To run it from the source code, use the pairing code in this command:

```sh
cd server
npm run build            # makes the screen, you only need this once
npm run sim -- http://localhost:8080 ./data/sim ABCD-EFGH
```

The files are synced to `data/sim/drive`. You only need the code the first time. Add `--no-window` to start it without the window.

### Project structure

| Path | Contents |
| --- | --- |
| `server/src` | Server code |
| `server/dashboard` | Dashboard. Add support for other file types in `src/lib/previews.ts` |
| `server/tools/sim-stick.ts` | The sync of the mock stick, also used by the tests |
| `server/tools/mock-stick` | The page and the screen of the mock stick, and the script that makes the download |
| `firmware` | Stick firmware, see [its README](firmware/README.md) |
| `docs/guide.md` | Guide for home users |
| `docs/sync-protocol.md` | Protocol between the sticks and the server |

## Licence

MIT, see [LICENSE](LICENSE). The embroidery previews come from [Embroidery Connect](https://github.com/deantonious/embroidery-connect), the text editor is [CodeMirror](https://codemirror.net), and [esptool-js](https://github.com/espressif/esptool-js) flashes the sticks, see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
