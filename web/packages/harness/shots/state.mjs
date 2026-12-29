// One state of one menu as a picture: the menu is opened on the stage in a scenario, the keys are pressed one
// after another, and what is on screen then goes into shots/out/<engine>/<menu>/<name>.png.
// Needs the harness running (npm run harness).
//   node shots/state.mjs <chromium|webkit|all> <menu> <name> <scenario> [keys] [backdrop] [1080|1440]
//   keys   key codes with commas between them: Digit3,KeyS,KeyE. "pad:" before one presses the pad's control, "event:" before one runs the scenario's event
//          in its place (pad:south, pad:dpadDown), and "wait:" waits that many milliseconds (wait:600).
import { chromium, webkit } from '@playwright/test';
import { mkdirSync } from 'node:fs';

const engines = { chromium, webkit };
const [only = 'chromium', menu, name, scenario, keys = '', backdrop = 'dungeon', lines = '1080'] = process.argv.slice(2);
if (!menu || !name || !scenario) throw new Error('usage: node shots/state.mjs <engine> <menu> <name> <scenario> [keys] [backdrop] [lines]');
const viewport = { width: Math.round((Number(lines) * 16) / 9), height: Number(lines) };

for (const [engineName, engine] of Object.entries(engines)) {
  if (only !== engineName && only !== 'all') continue;
  const out = `shots/out/${engineName}/${menu}`;
  mkdirSync(out, { recursive: true });
  const browser = await engine.launch();
  const page = await browser.newPage({ viewport });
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
  await page.waitForTimeout(500);
  await page.screenshot({ path: `${out}/${name}.png` });
  await browser.close();
  console.log(`${engineName}: ${out}/${name}.png${errors.length ? `\n  errors:\n  ${errors.join('\n  ')}` : ''}`);
}
