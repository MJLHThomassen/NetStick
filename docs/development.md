# Development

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

To build the Docker image from your own code and start it, run this in the root of the repository:

```sh
docker compose -f docker-compose.yml -f docker-compose.build.yml up -d --build
```

## Mock stick

You can try NetStick without a real stick. Click **Add stick** in the dashboard, get a pairing code and open **Use a mock stick on your computer**. There you find a download and the command to start it.

A window opens with the screen of the stick, drawn by the code of the real screen. Its button works like the one on a real stick. The mock stick also has the page of a real stick, but only on the computer where it runs. To try a firmware update, add `--board=t_dongle_s3` to the command. To try a stick without a server, open its page and choose **Settings** and **Disconnect**.

To run it from the source code, use the pairing code in this command:

```sh
cd server
npm run build            # makes the screen, you only need this once
npm run sim -- http://localhost:7842 ./data/sim ABCD-EFGH-JKMN
```

The files are synced to `data/sim/drive`. You only need the code the first time. Add `--no-window` to start it without the window.

## Project structure

| Path | Contents |
| --- | --- |
| `server/src` | Server code |
| `server/dashboard` | Dashboard. Add support for other file types in `src/lib/previews.ts` |
| `server/tools/sim-stick.ts` | The sync of the mock stick, also used by the tests |
| `server/installer` | The installers for Windows, Mac and Linux |
| `server/tools/mock-stick` | The page and the screen of the mock stick, and the script that makes the download |
| `firmware` | Stick firmware, see [its README](../firmware/README.md) |
| `docs/guide.md` | Guide for home users |
| `docs/manual.md` | All features |
| `docs/sync-protocol.md` | Protocol between the sticks and the server |
