import { reactive } from "vue";
import { library, refresh, showSignIn, tree } from "../store.ts";
import { formatBytes } from "./format.ts";

export interface Upload {
  id: number;
  file: File;
  folderId: number | null;
  /** From 0 to 1, or null while it is waiting. */
  progress: number | null;
  problem: string | null;
  /** True if the file can replace the one that is already there. */
  canReplace: boolean;
}

/** Uploads that are not finished, and uploads with a problem. */
export const uploads = reactive<Upload[]>([]);
let lastId = 0;

export function dismiss(upload: Upload): void {
  const index = uploads.findIndex((other) => other.id === upload.id);
  if (index >= 0) uploads.splice(index, 1);
}

/** Upload files one by one. */
export async function uploadAll(files: File[], folderId: number | null): Promise<void> {
  const rows = files.map((file) => {
    uploads.push({ id: ++lastId, file, folderId, progress: null, problem: null, canReplace: false });
    return uploads.at(-1)!;
  });
  let sent = 0;
  for (const row of rows) if (await send(row, false)) sent++;
  if (sent) await refresh().catch(() => {});
}

export async function replace(upload: Upload): Promise<void> {
  Object.assign(upload, { progress: null, problem: null, canReplace: false });
  if (await send(upload, true)) await refresh().catch(() => {});
}

/**
 * Send one file to the server.
 * @returns True if the upload succeeded
 */
function send(upload: Upload, replaceOld: boolean): Promise<boolean> {
  const { file, folderId } = upload;
  const { maxUploadBytes } = library.value;
  if (file.size > maxUploadBytes) {
    upload.problem = `Too large, the maximum is ${formatBytes(maxUploadBytes)}`;
    return Promise.resolve(false);
  }
  return new Promise((resolve) => {
    // Use XMLHttpRequest, because fetch() has no upload progress.
    const request = new XMLHttpRequest();
    const query = new URLSearchParams({ folder: String(folderId ?? ""), name: file.name, ...(replaceOld ? { replace: "1" } : {}) });
    request.open("POST", `/api/files?${query}`);
    request.setRequestHeader("X-NetStick", "1");
    request.setRequestHeader("Content-Type", "application/octet-stream");
    request.upload.onprogress = (event) => (upload.progress = event.loaded / event.total);
    request.onerror = () => {
      upload.problem = "The connection was lost.";
      resolve(false);
    };
    request.onload = () => {
      if (request.status === 201) {
        dismiss(upload);
        return resolve(true);
      }
      upload.problem = `The server answered ${request.status}.`;
      try {
        upload.problem = JSON.parse(request.responseText).error;
      } catch { /* keep the status */ }
      upload.canReplace = request.status === 409 && !replaceOld
        && tree.value.filesIn(folderId).some((other) => other.name.toLowerCase() === file.name.toLowerCase());
      if (request.status === 401) showSignIn();
      resolve(false);
    };
    request.send(file);
  });
}
