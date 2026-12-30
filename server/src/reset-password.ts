// Reset a lost password:
//   docker compose exec netstick node src/reset-password.ts
import { forgetPassword } from "./auth.ts";
import { loadConfig } from "./config.ts";
import { openDatabase } from "./db.ts";

const db = openDatabase(loadConfig().dataDir);
forgetPassword(db);
db.close();
console.log("Password removed. Open the dashboard, then look in the server's log for the new setup code.");
