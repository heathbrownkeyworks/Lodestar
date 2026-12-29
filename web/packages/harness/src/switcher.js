import { mount } from 'svelte';
import Switcher from './Switcher.svelte';
import { catalogue } from './menus/index.js';

mount(Switcher, { target: document.getElementById('app'), props: { menus: await catalogue() } });
