import { readFileSync } from 'node:fs';
import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

// Builds the kit: one ES module that defines every ls-* element, and one stylesheet with the controls' styles,
// the theme tokens and the fonts (inlined, as lib mode inlines every asset). Another mod's page loads both
// from its own copy of the kit. Only the wrappers (*.ce.svelte) are compiled as custom elements; the
// components they wrap are Lodestar's own, compiled as Lodestar's pages compile them.
const { version } = JSON.parse(readFileSync(new URL('package.json', import.meta.url), 'utf8'));
const banner = `/* Lodestar kit ${version} */\n`;

// Both files say which kit they are, so a page's copy can be told from another's.
const stamp = {
  name: 'lodestar-kit-banner',
  enforce: 'post',
  generateBundle(_, bundle) {
    for (const file of Object.values(bundle)) {
      if (file.type === 'chunk') file.code = banner + file.code;
      else if (file.fileName.endsWith('.css')) file.source = banner + file.source;
    }
  },
};

export default defineConfig({
  base: './',
  plugins: [
    svelte({
      dynamicCompileOptions({ filename }) {
        if (filename.endsWith('.ce.svelte')) return { customElement: true };
      },
    }),
    stamp,
  ],
  build: {
    outDir: 'dist/lodestar-kit',
    emptyOutDir: true,
    target: 'es2022',
    minify: false,
    lib: { entry: 'src/elements.js', formats: ['es'], fileName: () => 'lodestar-ui.js', cssFileName: 'lodestar-ui' },
  },
});
