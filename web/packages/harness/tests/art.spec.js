// The painted icons hold together: the manifest names each once, each has a square cut file in the mod's shared
// folder, nothing is there that the manifest does not name, and art.js lists exactly those. Reads files; no browser.
import { expect, test } from '@playwright/test';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { art, stones } from '../../ui/src/art.js';

const root = fileURLToPath(new URL('../../../../', import.meta.url));
const manifest = JSON.parse(readFileSync(`${root}tools/icons/manifest.json`, 'utf8'));
const cuts = `${root}data/Magelight/Lodestar/shared/icons/`;

const png = (path) => {
  const bytes = readFileSync(path);
  expect(bytes.toString('latin1', 1, 4), path).toBe('PNG');
  return { width: bytes.readUInt32BE(16), height: bytes.readUInt32BE(20) };
};

test('the manifest names every icon once, with a group, a subject, a gem it has and the sizes it is drawn at', () => {
  const keys = manifest.icons.map((icon) => icon.key);
  expect(new Set(keys).size).toBe(keys.length);
  for (const icon of manifest.icons) {
    expect(icon.key, icon.key).toMatch(/^[a-z][a-z0-9-]*$/);
    expect(icon.group, icon.key).toBeTruthy();
    expect(icon.subject.length, icon.key).toBeGreaterThan(8);
    expect(Object.keys(manifest.gems), icon.key).toContain(icon.gem ?? 'turquoise');
    expect(icon.sizes.every((size) => Number.isInteger(size) && size > 0), icon.key).toBe(true);
  }
});

test('every icon has a square cut file large enough for a 2160-line screen, and no file is a stray', () => {
  for (const icon of manifest.icons) {
    const file = `${cuts}${icon.key}.png`;
    expect(existsSync(file), `${icon.key}: no cut file (python tools/icons/sizes.py)`).toBe(true);
    const { width, height } = png(file);
    expect(width, icon.key).toBe(height);
    expect(width, icon.key).toBeGreaterThanOrEqual(Math.min(512, 2 * Math.max(...icon.sizes)));
  }
  const named = new Set(manifest.icons.map((icon) => icon.key));
  const strays = readdirSync(cuts).filter((file) => file.endsWith('.png') && !named.has(file.slice(0, -4)));
  expect(strays).toEqual([]);
});

test('art.js lists the icons by group and the stone of each, as the manifest has them', () => {
  const groups = {};
  for (const icon of manifest.icons) (groups[icon.group] ??= []).push(icon.key);
  expect(art).toEqual(groups);
  const set = {};
  for (const icon of manifest.icons) if ((icon.gem ?? 'turquoise') !== 'turquoise') set[icon.key] = icon.gem;
  expect(stones).toEqual(set);
});
