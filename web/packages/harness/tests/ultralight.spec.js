// Nothing that ships uses what the game's browser cannot draw or run (docs/ultralight-risks.md, "Never").
// Reads the sources; no browser. The harness itself is dev only and may use anything.
import { expect, test } from '@playwright/test';
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const packages = fileURLToPath(new URL('../../', import.meta.url));
const shared = fileURLToPath(new URL('../../../../data/Magelight/Lodestar/shared/', import.meta.url));

const never = [
  [/backdrop-filter/, 'backdrop-filter'],
  [/color-mix\(/, 'color-mix()'],
  [/(^|[\s;{])inset\s*:/, 'the inset shorthand (write top, right, bottom, left)'],
  [/box-shadow[^;]*\binset\b/, 'an inner shadow'],
  [/aspect-ratio/, 'aspect-ratio'],
  [/:has\(/, ':has()'],
  [/@container/, '@container'],
  [/scrollbar-gutter/, 'scrollbar-gutter'],
  [/overflow(-[xy])?\s*:\s*clip/, 'overflow: clip'],
  [/clip-path\s*:\s*polygon/, 'a polygon clip-path'],
  [/\.woff2|\.webp/, 'WOFF2 or WebP'],
  [/:\s*linear\(/, 'linear() easing'],
  [/\bfetch\(|XMLHttpRequest/, 'fetch or XMLHttpRequest'],
  [/toLocale(Date|Time)?String\(|\bIntl\./, 'Intl or toLocaleString'],
  [/type=["']range["']|<select[\s>]|<audio[\s>]|<video[\s>]/, 'a native range, select, audio or video element'],
];

function sources(dir) {
  return readdirSync(dir).flatMap((name) => {
    const path = `${dir}/${name}`;
    if (name === 'node_modules' || name === 'harness' || name === 'dist') return [];
    if (statSync(path).isDirectory()) return sources(path);
    return /\.(svelte|css|js)$/.test(name) ? [path] : [];
  });
}

// Comments may name what is not used.
const bare = (text) => text.replace(/\/\*[\s\S]*?\*\//g, '').replace(/<!--[\s\S]*?-->/g, '').replace(/(^|\s)\/\/.*$/gm, '$1');

test('no page or shared part uses what Ultralight lacks', () => {
  const found = [];
  for (const path of [...sources(packages.replace(/[\\/]$/, '')), ...sources(shared.replace(/[\\/]$/, ''))]) {
    const lines = bare(readFileSync(path, 'utf8')).split('\n');
    lines.forEach((line, at) => {
      for (const [pattern, name] of never) {
        if (pattern.test(line)) found.push(`${path.replace(/\\/g, '/').split('/lodestar/')[1]}:${at + 1} ${name}`);
      }
    });
  }
  expect(found).toEqual([]);
});

// A keyframe may move, scale, turn and fade, and nothing else: Ultralight animates only transform and opacity.
test('keyframes animate only transform and opacity', () => {
  const found = [];
  for (const path of [...sources(packages.replace(/[\\/]$/, '')), ...sources(shared.replace(/[\\/]$/, ''))]) {
    const text = bare(readFileSync(path, 'utf8'));
    for (const [, name, body] of text.matchAll(/@keyframes\s+([\w-]+)\s*\{((?:[^{}]*\{[^{}]*\})*)[^{}]*\}/g)) {
      for (const [, property] of body.matchAll(/([a-z-]+)\s*:/g)) {
        if (property !== 'transform' && property !== 'opacity') found.push(`${path.replace(/\\/g, '/').split('/lodestar/')[1]} @keyframes ${name}: ${property}`);
      }
    }
  }
  expect(found).toEqual([]);
});
