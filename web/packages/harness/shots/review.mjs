// A menu's review: every state in shots/states/<menu>.json as a picture, and the pictures side by side on
// sheets. Needs the harness running (npm run harness).
//   node shots/review.mjs <menu> [chromium|webkit|all] [state]
// A state is { name, scenario, keys, backdrop, sizes }: keys as shots/state.mjs takes them, and "event:<id>" for
// one of the scenario's events (what the game does by itself); sizes the screens it is taken at (['1080'] when
// left out; '1440' and 'wide' are the others).
// Pictures go to shots/out/<engine>/<menu>/review/<name>-<size>.png, the sheets to
// shots/out/review/<menu>-<engine>-<size>.png.
import { chromium, webkit } from '@playwright/test';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';

const engines = { chromium, webkit };
const sizes = { 1080: { width: 1920, height: 1080 }, 1440: { width: 2560, height: 1440 }, wide: { width: 3440, height: 1440 } };
const [menu, only = 'all', one] = process.argv.slice(2); // one: a state's name, to take it alone
if (!menu) throw new Error('usage: node shots/review.mjs <menu> [engine]');
const here = fileURLToPath(new URL('./', import.meta.url));
const states = JSON.parse(readFileSync(`${here}states/${menu}.json`, 'utf8')).filter((state) => !one || state.name === one);
mkdirSync(`${here}out/review`, { recursive: true });

for (const [engineName, engine] of Object.entries(engines)) {
  if (only !== engineName && only !== 'all') continue;
  const out = `${here}out/${engineName}/${menu}/review`;
  if (!one) rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  const browser = await engine.launch();
  const taken = {}; // size: the names taken at it
  for (const { name, scenario, keys = '', backdrop = 'dungeon', sizes: at = ['1080'] } of states) {
    for (const size of at) {
      const page = await browser.newPage({ viewport: sizes[size] });
      const errors = [];
      page.on('console', (message) => message.type() === 'error' && errors.push(message.text()));
      page.on('pageerror', (error) => errors.push(String(error)));
      await page.goto(`http://localhost:${process.env.HARNESS_PORT ?? 5180}/stage.html?${new URLSearchParams({ menu, scenario, backdrop })}`);
      await page.waitForFunction(() => window.__harness?.ready);
      await page.evaluate(() => window.__harness.ready);
      await page.evaluate(() => document.fonts.ready.then(() => true));
      await page.waitForTimeout(500);
      for (const key of keys.split(',').filter(Boolean)) {
        if (key.startsWith('wait:')) await page.waitForTimeout(Number(key.slice(5)));
        else if (key.startsWith('pad:')) await page.evaluate((control) => window.__harness.input.tap(control), key.slice(4));
        else if (key.startsWith('event:')) await page.evaluate((id) => window.__harness.event(id), key.slice(6));
        else await page.keyboard.press(key);
        await page.waitForTimeout(120);
      }
      await page.waitForTimeout(900); // what the last key set moving has come to rest
      await page.screenshot({ path: `${out}/${name}-${size}.png` });
      await page.close();
      (taken[size] ??= []).push(name);
      if (errors.length) console.log(`${engineName} ${name} ${size}: errors\n  ${errors.join('\n  ')}`);
    }
  }
  await browser.close();

  // The sheets: three pictures to a row, each with its name under it.
  const sheets = await chromium.launch();
  const sheet = await sheets.newPage({ viewport: { width: 2920, height: 600 } });
  for (const [size, names] of Object.entries(taken)) {
    const cells = names
      .map((name) => `<figure><img src="${pathToFileURL(`${out}/${name}-${size}.png`)}"><figcaption>${name}</figcaption></figure>`)
      .join('');
    const html = `<style>body{margin:0;padding:8px;background:#333;font:18px sans-serif;color:#fff;display:flex;flex-wrap:wrap}
      figure{margin:4px;width:${size === 'wide' ? 1444 : 960}px}img{display:block;width:100%}figcaption{padding:4px 0 8px}</style>${cells}`;
    writeFileSync(`${here}out/review/_page.html`, html);
    await sheet.goto(String(pathToFileURL(`${here}out/review/_page.html`)));
    await sheet.screenshot({ path: `${here}out/review/${menu}-${engineName}-${size}.png`, fullPage: true });
  }
  await sheets.close();
  console.log(`${engineName}: ${Object.values(taken).flat().length} pictures in ${out}`);
}
