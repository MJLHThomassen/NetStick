# NetStick manual

Everything NetStick can do. Is this your first time? Start with the [guide](guide.md). To install the server, see the [README](../README.md#install).

- [The server](#the-server): updates, data storage, Docker, internet, backup, password
- [The dashboard](#the-dashboard): files, previews, sticks
- [The stick](#the-stick): setup, web page, syncing, updates, button, screen, light
- [File names](#file-names)

## The server

The server keeps your files and sends them to your sticks. It has to be on to sync. Without the server, the files on your sticks keep working.

The installers are for Windows, Mac and Linux. NetStick starts together with the computer and uses ports 7842 (http) and 7843 (https). If one of them is already in use, the installed server chooses the next two free ports. The sticks use these ports too.

### The icon in Windows

Click the icon next to the clock to open NetStick. Right-click it for **Settings**, and to stop or start the server. **Quit** stops the server and removes the icon. Open NetStick from the Start menu to start both again.

### Linux without a screen

```sh
sudo apt install ./netstick-linux-arm64.deb
netstick    # shows the address to open
```

### Update or remove the server

To update, run the newest installer. Your files, sticks and password stay.

To remove NetStick, use the list of apps in Windows, **Remove NetStick** in your apps on a Mac, or `sudo apt remove netstick` on Linux. Your files stay, unless you choose to delete them. On Linux, `sudo apt purge netstick` deletes them too.

With Docker, see [Docker](#docker).

### Data storage

NetStick keeps all its data in one folder: your files, sticks and password. This is not a folder with the files that you uploaded. Your files are in there, but not under their own names and not in your own folders. Files that you put in there yourself don't show up in the Library.

So use the Library in the dashboard to add, open and download files. Don't change, rename or delete anything in the data storage itself.

#### Choose another folder for the data storage

Open **Account** and **Settings** in the dashboard, or **Settings** in the menu of the Windows icon, and click **Change folder**. NetStick makes a folder `NetStick` in the folder you choose and moves the data storage to it.

NetStick runs in the background with its own account, so it can't use a folder that only you can open, like your Documents. A network drive doesn't work either. On Linux, give NetStick access to the folder first:

```sh
sudo mkdir /mnt/disk/server
sudo chown netstick /mnt/disk/server
```

With Docker, see [Use your own folder with Docker](#use-your-own-folder-with-docker).

### Docker

To update with Docker Compose, run these commands in the folder with your `docker-compose.yml`:

```sh
docker compose pull
docker compose up -d
```

Without Compose, download the newest image and remove the container:

```sh
docker pull ghcr.io/mjlhthomassen/netstick:latest
docker rm -f netstick
```

Then run the `docker run` command from the [README](../README.md#docker) again. If you added settings to that command, add them again. Your files and sticks are kept in the volume.

With Portainer, use **Pull and redeploy** and turn on **Re-pull image**.

To stay on one version, use its number instead of `latest`. The [releases](https://github.com/MJLHThomassen/NetStick/releases?q=%22NetStick+server%22&expanded=true) show all versions.

#### Settings for Docker

With Compose, add these to the service in `docker-compose.yml` and run `docker compose up -d`:

```yaml
    environment:
      NETSTICK_MAX_UPLOAD_MB: 200
```

Without Compose, add them to the `docker run` command, like `-e NETSTICK_MAX_UPLOAD_MB=200`.

| Variable | Default | Meaning |
| --- | --- | --- |
| `NETSTICK_PUBLISH` | `7842` | Port on your server |
| `NETSTICK_PUBLISH_HTTPS` | `7843` | Port for https on your server. Change it if another program uses port 7843 |
| `NETSTICK_FOLDER` | Empty | The folder of the data storage that the dashboard shows in **Settings**. See [Use your own folder with Docker](#use-your-own-folder-with-docker) |
| `NETSTICK_MAX_UPLOAD_MB` | `100` | Maximum upload size in MB |
| `NETSTICK_TRUST_PROXY` | `0` | Number of reverse proxies in front of NetStick |
| `NETSTICK_FIRMWARE_URL` | The releases of NetStick | Where the server looks for new stick firmware. It looks every 2 minutes while the dashboard is open, and otherwise every hour. Leave it empty to turn that off |

To use another port, change the first number of the port and set the variable to the same number. For example, use `"9000:7842"` under `ports:` with `NETSTICK_PUBLISH: 9000`. Without Compose that is `-p 9000:7842 -e NETSTICK_PUBLISH=9000`. Sticks get the wrong address if `NETSTICK_PUBLISH_HTTPS` is wrong.

#### Use your own folder with Docker

You can keep the [data storage](#data-storage) in a folder on your server instead of a Docker volume. It's not a folder to put your designs in.

The server in the container runs as user 1000, so that user needs access to the folder:

```sh
sudo mkdir -p /srv/netstick
sudo chown 1000:1000 /srv/netstick
```

Do you already use NetStick? The data doesn't move by itself. Copy it first:

```sh
docker stop netstick
sudo docker cp netstick:/data/. /srv/netstick
sudo chown -R 1000:1000 /srv/netstick
```

Then change these lines of the service in `docker-compose.yml`, and run `docker compose up -d`. The dashboard shows the folder in **Settings**.

```yaml
    environment:
      NETSTICK_FOLDER: /srv/netstick
    volumes:
      - /srv/netstick:/data
```

Without Compose, use `-v /srv/netstick:/data -e NETSTICK_FOLDER=/srv/netstick` in the `docker run` command.

If you cloned this repository and use its `docker-compose.yml`, you only have to set the variables in a `.env` file next to it. The ports and the folder then change too.

### Use it over the internet

The sticks connect to the server, so you don't need to open ports on your router at home for the sticks.

Don't open port 7842 or 7843 to the internet. Port 7842 is not encrypted, and browsers can't check the certificate of port 7843. Use a reverse proxy with HTTPS. This is a program in front of NetStick that has a normal certificate for your domain name.

These rules count for every proxy:

- Send everything to port 7842 of NetStick, with http.
- Set `NETSTICK_TRUST_PROXY` to `1`. Without it, NetStick sees all visitors as one. Use a higher number if there are more proxies behind each other.
- The proxy has to send the `X-Forwarded-For` and `X-Forwarded-Proto` headers.
- The proxy has to allow uploads as large as `NETSTICK_MAX_UPLOAD_MB`.
- New lines in the **Logs** tab come through a websocket. If the proxy doesn't allow that, they come every few seconds.
- Enter the address of the proxy on your sticks, like `https://netstick.example.com`. They need a normal certificate, like one from Let's Encrypt.

With Docker, leave out `ports:` in the service of NetStick if the proxy runs in Docker too. Then nobody can go around the proxy. If the proxy runs on the same computer but not in Docker, use `"127.0.0.1:7842:7842"`.

#### Traefik

The [README](../README.md#behind-a-reverse-proxy) has an example with Traefik and NetStick together. Do you already use Traefik? Then you only need this service. Change the domain name, and use the names of your own network, entry point and certificate resolver.

```yaml
services:
  netstick:
    image: ghcr.io/mjlhthomassen/netstick:latest
    container_name: netstick
    init: true
    restart: unless-stopped
    environment:
      NETSTICK_TRUST_PROXY: 1
    labels:
      - traefik.enable=true
      - traefik.docker.network=traefik
      - traefik.http.routers.netstick.rule=Host(`netstick.example.com`)
      - traefik.http.routers.netstick.entrypoints=websecure
      - traefik.http.routers.netstick.tls.certresolver=letsencrypt
      - traefik.http.services.netstick.loadbalancer.server.port=7842
    networks:
      - traefik
    volumes:
      - netstick-data:/data

networks:
  traefik:
    external: true

volumes:
  netstick-data:
```

Traefik stops an upload after 60 seconds. If large files fail, add this to the command of Traefik:

```
--entrypoints.websecure.transport.respondingtimeouts.readtimeout=10m
```

#### Caddy

Caddy gets a certificate by itself and sends the right headers. Put this in the `Caddyfile`:

```
netstick.example.com {
    reverse_proxy netstick:7842
}
```

Caddy has to be in the same Docker network as NetStick. If Caddy doesn't run in Docker, use `127.0.0.1:7842`.

#### Nginx

Nginx only allows uploads of 1 MB, so set `client_max_body_size` too. You have to get the certificate yourself, for example with Certbot.

```nginx
server {
    listen 443 ssl;
    server_name netstick.example.com;
    ssl_certificate /etc/letsencrypt/live/netstick.example.com/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/netstick.example.com/privkey.pem;
    client_max_body_size 100m;

    location / {
        proxy_pass http://127.0.0.1:7842;
        proxy_set_header Host $host;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
        proxy_http_version 1.1;
        proxy_set_header Upgrade $http_upgrade;
        proxy_set_header Connection "upgrade";
    }
}
```

In Nginx Proxy Manager, add a proxy host with the scheme `http`, the name or IP address of your server and port `7842`. Turn on **Websockets Support**. Choose a certificate under **SSL**.

### Backup

Stop NetStick before you copy its data. The data is in:

- Windows: `C:\ProgramData\NetStick`
- Mac: `/Library/Application Support/NetStick`
- Linux: `/var/lib/netstick`
- Docker: the `netstick-data` volume, or your own folder

If you chose another folder for the data storage, copy that one too. To get a file back from a backup, you need the whole folder, because the files in it don't have their own names.

### Reset your password

Your files and sticks are kept. If the dashboard asks for a setup code after this, open NetStick from your apps once more, and it fills in the code.

If you chose another folder for the data storage, use that folder for `NETSTICK_DATA` in the commands below.

With Docker, run this command and open the dashboard. You can find a new setup code in the logs.

```sh
docker exec netstick node src/reset-password.ts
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

To change a password that you still know, choose **Account** and **Change password**. You are then signed out on other devices.

## The dashboard

### Files and folders

- Upload any type of file with **Upload files**, or drag files into the window. With Docker you can change the maximum size, which is 100 MB.
- Make folders with **New folder**. Drag files and folders to move them, or use the move button.
- Show your files as a list, icons or large pictures.
- Sort by name, date or size. The arrow turns the order around. On a phone, this is in the **⋯** menu.
- At the top of the library you see how much space the server has left.
- Deleted files and folders stay in the **Trash** for 30 days. **Restore** puts them back. **Empty Trash** deletes them for good.

### Open a file

Click a file to open it.

- Embroidery files (PES, PEC, JEF, DST, EXP): see the design with its size, stitch count and thread colours. Play how it is sewn, go one stitch back or forward, zoom in, and choose another background colour.
- Pictures, audio, video, PDF files and web pages: your browser shows them, if it knows the type.
- Text files: read them, and edit them in the browser.

### Put files on a stick

There are two ways, and they do the same:

- In **Library**, click the name of a stick next to a file or folder. On a phone, with many sticks, or when you show icons or large pictures, use the USB icon.
- In **Sticks**, choose **Choose files** and tick files and folders.

If you choose a folder, new files in it go to the stick too. You can still take one file off. New files in that folder are then not added to that stick anymore. **Root** is for files that are not in a folder.

**Mirror the whole server** puts everything on the stick, and everything you add later. Untick what you want to leave out.

The dashboard warns you if the files don't fit on the stick, and shows which files can't be synced. See [File names](#file-names).

### Sticks

Every stick has a card with its state, how far it is with syncing, its free space and its firmware.

- **Add stick** makes a pairing code for a new stick. The code works for 15 minutes. It also shows the address to enter on the stick. With an installer that is the http address, with Docker the https address, and behind a reverse proxy the address of the proxy.
- **Open stick** opens the page of the stick. You don't have to press the button on the stick for this.
- Use the pencils to change the name, the `.local` address and the screen.
- **Folder on the stick** puts all files in a folder on the stick, like `EMB/Embf`. You only need this if your machine reads files from a fixed folder.
- **Update** installs new firmware. With more sticks, there is a button to update all of them.
- The link icon makes a new pairing code. Use it to pair a stick again.
- The bin removes the stick from the dashboard. You can undo this for a moment.

### Other files on a stick

Files that NetStick didn't put on a stick, for example files that your machine saved, are under **Other files on the stick** in **Choose files**. You can open them, download them and put them on the server with **Put on the server**. NetStick never changes or deletes them.

### Logs

The **Logs** tab shows what happened on the server, with the newest lines at the top. You see changes in the library, what sticks do, sign-ins and errors.

- New lines show up right away.
- Click **Info**, **Warning** or **Error** to hide those lines, and click again to show them. Each line also says what it is.
- **Any time** opens a menu to choose a time range.
- Sort by time or severity. The arrow turns the order around.
- **Download** saves the whole log as a text file, also the lines that you hid, for example `netstick-log-server-2027-01-02-1428.txt`.
- Lines are kept for 30 days, with a maximum of 10,000. Passwords and pairing codes are never in the log.
- Docker shows the same lines with `docker logs netstick`. Only the setup code for a new password is just in Docker, and not in the tab.

### What's new

The Library and the **Sticks** tab show when there is new firmware for your sticks. Click the version at the top to see what is new in the server. That page has a link to what is new in the firmware.

### Light and dark

The button at the top right switches between light and dark mode, or follows your device.

## The stick

### Flash a stick via USB

Choose **Sticks** and **Flash via USB** in the dashboard, on a computer in Chrome, Edge or Firefox.

- **Set up a new stick** also puts your Wi-Fi, the address of your server, its certificate and a code on the stick. The stick then connects and pairs by itself, and only trusts your server. Leave the Wi-Fi empty to choose it on the setup page of the stick. The code works once, and stops working if you remove the stick in the dashboard. A stick that is already paired keeps its server.
- **Only install firmware** is for a stick that you already use, or one without a server.
- **Manually install firmware** gives you the file, and the steps to put it on the stick with another program.

If you use an installer for the server and flash the stick from that same computer, you can choose the Wi-Fi from a list. It has the networks that the computer has saved, not all networks nearby. In all other cases, you type the name. The password goes straight to the stick, not to the server.

Browsers only allow USB on a secure page. That's why the server also has an https address, `https://<your server>:7843`. It makes the certificate itself, so your browser shows a warning the first time. Choose **Advanced** and then **Proceed** or **Continue**. You don't need this address if you already use a reverse proxy with HTTPS.

Sticks can use this address too. They then only connect to your server, and the connection is encrypted. The page of the stick shows a lock next to the address of the server. The links on that page open the https address, so your browser shows the same warning there.

If you open the dashboard on the computer where the server is installed, with an address that starts with `http://localhost`, USB works right away.

See [Put it on a board](../firmware/README.md#put-it-on-a-board) to do it without a server.

### Set up a stick

You can use the stick with or without a server.

1. Do you have a server? Open **Sticks** in the dashboard, add a stick and copy the address and the pairing code. The code works for 15 minutes.
2. Connect your phone to the Wi-Fi network `NetStick-XXXX`. The setup page opens by itself on most phones. If it doesn't, scan the second QR code on the screen of the stick, or open `http://192.168.4.1`. Stay connected if your phone says that there is no internet.
3. Choose your Wi-Fi network. It has to be 2.4 GHz.
4. Choose **Without a server** and give the stick a name, or choose **With a server** and enter the server address and the pairing code.
5. The stick restarts and connects. Open `http://netstick-xxxx.local` to see if it worked. The setup page shows the exact address.

### The page of the stick

Open `http://netstick-xxxx.local` on a phone or computer in the same network. The first time, press the button on the stick within a minute. You only do this once on each phone or computer. Without it, everyone on your network could change the files. If you open the page from the dashboard, you don't have to press the button.

- You see all files on the stick, with a preview. Embroidery designs have the same viewer as in the dashboard. Pictures, sound, video, PDF files, web pages and text files have previews too, if your browser can show them.
- Sort the files by name, date or size with the button next to the search box. The arrow turns the order around. The browser remembers your choice. The date of a file from the server is when it last changed there. Files without a date come last.
- You can upload, rename, move and delete your own files. Files that are synced with the server can only be changed in the dashboard. **Open on Server** in the preview opens the file there.
- You can put your own files on the server, one file or a whole folder at a time. Keep the page open if you send more than one file. After that they are synced with the server.
- A change waits 6 seconds, so you can undo it. If the machine is using the drive, it waits until the machine is done. Keep the page open until then.
- After a change, the drive disconnects from the machine and connects again.
- On a stick with a screen, you choose the direction of the screen, the pages and their time under **Settings**. A preview next to it shows how the screen looks.
- With the button at the top right you choose light or dark mode, or the same as your device. The browser remembers your choice.
- On a phone, tap the menu button at the top right for the tabs, the version, and light or dark mode.
- Click the version in the top bar to see what is new in every version.
- The **Logs** tab shows the last 20 things that happened on the stick, with the newest at the top. New lines show up right away. You can hide info, warnings or errors, choose a time range, and sort by time or severity. This helps to find out why something doesn't work. The lines are still there after a crash or restart, but not after you unplug the stick. The download also has all technical lines since the stick started.
- You can change the Wi-Fi network and the server under **Settings**. You can also give the stick another name for its address there, like `http://sewing-room.local`.

### Use a stick without a server

Without a server, all files on the stick are your own. You put them on the stick with its page, or with a PC.

- To connect to a server later, open **Settings** on the page of the stick and choose **Connect**. Files with the same name and contents as on the server become synced, without a download.
- To disconnect, choose **Disconnect** there. All files stay on the stick and become your own files. The dashboard keeps the stick as "Disconnected", with its choice of files. If you pair it again there, files that are still the same are synced again.
- The stick gets the date and time from `pool.ntp.org`. With a server, it gets them from the server.

### Syncing

- The stick stays connected to the server, so changes in the dashboard reach it within a few seconds.
- In the dashboard you can open your own files on the stick and put them on the server. The machine can keep reading the drive.
- In the dashboard you can also change the name, the `.local` address and the screen. You can only change the Wi-Fi network and the server on the page of the stick, because with a mistake there the stick can't be reached anymore.
- During an update the machine can't use the drive. The stick only starts when the machine has not used the drive for 10 seconds. Don't start an update while the machine is stitching from the drive.
- After an update the stick disconnects and connects again, so the machine reads the new files. You don't have to unplug it. On some machines you have to open the USB menu again.
- The stick never changes or removes your own files by itself. If one has the same name as a file from the server, the page of the stick asks if you want to keep both or use the file from the server.
- The stick sends the names and sizes of your own files to the server, so the dashboard can show them. It does this after an update, and 10 seconds after the machine saved something. The machine can keep reading the drive. Hidden files are left out.
- If you delete a synced file on the machine, the stick puts it back within about a minute. To remove a file for good, delete it in the dashboard.
- If you change a synced file on the machine, the stick keeps your version under a new name, like `Rose 2.pes`, before it copies a new version from the server. If your version has a different size, this also happens with the next change of another file.
- The file `NETSTICK.TXT` has details of the stick, and you can open it on a PC. You see the name, the firmware version, the board, the drive, the MAC address and the address of the stick. Everyone with the stick can read it, so your passwords, your Wi-Fi network and your server are not in it. The stick writes it when it starts, before the PC sees the drive. If something changes later, like the address, it waits until nothing uses the drive.
- The hidden file `NETSTICK.DAT` is the list of synced files. Don't remove it.
- The stick keeps working without the server or Wi-Fi. After 20 seconds without Wi-Fi it opens its setup network, and keeps trying to connect.
- The stick uses exactly the address that you enter. With `https://` the connection is encrypted. With `http://` it isn't, so others on your network can read your files. If you leave it out, the stick tries `https://` first.
- The stick accepts the certificate that your server makes itself. Certificates from small, rarely used providers may not work.

### Update over Wi-Fi

You can update a stick in the dashboard, or on the page of the stick.

- The stick looks for new firmware on GitHub when it starts, when somebody opens its page, and once a day. This also works without a server, but the stick needs internet. The page then asks if you want to update. **Not now** hides the message in that browser until there is a newer version. You can still update later: click the version in the top bar.
- It only updates after you click **Update**.
- The stick downloads the new firmware while the machine keeps using the drive.
- It restarts when the machine has not used the drive for a minute. The drive disconnects for a few seconds.
- The new firmware checks itself for 3 minutes: it has to read the drive, connect to the Wi-Fi, and reach your server or GitHub. Without a server, the drive and the Wi-Fi are enough. If this doesn't work, or if it crashes, the stick goes back to the old firmware, and its page or the dashboard shows why.
- The stick only accepts firmware that is signed with the key of this project, and never an older version.

### Button

| Press | What it does |
| --- | --- |
| Short | Sync now, and give one phone or computer access to the page of the stick. For the next 5 minutes you can also pair the stick with another server on its web page. |
| 5 seconds | Reset the stick to factory settings. This removes the Wi-Fi network, the server, the names and the access of every phone and computer. The files on the drive are kept. After this, set up the stick again. |

### Screen

The T-Dongle-S3 has a small screen. Boards without a screen work the same.

These pages take turns, 5 seconds each. The bar at the bottom shows which page you see and how long it stays.

| Page | What you see |
| --- | --- |
| Connections | A block for the machine, the Wi-Fi and the server. Green works. Without a server there are two blocks |
| Wi-Fi | The network, the strength of the signal in dBm, and the address of the stick. Closer to 0 dBm is better |
| Server | The address of the server, and how long ago the last sync was. You don't see this page without a server |
| Free space | How much is free, and the number of files |
| Newest file | Its name, type, date and folder. The date is in GMT |
| QR code | Scan it to open the page of the stick |
| Name | The name of the stick |
| New firmware | The new version. You only see this page when there is new firmware |

If something needs your attention, a message fills the screen or takes a turn between the pages. Orange means that the stick keeps trying by itself. Red means that you may have to do something. During an update you see how many files are done. An update of the firmware shows the new version, first with the progress of the download, and then until the stick has restarted. Hold the button to see the countdown to the factory reset.

### Status light

| Light | Meaning |
| --- | --- |
| Green | Everything works |
| Green, slow blinking | There are changes, but the machine is using the drive |
| Orange | Updating the drive or the firmware. Don't unplug the stick |
| Orange, slow blinking | The server can't be reached, or the last update failed. The web page and the dashboard show why |
| Purple, slow blinking | Pairing failed, or the server did not recognize the stick. The web page shows what you can do |
| Blue, fast blinking | Connecting to Wi-Fi |
| Blue, slow blinking | The setup network is open |
| Red, slow blinking | Can't connect to the saved Wi-Fi network. The setup network is open |
| Red, slow blinking | The server never answered while pairing. Check the address |
| Red | The drive can't be read |
| White, fast blinking | You are holding the button |

## File names

USB sticks use the FAT file system, which has some rules for names. You can't use `\ / : * ? " < > |`, and `Rose.pes` and `rose.pes` count as the same name. A stick has the same folders as your library. Files can be at most 3 folders deep, with a path of up to 95 bytes. The dashboard shows which files can't be synced.
