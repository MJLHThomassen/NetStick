<script setup lang="ts">
import { reactive, shallowRef, useTemplateRef } from "vue";
import { useMenu } from "../lib/menu.ts";
import { isNarrow } from "../lib/narrow.ts";
import { api, GITHUB, showToast, signOut } from "../store.ts";
import FormDialog from "./FormDialog.vue";
import GitHubIcon from "./GitHubIcon.vue";
import LineIcon from "./LineIcon.vue";

const area = useTemplateRef("area");
const { isOpen, toggle, hide, escape } = useMenu(area);
const changing = shallowRef(false);
const passwords = reactive({ current: "", password: "" });

function changePassword() {
  Object.assign(passwords, { current: "", password: "" });
  hide();
  changing.value = true;
}

async function savePassword() {
  await api("POST", "/api/password", passwords);
  showToast("Password changed. You are signed out on other devices.");
}
</script>

<template>
  <div ref="area" class="tools">
    <button type="button" class="quiet account" title="Account" aria-label="Account" aria-haspopup="true" :aria-expanded="isOpen" @click="toggle">
      <LineIcon name="account" /><span>Account</span><LineIcon name="open" />
    </button>
    <div v-if="isOpen" class="menu" role="group" aria-label="Account" @keydown.esc.prevent="escape">
      <a class="item" href="#settings" @click="hide"><LineIcon name="settings" />Settings</a>
      <button type="button" @click="changePassword"><LineIcon name="password" />Change password</button>
      <a v-if="isNarrow" class="item" :href="GITHUB" target="_blank" rel="noopener" @click="hide"><GitHubIcon />NetStick on GitHub</a>
      <button type="button" @click="signOut"><LineIcon name="leave" />Sign out</button>
    </div>
  </div>
  <FormDialog v-if="changing" title="Change password" action="Change" :save="savePassword" @close="changing = false">
    <label class="field">
      Current password
      <input v-model="passwords.current" type="password" autocomplete="current-password" required>
    </label>
    <label class="field">
      New password (at least 10 characters)
      <input v-model="passwords.password" type="password" autocomplete="new-password" minlength="10" required>
    </label>
  </FormDialog>
</template>

<style>
.account { padding: 6px 10px; }
.account[aria-expanded=true] { background: var(--soft); }
@media (max-width: 560px) {
  .account { width: var(--control-size); padding: 6px; }
  .account span, .account svg:last-child { display: none; }
}
</style>
