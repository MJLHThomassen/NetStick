<script setup lang="ts">
import { reactive, shallowRef } from "vue";
import { api, showToast, signOut } from "../store.ts";
import BaseDialog from "./BaseDialog.vue";
import FormDialog from "./FormDialog.vue";

const open = shallowRef<"account" | "password" | null>(null);
const passwords = reactive({ current: "", password: "" });

function changePassword() {
  Object.assign(passwords, { current: "", password: "" });
  open.value = "password";
}

async function savePassword() {
  await api("POST", "/api/password", passwords);
  showToast("Password changed. You are signed out on other devices.");
}
</script>

<template>
  <button type="button" class="quiet" @click="open = 'account'">Account</button>
  <BaseDialog v-if="open === 'account'" label="Account" @close="open = null">
    <h2>Account</h2>
    <div class="row">
      <button type="button" @click="changePassword">Change password</button>
      <button type="button" @click="signOut">Sign out</button>
      <span class="spacer"></span>
      <button type="button" @click="open = null">Close</button>
    </div>
  </BaseDialog>
  <FormDialog v-if="open === 'password'" title="Change password" action="Change" :save="savePassword" @close="open = null">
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
