// The harness's own input rules, tried on the Sleep/Wait menu (its pad is typed as keys) and on a HUD view.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

test('the keyboard reaches the page, and its answer reaches the game', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await page.keyboard.press('KeyD');
  await page.keyboard.press('KeyD');
  await page.keyboard.press('KeyE');
  expect(await said(stage)).toEqual(['ok|3']);
});

test('Escape ends the menu in the host, and F4 opens it again', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await page.keyboard.press('Escape');
  expect(await stage.harness((h) => h.isUp())).toBe(false);

  await page.keyboard.press('KeyE');
  expect(await said(stage), 'a closed menu hears no keys').toEqual([]);

  await page.keyboard.press('F4');
  expect(await stage.harness((h) => h.isUp())).toBe(true);
  expect(await stage.harness((h) => h.received('show').length)).toBe(2);
});

test('the pad is typed as keys: the d-pad and the stick step, A accepts', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await stage.harness((h) => {
    h.input.tap('dpadRight');
    h.input.tap('stickRight');
    h.input.tap('south');
  });
  expect(await said(stage)).toEqual(['ok|3']);
  expect(await page.evaluate(() => document.documentElement.dataset.mlInput)).toBe('gamepad');
});

test('the keyboard stands in for the pad after F2', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await page.keyboard.press('F2');
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('Space');
  expect(await said(stage)).toEqual(['ok|2']);
  expect(await page.evaluate(() => document.documentElement.dataset.mlInput)).toBe('gamepad');

  await page.keyboard.press('Backspace');
  expect(await stage.harness((h) => h.isUp()), 'B ends the menu').toBe(false);
});

test('a held direction repeats', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await stage.harness((h) => h.input.press('dpadRight'));
  await page.waitForTimeout(700);
  await stage.harness((h) => {
    h.input.release('dpadRight');
    h.input.tap('south');
  });
  const hours = Number((await said(stage))[0].split('|')[1]);
  expect(hours).toBeGreaterThan(3);
});

test('a game event reaches the page', async ({ page }) => {
  const stage = await openStage(page, 'sleep', 'typical');
  await expect(page.locator('.date')).toContainText('9:42 AM');
  await stage.harness((h) => h.event('clock'));
  await expect(page.locator('.date')).toContainText('9:43 AM');
});

test('a HUD view shows what the game sends and is hidden when it ends', async ({ page }) => {
  const stage = await openStage(page, 'subtitles', 'typical');
  await expect(stage.frame.getByText('I am sworn to carry your burdens.')).toBeVisible();
  await stage.harness((h) => h.event('next'));
  await expect(stage.frame.getByText('Honored to see you again, my Thane.')).toBeVisible();
  // The page lets the line go with its own fade, then says 'idle', and the view is hidden.
  await stage.harness((h) => h.event('over'));
  await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
});
