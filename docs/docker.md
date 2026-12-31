# Install the server with Docker Compose

You need Docker with Compose. The server works on Linux, a NAS, a Raspberry Pi, Windows and a Mac.

## Install

1. Make a folder with the name `netstick`, and put a file `docker-compose.yml` in it with this text:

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
         - "8080:8080"
         - "8443:8443"
       volumes:
         - netstick-data:/data

   volumes:
     netstick-data:
   ```

2. Run these commands in that folder. The first time takes a few minutes, because Docker builds the server.

   ```sh
   docker compose up -d --build
   docker compose logs netstick
   ```

3. The second command shows a setup code. Open `http://<your server>:8080`, enter the code and choose a password.

You can also add the service and the volume to a compose file that you already have.

## Update

```sh
docker compose up -d --build
```

This gets the newest version from GitHub and builds it. Your files and sticks are kept.

## Settings

Add these under `environment:` in the service, and run `docker compose up -d`.

```yaml
    environment:
      NETSTICK_MAX_UPLOAD_MB: 200
```

| Variable | Default | Meaning |
| --- | --- | --- |
| `NETSTICK_MAX_UPLOAD_MB` | `100` | Maximum upload size in MB |
| `NETSTICK_PUBLISH` | `8080` | The port on your server. See below |
| `NETSTICK_PUBLISH_HTTPS` | `8443` | The port for https on your server. See below |
| `NETSTICK_TRUST_PROXY` | `0` | Number of reverse proxies in front of NetStick |
| `NETSTICK_FIRMWARE_URL` | The releases of NetStick | Where the server looks for new stick firmware. It looks every 2 minutes while the dashboard is open, and otherwise every hour. Leave it empty to turn that off |

Does another program use port 8080 or 8443? Change the first number under `ports:`, and set the variable to the same number. For example, use `"9443:8443"` with `NETSTICK_PUBLISH_HTTPS: 9443`.

If you use the `docker-compose.yml` from this repository, you can set the variables in a `.env` file next to it. The ports then change too.

## Backup

All data is in the `netstick-data` volume. Stop the container before you copy it.

## Reset your password

Run this command and open the dashboard. You can find a new setup code in the logs. Your files and sticks are kept.

```sh
docker compose exec netstick node src/reset-password.ts
```
