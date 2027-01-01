# NetStick

A USB stick over Wi-Fi. Self-hosted server and ESP32-S3 firmware for embroidery machines and anything else that reads a USB drive.

Upload files to your server and choose which sticks they go to. The sticks download their files over Wi-Fi, and your machine sees a normal USB drive. You can also use a stick without a server, and add files on its own web page.

- See previews of your embroidery designs, and play how they are sewn.
- Use several sticks, each with its own files and folders.
- Update your sticks over Wi-Fi.
- Keep everything on your own computer, or run the server in the cloud.

![The library in the dashboard, with three designs](docs/guide/library.png)

The firmware works on the LilyGO T-Dongle-S3. There is also firmware for [other ESP32-S3 boards](firmware/README.md#boards), but it is not tested on real boards yet.

## Documentation

- [Guide](docs/guide.md): every step for your first stick, from installing the server to using it on your machine
- [Manual](docs/manual.md): all features and settings
- [Firmware](firmware/README.md): boards, and how to build the firmware
- [Development](docs/development.md): how to work on the server and the dashboard

## Install

### Installer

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

To update, run the newest installer again.

### Docker

You need Docker. The first command builds the server from GitHub and takes a few minutes.

```sh
docker build -t netstick -f server/Dockerfile "https://github.com/MJLHThomassen/NetStick.git#main"
docker run -d --name netstick --init --restart unless-stopped -p 7842:7842 -p 7843:7843 -v netstick-data:/data netstick
docker logs netstick    # shows the setup code
```

Open `http://<your server>:7842`, enter the setup code and choose a password.

### Docker Compose

Put this in a file `docker-compose.yml`:

```yaml
services:
  netstick:
    build:
      context: https://github.com/MJLHThomassen/NetStick.git#main
      dockerfile: server/Dockerfile
    container_name: netstick
    init: true
    restart: unless-stopped
    ports:
      - "7842:7842"
      - "7843:7843"
    volumes:
      - netstick-data:/data

volumes:
  netstick-data:
```

Run these commands in the same folder. The first time takes a few minutes, because Docker builds the server from GitHub.

```sh
docker compose up -d --build
docker compose logs netstick    # shows the setup code
```

Open `http://<your server>:7842`, enter the setup code and choose a password. To update, run the first command again.

See [Docker](docs/manual.md#docker) in the manual for settings and for keeping the data storage in your own folder.

### Behind a reverse proxy

Use a reverse proxy if you want to reach NetStick over the internet. It gives the server a normal certificate. For a server that you only use at home, you don't need this.

This example has [Traefik](https://traefik.io/traefik/) and NetStick in one `docker-compose.yml`. You need a domain name that points to your server, and ports 80 and 443 have to be open. Change `netstick.example.com` and the email address.

```yaml
services:
  traefik:
    image: traefik:v3
    restart: unless-stopped
    command:
      - --providers.docker=true
      - --providers.docker.exposedbydefault=false
      - --entrypoints.web.address=:80
      - --entrypoints.web.http.redirections.entrypoint.to=websecure
      - --entrypoints.websecure.address=:443
      # Gives slow uploads more time.
      - --entrypoints.websecure.transport.respondingtimeouts.readtimeout=10m
      - --certificatesresolvers.letsencrypt.acme.tlschallenge=true
      - --certificatesresolvers.letsencrypt.acme.email=you@example.com
      - --certificatesresolvers.letsencrypt.acme.storage=/letsencrypt/acme.json
    ports:
      - "80:80"
      - "443:443"
    volumes:
      - /var/run/docker.sock:/var/run/docker.sock:ro
      - letsencrypt:/letsencrypt

  netstick:
    build:
      context: https://github.com/MJLHThomassen/NetStick.git#main
      dockerfile: server/Dockerfile
    container_name: netstick
    init: true
    restart: unless-stopped
    environment:
      NETSTICK_TRUST_PROXY: 1
    labels:
      - traefik.enable=true
      - traefik.http.routers.netstick.rule=Host(`netstick.example.com`)
      - traefik.http.routers.netstick.entrypoints=websecure
      - traefik.http.routers.netstick.tls.certresolver=letsencrypt
      - traefik.http.services.netstick.loadbalancer.server.port=7842
    volumes:
      - netstick-data:/data

volumes:
  letsencrypt:
  netstick-data:
```

Start it with the same commands as above, and open `https://netstick.example.com`. Traefik shows "404 page not found" until NetStick is ready, which takes about half a minute.

NetStick has no `ports:` here, so you can only reach it through Traefik. Enter `https://netstick.example.com` as the server address on your sticks.

Do you already use Traefik, or another proxy like Caddy or Nginx? See [Use it over the internet](docs/manual.md#use-it-over-the-internet) in the manual.

## Licence

MIT, see [LICENSE](LICENSE). The embroidery previews come from [Embroidery Connect](https://github.com/deantonious/embroidery-connect), the text editor is [CodeMirror](https://codemirror.net), and [esptool-js](https://github.com/espressif/esptool-js) flashes the sticks, see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
