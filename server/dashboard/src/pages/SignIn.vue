<script setup lang="ts">
import { onMounted, reactive, shallowRef, useTemplateRef } from "vue";
import { messageOf } from "../lib/format.ts";
import { api, session, start } from "../store.ts";

const form = useTemplateRef("form");
// The installer opens the dashboard with the setup code in the link.
const linkCode = new URLSearchParams(location.hash.slice(1)).get("setup") ?? "";
const fields = reactive({ code: linkCode, password: "" });
const problem = shallowRef("");
onMounted(() => form.value!.querySelector("input")!.focus());

async function submit() {
  try {
    await api("POST", session.setupNeeded ? "/api/setup" : "/api/login", fields);
    await start();
  } catch (error) {
    problem.value = messageOf(error);
  }
}
</script>

<template>
  <form ref="form" class="card stack sign-in" @submit.prevent="submit">
    <template v-if="session.setupNeeded">
      <h2>Set up NetStick</h2>
      <p v-if="linkCode" class="muted">NetStick is installed. Choose a password for your dashboard.</p>
      <p v-else class="muted">Open NetStick on the computer where you installed it. Then you don't need a code. With Docker, the setup code is in the container logs.</p>
      <label v-if="!linkCode" class="field">
        Setup code
        <input v-model="fields.code" autocomplete="off" placeholder="ABCD-EFGH" required>
      </label>
      <label class="field">
        Choose a password (at least 10 characters)
        <input v-model="fields.password" type="password" autocomplete="new-password" minlength="10" required>
      </label>
    </template>
    <template v-else>
      <h2>Sign in</h2>
      <label class="field">
        Password
        <input v-model="fields.password" type="password" autocomplete="current-password" required>
      </label>
    </template>
    <p class="error" role="alert">{{ problem }}</p>
    <button class="primary">{{ session.setupNeeded ? "Start" : "Sign in" }}</button>
  </form>
</template>

<style>
.sign-in { max-width: 400px; margin: 8vh auto 0; }
</style>
