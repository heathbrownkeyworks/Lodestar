import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';
import { magelight } from '@magelight/vite-plugin';

// The built page goes straight into the mod's data folder: data/Magelight/Lodestar/views/widgetarrange/.
export default defineConfig({
  plugins: [svelte(), magelight({ viewsDir: '../../../data/Magelight/Lodestar/views', single: 'widgetarrange' })],
});
