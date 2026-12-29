import { mount } from 'svelte';
import App from './App.svelte';

// Ultralight has no media elements, and Svelte's event code tests `target instanceof HTMLMediaElement`:
// without the name, the first non-delegated event listener throws and nothing is rendered.
globalThis.HTMLMediaElement ??= class HTMLMediaElement {};

mount(App, { target: document.getElementById('app') });
