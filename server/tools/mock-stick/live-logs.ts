// Sends new log lines of the mock stick to the page over a websocket, like the firmware does.
import type { Server } from "node:http";
import { type WebSocket, WebSocketServer } from "ws";
import type { SimStick } from "../sim-stick.ts";

/** Start the websocket at /api/logs/live. The page first sends its key, and the number of the last line that it has. */
export function startLiveLogs(server: Server, stick: SimStick): void {
  const sockets = new WebSocketServer({ server, path: "/api/logs/live", maxPayload: 1024 });
  const readers = new Set<WebSocket>();

  sockets.on("connection", (socket) => {
    socket.on("error", () => {}); // it closes after an error
    socket.on("close", () => readers.delete(socket));
    socket.once("message", (data) => {
      const { key, after } = readMessage(String(data));
      if (key !== stick.accessKey) return socket.close();
      const isOld = after > (stick.logs.at(-1)?.id ?? 0);
      for (const line of stick.logs) if (isOld || line.id > after) socket.send(JSON.stringify(line));
      readers.add(socket);
    });
  });
  sockets.on("error", () => {}); // page.ts handles the errors of the server
  stick.onLog = (line) => {
    for (const reader of readers) reader.send(JSON.stringify(line));
  };
}

function readMessage(text: string): { key: unknown; after: number } {
  try {
    const { key, after } = JSON.parse(text);
    return { key, after: Number(after) || 0 };
  } catch {
    return { key: "", after: 0 };
  }
}
