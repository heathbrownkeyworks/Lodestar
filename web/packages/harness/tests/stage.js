// What every test starts with: a menu on the stage, and what went wrong in the page while it was there.
import { readdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const fixturesDir = fileURLToPath(new URL('../fixtures/', import.meta.url));

// Every menu with its scenarios, read from the fixtures: [{ menu, scenarios: [{ id, knownDefect }] }]
export const menus = readdirSync(fixturesDir)
  .filter((file) => file.endsWith('.json'))
  .map((file) => {
    const fixture = JSON.parse(readFileSync(fixturesDir + file, 'utf8'));
    const scenarios = Object.entries(fixture.scenarios).map(([id, scenario]) => ({ id, knownDefect: scenario.knownDefect }));
    return { menu: file.replace(/\.json$/, ''), scenarios };
  });

// Opens the stage and waits until the page has drawn. Returns { errors, harness(fn, arg), frame }:
//   errors      what the page logged as errors or threw, so far
//   harness     runs fn(window.__harness, arg) where the page is, and returns what it returns
//   frame       where the page's own elements are (a view smaller than the screen is in a frame of its own)
export async function openStage(page, menu, scenario, options = {}) {
  const errors = [];
  page.on('console', (message) => {
    if (message.type() === 'error') errors.push(message.text());
  });
  page.on('pageerror', (error) => errors.push(String(error)));

  await page.goto(`/stage.html?${new URLSearchParams({ menu, scenario, ...options })}`);
  await page.waitForFunction(() => window.__harness?.ready);
  await page.evaluate(() => window.__harness.ready);
  const framed = await page.locator('iframe.harness-view').count();
  const handle = await page.evaluateHandle(() => window.__harness);
  return {
    errors,
    frame: framed ? page.frameLocator('iframe.harness-view') : page,
    harness: (fn, arg) => handle.evaluate(fn, arg),
  };
}

// The page's messages to its menu's code, oldest first, without the shell's own 'painted'.
export const said = (stage) => stage.harness((h) => h.sent('menu').filter((text) => !text.startsWith('painted|')));
