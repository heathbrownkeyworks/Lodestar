import { mount } from 'svelte';
import App from './App.svelte';

// Ultralight (WebKit 615) has no HTMLMediaElement, which Svelte 5 reads when it starts.
globalThis.HTMLMediaElement ??= class HTMLMediaElement {};

mount(App, { target: document.getElementById('app') });
