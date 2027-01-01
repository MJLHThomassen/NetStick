# NetStick

A USB stick over Wi-Fi. Self-hosted server and ESP32-S3 firmware for embroidery machines and anything else that reads a USB drive.

Upload files to your server and choose which sticks they go to. The sticks download their files over Wi-Fi, and your machine sees a normal USB drive.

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

Use a computer that is on when you use your sticks. Download the newest installer from the [releases](https://github.com/MJLHThomassen/NetStick/releases?q=%22NetStick+server%22&expanded=true) and open it:

| System | File |
| --- | --- |
| Windows 10 and 11 | `NetStick-Windows.exe` |
| Mac with macOS 13.5 or later | `NetStick-Mac.pkg` |
| Ubuntu, Debian and Linux Mint | `netstick-linux-amd64.deb` |
| Raspberry Pi OS (64-bit) | `netstick-linux-arm64.deb` |

After that, the dashboard opens in your browser and you choose a password. On Linux, open NetStick from your apps. NetStick starts together with the computer. In Windows, click the icon next to the clock to open NetStick. Right-click it to stop or start the server. **Quit** stops the server and removes the icon. Open NetStick from the Start menu to start both again.

The installers are not signed, so your system warns you the first time:

- **Windows:** click **More info** and then **Run anyway**. If Smart App Control is on, Windows blocks the installer completely.
- **Mac:** close the message, open **System Settings**, **Privacy & Security** and click **Open Anyway**.

On a Linux computer without a screen:

```sh
sudo apt install ./netstick-linux-arm64.deb
netstick    # shows the address to open
```

To update, run the newest installer. Your files, sticks and password stay.

To remove NetStick, use the list of apps in Windows, **Remove NetStick** in your apps on a Mac, or `sudo apt remove netstick` on Linux. Your files stay, unless you choose to delete them. On Linux, `sudo apt purge netstick` deletes them too.

### Choose the folder for your files

Open **Account** and **Settings** in the dashboard, or **Settings** in the menu of the Windows icon, and click **Change folder**. NetStick makes a folder `NetStick` in the folder you choose and moves your files, sticks and password to it.

NetStick runs in the background with its own account, so it can't use a folder that only you can open, like your Documents. A network drive doesn't work either. On Linux, give NetStick access to the folder first:

```sh
sudo mkdir /mnt/disk/designs
sudo chown netstick /mnt/disk/designs
```

## Install with Docker Compose

For a NAS, a cloud server or another Linux system. You need Docker with Compose.

```sh
git clone https://github.com/MJLHThomassen/NetStick
cd NetStick
docker compose up -d --build
docker compose logs netstick    # shows the setup code
```

Open `http://<your server>:7842`, enter the setup code and choose a password.

### Update

```sh
git pull
docker compose up -d --build
```

This builds the new version. Your files and sticks are kept.

### Settings

Set these in a `.env` file next to `docker-compose.yml`.

| Variable | Default | Meaning |
| --- | --- | --- |
| `NETSTICK_PUBLISH` | `7842` | Port on your server |
| `NETSTICK_PUBLISH_HTTPS` | `7843` | Port for https on your server. Change it if another program uses port 7843 |
| `NETSTICK_FOLDER` | A Docker volume | Folder on your server for your files, like `/srv/netstick` |
| `NETSTICK_MAX_UPLOAD_MB` | `100` | Maximum upload size in MB |
| `NETSTICK_TRUST_PROXY` | `0` | Number of reverse proxies in front of NetStick |
| `NETSTICK_FIRMWARE_URL` | The releases of NetStick | Where the server looks for new stick firmware. It looks every 2 minutes while the dashboard is open, and otherwise every hour. Leave it empty to turn that off |

### Use your own folder

The server in the container runs as user 1000, so that user needs access to the folder:

```sh
sudo mkdir -p /srv/netstick
sudo chown 1000:1000 /srv/netstick
```

Do you already have files in NetStick? They don't move by themselves. Copy them before you set `NETSTICK_FOLDER`:

```sh
docker compose stop
sudo docker compose cp netstick:/data/. /srv/netstick
sudo chown -R 1000:1000 /srv/netstick
```

Then set `NETSTICK_FOLDER=/srv/netstick` in `.env` and run `docker compose up -d --build`. The dashboard shows the folder in **Settings**.

## Use it

### Flash a stick via USB

Choose **Sticks** and **Flash via USB** in the dashboard, on a computer in Chrome, Edge or Firefox.

Browsers only allow USB on a secure page. That's why the server also has an https address, `https://<your server>:7843`. It makes the certificate itself, so your browser shows a warning the first time. Choose **Advanced** and then **Proceed** or **Continue**. You don't need this address if you already use a reverse proxy with HTTPS.

Sticks get this certificate when you pair them on the http address. After that they only connect to your server, and the connection is encrypted.

### Use it over the internet

Don't open port 7842 or 7843 to the internet. Port 7842 is not encrypted, and browsers can't check the certificate of port 7843. Use a reverse proxy with HTTPS, like Caddy, Traefik or Nginx Proxy Manager, and set `NETSTICK_TRUST_PROXY` to `1`. The proxy has to send the `X-Forwarded-For` and `X-Forwarded-Proto` headers. Check its upload limit too.

### Backup

Stop NetStick before you copy its data. The data is in:

- Windows: `C:\ProgramData\NetStick`
- Mac: `/Library/Application Support/NetStick`
- Linux: `/var/lib/netstick`
- Docker: the `netstick-data` volume, or the folder in `NETSTICK_FOLDER`

If you chose another folder in the dashboard, copy that one too.

### Reset your password

Your files and sticks are kept. If the dashboard asks for a setup code after this, open NetStick from your apps once more, and it fills in the code.

If you chose another folder for your files, use that folder for `NETSTICK_DATA` in the commands below.

With Docker, run this command and open the dashboard. You can find a new setup code in the logs.

```sh
docker compose exec netstick node src/reset-password.ts
```

On Linux, run this command and open NetStick again:

```sh
sudo -u netstick NETSTICK_DATA=/var/lib/netstick/data /usr/lib/netstick/node /usr/lib/netstick/server/src/reset-password.ts
```

On a Mac, run this command in Terminal and open NetStick again:

```sh
sudo -u daemon NETSTICK_DATA="/Library/Application Support/NetStick/data" /Library/NetStick/node /Library/NetStick/server/src/reset-password.ts
```

On Windows, open PowerShell as administrator, run these commands and open NetStick again:

```powershell
$env:NETSTICK_DATA = "$env:ProgramData\NetStick\data"
& "$env:ProgramFiles\NetStick\node.exe" "$env:ProgramFiles\NetStick\server\src\reset-password.ts"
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

To run everything from one address, use `npm run build` and `npm start`, and open http://localhost:7842.

### Mock stick

You can try NetStick without a real stick. Click **Add stick** in the dashboard, get a pairing code and open **Use a mock stick on your computer**. There you find a download and the command to start it.

A window opens with the screen of the stick, drawn by the code of the real screen. Its button works like the one on a real stick. The mock stick also has the page of a real stick, but only on the computer where it runs. To try a firmware update, add `--board=t_dongle_s3` to the command. To try a stick without a server, open its page and choose **Settings** and **Disconnect**.

To run it from the source code, use the pairing code in this command:

```sh
cd server
npm run build            # makes the screen, you only need this once
npm run sim -- http://localhost:7842 ./data/sim ABCD-EFGH
```

The files are synced to `data/sim/drive`. You only need the code the first time. Add `--no-window` to start it without the window.

### Project structure

| Path | Contents |
| --- | --- |
| `server/src` | Server code |
| `server/dashboard` | Dashboard. Add support for other file types in `src/lib/previews.ts` |
| `server/tools/sim-stick.ts` | The sync of the mock stick, also used by the tests |
| `server/installer` | The installers for Windows, Mac and Linux |
| `server/tools/mock-stick` | The page and the screen of the mock stick, and the script that makes the download |
| `firmware` | Stick firmware, see [its README](firmware/README.md) |
| `docs/sync-protocol.md` | Protocol between the sticks and the server |

## Licence

MIT, see [LICENSE](LICENSE). The embroidery previews come from [Embroidery Connect](https://github.com/deantonious/embroidery-connect), the text editor is [CodeMirror](https://codemirror.net), and [esptool-js](https://github.com/espressif/esptool-js) flashes the sticks, see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
