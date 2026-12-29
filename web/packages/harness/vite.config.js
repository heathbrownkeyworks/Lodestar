import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

// The dev harness: every Lodestar page in a browser, against a stand-in for the game. Dev only: nothing here
// is built into the mod. The mod's own folder is served as the site's root files, so a page finds
// /shared/tokens.css and its fonts where the game has them.
export default defineConfig({
  plugins: [svelte()],
  publicDir: '../../../data/Magelight/Lodestar',
  // The built pages (views/) are not watched: the harness serves none of them, and a page's build deletes its
  // folder and makes it anew, after which a server watching it uses a whole processor core until it is stopped.
  server: {
    port: Number(process.env.HARNESS_PORT ?? 5180),
    strictPort: true,
    watch: { ignored: ['**/Magelight/Lodestar/views/**'] },
  },
});
