// The demo page as a gallery: every element the kit defines, in its main states, and the page's own keys.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';

// The tags the kit defines, read from the wrappers it imports so a new element cannot be left out of the page.
const tags = [...readFileSync(new URL('../src/elements.js', import.meta.url), 'utf8').matchAll(/import '\.\/(\w+)\.ce\.svelte'/g)].map(
  ([, name]) => 'ls-' + name.replace(/([a-z])([A-Z])/g, '$1-$2').toLowerCase(),
);

test('the gallery logs no error and shows every tag', async ({ page }) => {
  const problems = [];
  page.on('console', (message) => message.type() === 'error' && problems.push(message.text()));
  page.on('pageerror', (error) => problems.push(error.message));
  await page.goto('/demo/index.html', { waitUntil: 'load' });
  // A toast goes by itself and a text entry takes the keys when it is added, so the page adds them on buttons.
  await page.locator('#show-toast').click();
  await page.locator('#ask-name').click();
  expect(tags.length).toBeGreaterThan(25);
  const missing = await page.evaluate((all) => all.filter((tag) => !document.querySelector(tag)), tags);
  expect(missing).toEqual([]);
  expect(problems).toEqual([]);
});

test('Up and Down move a selected ring through the controls', async ({ page }) => {
  await page.goto('/demo/index.html', { waitUntil: 'load' });
  const selected = () => page.evaluate(() => [...document.querySelectorAll('[data-gallery-selected]')].map((element) => element.id || element.tagName));
  await page.keyboard.press('ArrowDown');
  const first = await selected();
  expect(first).toHaveLength(1);
  await page.keyboard.press('ArrowDown');
  const second = await selected();
  expect(second).toHaveLength(1);
  expect(second).not.toEqual(first);
  await page.keyboard.press('ArrowUp');
  expect(await selected()).toEqual(first);
});

test('walking the ring through every stop and back changes no control', async ({ page }) => {
  await page.goto('/demo/index.html', { waitUntil: 'load' });
  const state = () =>
    page.evaluate(() =>
      [...document.querySelectorAll('[data-nav]')].map((element) => [element.id || element.tagName, element.getAttribute('selected'), element.value ?? null, element.checked ?? null]),
    );
  const stops = await page.evaluate(() => document.querySelectorAll('[data-nav]').length);
  // Compare everything but the ring itself, which is a boolean `selected` on one stop at a time.
  const quiet = async () => (await state()).map(([id, , value, checked]) => [id, value, checked]);
  const before = await quiet();
  for (let i = 0; i < stops; i++) await page.keyboard.press('ArrowDown');
  for (let i = 0; i < stops; i++) await page.keyboard.press('ArrowUp');
  expect(await quiet()).toEqual(before);
  // The tab bar's chosen tab is its `selected`, and it is not a stop.
  await expect(page.locator('#tabs')).toHaveAttribute('selected', 'weapons');
  expect(await page.evaluate(() => document.querySelector('#tabs').hasAttribute('data-nav'))).toBe(false);
});
