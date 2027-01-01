<script setup lang="ts">
// The settings of the server. For now that's only the folder with your files.
import { onMounted, shallowRef } from "vue";
import type { DataFolder, FolderChoices, ServerStorage } from "../../../src/types.ts";
import { formatBytes, messageOf } from "../lib/format.ts";
import { api, DOCKER_FOLDER_HELP, refresh, showToast } from "../store.ts";
import BaseDialog from "./BaseDialog.vue";
import FormDialog from "./FormDialog.vue";
import IconButton from "./IconButton.vue";
import ItemIcon from "./ItemIcon.vue";
import LineIcon from "./LineIcon.vue";

const settings = shallowRef<{ dataFolder: DataFolder; storage: ServerStorage } | null>(null);
const choices = shallowRef<FolderChoices | null>(null);
const isMoving = shallowRef(false);
const naming = shallowRef(false);
const newName = shallowRef("");
const problem = shallowRef("");

const load = async () => { settings.value = await api("GET", "/api/settings"); };
onMounted(() => attempt(load));

/** Do something, and show what went wrong. */
async function attempt(work: () => Promise<unknown>) {
  problem.value = "";
  try {
    await work();
  } catch (error) {
    problem.value = messageOf(error);
  }
}

/** Show the folders in a folder. Without a path it starts at the top. */
const browse = async (path?: string | null) => {
  choices.value = await api("GET", `/api/server-folders${path ? `?path=${encodeURIComponent(path)}` : ""}`);
};

async function createFolder() {
  const { path } = await api<{ path: string }>("POST", "/api/server-folders", { path: choices.value!.path, name: newName.value });
  await browse(path);
}

async function move() {
  const old = settings.value!.dataFolder.path;
  await api("POST", "/api/settings/data-folder", { path: choices.value!.path });
  isMoving.value = true;
  // The server is busy until it gives an answer again.
  do {
    await new Promise((resolve) => setTimeout(resolve, 1000));
    await load().catch(() => {});
  } while (settings.value!.dataFolder.path === old && !settings.value!.dataFolder.problem);
  isMoving.value = false;
  choices.value = null;
  if (settings.value!.dataFolder.problem) return;
  await refresh();
  showToast("The data storage is in the new folder.");
}

function close() {
  if (isMoving.value) return;
  if (choices.value) choices.value = null;
  else location.hash = "#library";
}
</script>

<template>
  <BaseDialog label="Settings" @close="close">
    <template v-if="isMoving">
      <h2>Moving the data storage</h2>
      <p role="status">This can take a few minutes. Your sticks sync again when it's ready.</p>
    </template>
    <template v-else-if="choices">
      <h2>Choose a folder for the data storage</h2>
      <div class="row">
        <button v-if="choices.path" type="button" class="quiet" :disabled="!choices.parent && choices.path === '/'" @click="attempt(() => browse(choices!.parent))"><LineIcon name="back" />Up</button>
        <strong class="place-path">{{ choices.path ?? "Disks" }}</strong>
        <span class="spacer"></span>
        <button v-if="choices.path" type="button" @click="newName = ''; naming = true"><LineIcon name="new-folder" />New folder</button>
      </div>
      <ul class="places">
        <li v-for="folder in choices.folders" :key="folder.path">
          <button type="button" @click="attempt(() => browse(folder.path))"><ItemIcon /><span>{{ folder.name }}</span></button>
        </li>
        <li v-if="!choices.folders.length" class="muted">There are no folders in here.</li>
      </ul>
      <p v-if="choices.target">The data storage, with your files, sticks and password, moves to <strong>{{ choices.target }}</strong>. This can take a few minutes, and your sticks don't sync while it's busy.</p>
      <p class="error" role="alert">{{ problem }}</p>
      <div class="row">
        <span class="spacer"></span>
        <button type="button" @click="close">Cancel</button>
        <button type="button" class="primary" :disabled="!choices.target" @click="attempt(move)">Move to this folder</button>
      </div>
    </template>
    <template v-else>
      <div class="row"><h2>Settings</h2><span class="spacer"></span><IconButton icon="cancel" label="Close" @click="close" /></div>
      <section v-if="settings" class="setting">
        <h3>Data storage</h3>
        <p class="small">NetStick keeps its data in this folder. Your files are in there too, but not under their own names. Use the Library to add, open and download files, and don't change anything in the folder itself.</p>
        <p class="path">{{ settings.dataFolder.path }}</p>
        <p class="small muted">{{ formatBytes(settings.storage.freeBytes) }} free of {{ formatBytes(settings.storage.totalBytes) }}, your files use {{ formatBytes(settings.storage.fileBytes) }}</p>
        <p v-if="settings.dataFolder.problem" class="error" role="alert">{{ settings.dataFolder.problem }}</p>
        <div v-if="settings.dataFolder.setIn === 'dashboard'" class="row"><button type="button" @click="attempt(() => browse())">Change folder</button></div>
        <p v-else-if="settings.dataFolder.setIn === 'docker'" class="small">NetStick runs in Docker. The <a :href="DOCKER_FOLDER_HELP" target="_blank" rel="noopener">manual</a> explains how to change the folder.</p>
        <p v-else class="small">To change the folder, start NetStick with another <code>NETSTICK_DATA</code>.</p>
      </section>
      <p class="error" role="alert">{{ problem }}</p>
    </template>
  </BaseDialog>
  <FormDialog v-if="naming" title="New folder" action="Create" :save="createFolder" @close="naming = false">
    <label class="field">Name<input v-model="newName" autocomplete="off" maxlength="100" required></label>
  </FormDialog>
</template>

<style>
.setting { display: grid; gap: var(--space-2); }
.setting .path { padding: 8px 12px; background: var(--soft); font-weight: 600; }
.setting .path, .place-path { min-width: 0; overflow-wrap: anywhere; }
.places { max-height: 40dvh; margin: 0; padding: 0; overflow: auto; border: 1px solid var(--border); list-style: none; }
.places li + li { border-top: 1px solid var(--border); }
.places li.muted { padding: 8px 12px; }
.places button { display: flex; align-items: center; justify-content: flex-start; gap: var(--space-3); width: 100%; border: 0; text-align: left; overflow-wrap: anywhere; }
</style>
