// The foundation sheet as pictures, into shots/out/<engine>/foundation/: the whole sheet as one image
// (sheet.png), each part of it by itself (0-together.png, 1-colour.png, ...) for a closer look, and each
// screen and strip of the HUD part (hud-1.png, ...).
// Needs the harness running (npm run harness).   node shots/foundation.mjs [chromium|webkit] [1080|1440]
import { chromium, webkit } from '@playwright/test';
import { mkdirSync } from 'node:fs';

const engines = { chromium, webkit };
const only = process.argv[2];
const lines = Number(process.argv[3] ?? 1080);
const viewport = { width: Math.round((lines * 16) / 9), height: lines };

for (const [name, engine] of Object.entries(engines)) {
  if (only && only !== name && only !== 'all') continue;
  const out = `shots/out/${name}/foundation${lines === 1080 ? '' : `-${lines}`}`;
  mkdirSync(out, { recursive: true });
  const browser = await engine.launch();
  const page = await browser.newPage({ viewport });
  const errors = [];
  page.on('console', (message) => message.type() === 'error' && errors.push(message.text()));
  page.on('pageerror', (error) => errors.push(String(error)));
  await page.goto(`http://localhost:5180/foundation.html${process.env.WORLD ? `?world=${process.env.WORLD}` : ''}`, { waitUntil: 'networkidle' });
  await page.evaluate(() => document.fonts.ready.then(() => true));
  await page.waitForTimeout(900); // entrances
  await page.screenshot({ path: `${out}/sheet.png`, fullPage: true });
  const parts = await page.locator('main > section, main > .apart > section').all();
  for (const [at, part] of parts.entries()) {
    const title = at === 0 ? 'together' : (await part.locator('h2').first().innerText()).toLowerCase().replace(/[^a-z]+/g, '-');
    await part.screenshot({ path: `${out}/${at}-${title}.png` });
  }
  for (const [at, scene] of (await page.locator('.hud, .tiles').all()).entries()) {
    await scene.screenshot({ path: `${out}/hud-${at + 1}.png` });
  }
  await browser.close();
  console.log(`${name}: ${parts.length} parts in ${out}${errors.length ? `\n  errors:\n  ${errors.join('\n  ')}` : ''}`);
}
