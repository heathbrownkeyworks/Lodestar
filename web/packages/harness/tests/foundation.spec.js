// The core components behave: on the foundation sheet, with the mouse and the keys, in both engines.
import { expect, test } from '@playwright/test';

let errors;
test.beforeEach(async ({ page }) => {
  errors = [];
  page.on('console', (message) => message.type() === 'error' && errors.push(message.text()));
  page.on('pageerror', (error) => errors.push(String(error)));
  await page.goto('/foundation.html', { waitUntil: 'networkidle' });
  await page.evaluate(() => document.fonts.ready.then(() => true));
});
test.afterEach(() => expect(errors).toEqual([]));

const chosen = (list) => list.getByRole('option', { selected: true });

test('a list moves its chosen row with the keys and keeps it in view', async ({ page }) => {
  const quests = page.getByRole('listbox', { name: 'Quests' });
  await expect(chosen(quests)).toContainText('A Blade for the Companions');
  await page.keyboard.press('ArrowDown');
  await expect(chosen(quests)).toContainText('What the Draugr Guard');

  // To the end of a list longer than its window: the last row is drawn, chosen and inside the window.
  await page.keyboard.press('End');
  await expect(chosen(quests)).toContainText('The Last Quest in the List');
  await page.waitForTimeout(300);
  const frame = await quests.boundingBox();
  const row = await chosen(quests).boundingBox();
  expect(row.y).toBeGreaterThanOrEqual(frame.y - 1);
  expect(row.y + row.height).toBeLessThanOrEqual(frame.y + frame.height + 1);

  // Down from the last row goes round to the first.
  await page.keyboard.press('ArrowDown');
  await expect(chosen(quests)).toContainText('The Ledger of Jarl Hrolfgar');
});

test('a list draws only the rows near its window', async ({ page }) => {
  const quests = page.getByRole('listbox', { name: 'Quests' });
  const drawn = await quests.getByRole('option').count();
  expect(drawn).toBeGreaterThan(10);
  expect(drawn).toBeLessThan(26); // of 28
});

test('the mouse chooses the row it is on, and the wheel scrolls the list under it', async ({ page }) => {
  const quests = page.getByRole('listbox', { name: 'Quests' });
  const frame = await quests.boundingBox();
  await page.mouse.move(frame.x + 200, frame.y + 20);
  await page.mouse.move(frame.x + 210, frame.y + 24);
  await expect(chosen(quests)).toContainText('The Ledger of Jarl Hrolfgar');
  await page.mouse.wheel(0, 100);
  await expect(chosen(quests)).not.toContainText('The Ledger of Jarl Hrolfgar');
});

test('tabs, a slider, a switch and a choice answer the mouse', async ({ page }) => {
  // The sheet has two bars with these tabs: the second is the one that starts on Weapons.
  const apparel = page.getByRole('tab', { name: 'Apparel' }).last();
  const weapons = page.getByRole('tab', { name: 'Weapons' }).last();
  await expect(weapons).toHaveAttribute('aria-selected', 'true');
  await apparel.click();
  await expect(apparel).toHaveAttribute('aria-selected', 'true');
  await expect(weapons).toHaveAttribute('aria-selected', 'false');

  const volume = page.getByRole('slider', { name: 'Master volume' });
  await expect(volume).toHaveAttribute('aria-valuenow', '65');
  const box = await volume.boundingBox();
  await volume.click({ position: { x: box.width * 0.25, y: box.height / 2 } });
  const now = Number(await volume.getAttribute('aria-valuenow'));
  expect(now).toBeGreaterThan(15);
  expect(now).toBeLessThan(35);

  const subtitles = page.getByRole('switch', { name: 'Dialogue subtitles' });
  await expect(subtitles).toHaveAttribute('aria-checked', 'true');
  await subtitles.click();
  await expect(subtitles).toHaveAttribute('aria-checked', 'false');
  await expect(subtitles).toContainText('Off');

  const difficulty = page.getByRole('group', { name: 'Difficulty' }).last();
  await expect(difficulty).toContainText('Adept');
  await difficulty.getByRole('button', { name: 'Next' }).click();
  await expect(difficulty).toContainText('Expert');
});

test('the pointer chooses a dialog button', async ({ page }) => {
  const dialog = page.getByRole('dialog', { name: 'Load this save?' });
  await dialog.getByRole('button', { name: 'Cancel' }).hover();
  await expect(dialog.getByRole('button', { name: 'Cancel' })).toHaveClass(/selected/);
  await expect(dialog.getByRole('button', { name: 'Load' })).not.toHaveClass(/selected/);
});

test('hints show the keys, and the pad once it was used', async ({ page }) => {
  const foot = page.locator('.together footer');
  await expect(foot.getByText('Tab', { exact: true })).toBeVisible();
  await page.evaluate(() => (document.documentElement.dataset.mlInput = 'gamepad'));
  await expect(foot.getByText('Tab', { exact: true })).toBeHidden();
  await expect(foot.getByText('B', { exact: true })).toBeVisible();
});

test('the compass draws what lies ahead and nothing behind', async ({ page }) => {
  // The first HUD screen faces a little east of north, the second a little west of south.
  const road = page.locator('.hud').nth(0).locator('.compass');
  const fight = page.locator('.hud').nth(1).locator('.compass');
  await expect(road.locator('.letter')).toHaveText(['N', 'E']);
  await expect(fight.locator('.letter')).toHaveText(['S', 'W']);
  await expect(fight.locator('.foe')).toHaveCount(3);

  // North is left of the middle when the player faces east of it.
  const strip = await road.boundingBox();
  const north = await road.locator('.letter.north').boundingBox();
  expect(north.x + north.width / 2).toBeLessThan(strip.x + strip.width / 2);
});

test('the prompt at the crosshair shows the key, and the pad once it was used', async ({ page }) => {
  const prompt = page.locator('.hud').nth(0).locator('.prompt');
  await expect(prompt).toContainText('Lydia');
  await expect(prompt.getByText('E', { exact: true })).toBeVisible();
  await page.evaluate(() => (document.documentElement.dataset.mlInput = 'gamepad'));
  await expect(prompt.getByText('E', { exact: true })).toBeHidden();
  await expect(prompt.getByText('A', { exact: true })).toBeVisible();
});
