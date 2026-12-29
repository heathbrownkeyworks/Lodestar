// The design foundation on one sheet: every token and core component of the theme, as the pages get them.
// Dev only. See docs/LODESTAR_BROWSER_FIRST.md, step 2.
import { mount } from 'svelte';
import Foundation from './Foundation.svelte';

globalThis.HTMLMediaElement ??= class {};
mount(Foundation, { target: document.getElementById('app') });
