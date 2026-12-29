// The character menu's Presets mode on its stand-in: the library and what a file holds, loading (asked first
// only when the page has changes), saving under a typed name, and replacing a file only once the player says so.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const sinceStart = async (stage, from) => (await said(stage)).slice(from);

async function openPresets(page, scenario = 'typical') {
  const stage = await openStage(page, 'racemenu', scenario);
  await stage.frame.locator('.topnav .group', { hasText: /Workshop/i }).click();
  await stage.frame.getByRole('tab', { name: 'Presets' }).click();
  await expect(stage.frame.locator('.library [role=option]').first()).toBeVisible();
  return stage;
}

const detail = (stage) => stage.frame.locator('.card');
const current = (stage) => stage.frame.locator('.library [role=option][aria-selected=true]');

test('asks for the list, then for what the chosen file holds', async ({ page }) => {
  const stage = await openPresets(page);
  await expect.poll(() => said(stage)).toContain('presets');
  await expect.poll(() => said(stage)).toContain('preset|Heath - Nord Warrior.jslot');
  await expect(detail(stage).locator('h2')).toHaveText('Heath - Nord Warrior');
  await expect(detail(stage)).toContainText('185');
  await expect(detail(stage)).toContainText('Northborn Beards.esp');
  expect(stage.errors).toEqual([]);
});

test('a file that needs a missing plugin says so in the loss colour', async ({ page }) => {
  const stage = await openPresets(page);
  await page.keyboard.press('KeyS');
  await page.keyboard.press('KeyS');
  await page.keyboard.press('KeyS');
  await expect(current(stage)).toContainText('Visions - Torvald');
  await expect(detail(stage).locator('.warning')).toContainText('not loaded');
  await expect(detail(stage).locator('.mods li.lost')).toContainText('SG Hair Pack 2017.esp');
});

test('accept loads at once when nothing was changed, and the row is marked', async ({ page }) => {
  const stage = await openPresets(page);
  const from = (await said(stage)).length;
  await page.keyboard.press('KeyE');
  await expect.poll(() => sinceStart(stage, from)).toContain('load|Heath - Nord Warrior.jslot');
  await expect(stage.frame.locator('.notice')).toContainText('Loaded');
  await expect(current(stage).locator('.row.ice')).toHaveCount(1);
});

test('with changes made, loading asks first and Back sends nothing', async ({ page }) => {
  const stage = await openStage(page, 'racemenu', 'typical');
  await stage.frame.getByRole('tab', { name: 'FACE' }).click();
  await page.keyboard.press('KeyD');
  await stage.frame.locator('.topnav .group', { hasText: /Workshop/i }).click();
  await stage.frame.getByRole('tab', { name: 'Presets' }).click();
  await expect(stage.frame.locator('.library [role=option]').first()).toBeVisible();
  const from = (await said(stage)).length;
  await page.keyboard.press('KeyE');
  await expect(stage.frame.locator('[role=dialog]')).toContainText('Loading replaces the current look');
  await page.keyboard.press('KeyD');
  await page.keyboard.press('KeyE');
  await expect(stage.frame.locator('[role=dialog]')).toHaveCount(0);
  expect((await sinceStart(stage, from)).filter((text) => text.startsWith('load|'))).toEqual([]);
});

test('clicking Back and Load it on the preset confirmation dialog works with the mouse', async ({ page }) => {
  const stage = await openPresets(page);
  await page.keyboard.press('KeyE');
  await expect(stage.frame.locator('.notice')).toContainText('Loaded');

  // Make a change on another tab, then come back and try to reload the same preset.
  await stage.frame.locator('.topnav .group', { hasText: /Character/i }).click();
  await stage.frame.getByRole('tab', { name: 'HAIR' }).click();
  await page.keyboard.press('KeyD');
  await stage.frame.locator('.topnav .group', { hasText: /Workshop/i }).click();
  await stage.frame.getByRole('tab', { name: 'Presets' }).click();
  await expect(stage.frame.locator('.library [role=option]').first()).toBeVisible();

  const from = (await said(stage)).length;
  await detail(stage).locator('button', { hasText: 'Load preset' }).click();
  const dialog = stage.frame.locator('[role=dialog]');
  await expect(dialog).toContainText('Loading replaces the current look');

  // Clicking Back must close the dialog without loading or clicking through to the list behind it.
  await dialog.locator('button', { hasText: 'Back' }).click();
  await expect(dialog).toHaveCount(0);
  expect((await sinceStart(stage, from)).filter((text) => text.startsWith('load|'))).toEqual([]);
  await expect(current(stage)).toContainText('Heath - Nord Warrior');

  // Open the confirmation again and click Load it with the mouse.
  await detail(stage).locator('button', { hasText: 'Load preset' }).click();
  await expect(dialog).toBeVisible();
  await dialog.locator('button', { hasText: 'Load it' }).click();
  await expect(dialog).toHaveCount(0);
  await expect.poll(() => sinceStart(stage, from)).toContain('load|Heath - Nord Warrior.jslot');
  await expect(stage.frame.locator('.notice')).toContainText('Loaded');
});

test('saving a name already there asks before replacing it', async ({ page }) => {
  const stage = await openPresets(page);
  await stage.frame.locator('.library .foot button', { hasText: 'Save current look' }).click();
  const field = stage.frame.locator('input.entry');
  await expect(field).toBeFocused();
  await field.fill('Heath - Grey Beard');
  const from = (await said(stage)).length;
  await page.keyboard.press('Enter');
  await expect(stage.frame.locator('[role=dialog]', { hasText: 'Replacing it cannot be undone' })).toBeVisible();
  expect(await sinceStart(stage, from)).toEqual(['save|0|Heath - Grey Beard']);
  await page.keyboard.press('ArrowLeft');
  await page.keyboard.press('Enter');
  await expect.poll(() => sinceStart(stage, from)).toContain('save|1|Heath - Grey Beard');
  await expect(stage.frame.locator('.notice')).toContainText('Replaced');
  await expect(current(stage)).toContainText('Heath - Grey Beard');
});

test('a name a file cannot have is refused on the page', async ({ page }) => {
  const stage = await openPresets(page);
  await stage.frame.locator('.library .foot button', { hasText: 'Save current look' }).click();
  await stage.frame.locator('input.entry').fill('A/B');
  const from = (await said(stage)).length;
  await page.keyboard.press('Enter');
  await expect(stage.frame.locator('.refused')).toBeVisible();
  expect(await sinceStart(stage, from)).toEqual([]);
});

test('an empty library says where presets live', async ({ page }) => {
  const stage = await openStage(page, 'racemenu', 'vanilla');
  await stage.frame.locator('.topnav .group', { hasText: /Workshop/i }).click();
  await stage.frame.getByRole('tab', { name: 'Presets' }).click();
  await expect(stage.frame.locator('.library')).toContainText('No presets yet');
  await expect(stage.frame.locator('.library')).toContainText('CharGen\\Presets');
});
