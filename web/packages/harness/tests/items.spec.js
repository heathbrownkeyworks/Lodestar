// What the item menus' page does on its own with the game's list: its categories, its two sides, and what it
// makes of untidy items. What each menu says to the game is in that menu's own spec.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const listed = (stage) =>
  stage.harness((h) => {
    const updates = h.received('update');
    for (let at = updates.length - 1; at >= 0; at -= 1) {
      const { items } = JSON.parse(updates[at]);
      if (items) return items;
    }
    return null;
  });

async function selected(stage) {
  const index = await stage.harness((h) => Number(h.sent('menu').findLast((text) => text.startsWith('select|'))?.slice(7) ?? -1));
  return (await listed(stage))?.find((row) => row.index === index) ?? null;
}

const acts = async (stage) => (await said(stage)).filter((text) => text !== 'items' && !text.startsWith('select|'));

async function open(page, menu, scenario) {
  const stage = await openStage(page, menu, scenario);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

const kinds = (page) => page.locator('.kinds [role=tab]');
const kind = (page) => page.locator('.kinds [role=tab][aria-selected=true]');
const rows = (page) => page.getByRole('option');

// The game's filter flags, as the fixtures have them.
const WEAPONS = 0x2;
const OTHER_SIDE = 10;

test.describe('item menus: categories', () => {
  test('the inventory starts on All, with a category for each kind of thing carried', async ({ page }) => {
    await open(page, 'inventory', 'typical');
    await expect(kind(page)).toHaveText('All');
    await expect(kinds(page)).toHaveText(['All', 'Favorites', 'Weapons', 'Apparel', 'Potions', 'Scrolls', 'Food', 'Ingredients', 'Books', 'Keys', 'Misc']);
  });

  test('a category nothing is in is not shown', async ({ page }) => {
    await open(page, 'inventory', 'fresh');
    await expect(kinds(page)).toHaveText(['All', 'Weapons', 'Apparel', 'Potions', 'Keys', 'Misc']);
  });

  test('right and left step through the categories, round and round, and the game is told the selection only', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('Favorites');
    expect((await selected(stage)).favorite).toBe(true);
    await page.keyboard.press('ArrowRight');
    await expect(kind(page)).toHaveText('Weapons');
    expect((await selected(stage)).filter & WEAPONS).toBeTruthy();
    await stage.harness((h) => h.input.tap('dpadRight'));
    await expect(kind(page)).toHaveText('Apparel');
    await stage.harness((h) => h.input.tap('stickLeft'));
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await expect(kind(page)).toHaveText('All');
    await page.keyboard.press('ArrowLeft');
    await expect(kind(page)).toHaveText('Misc');
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('All');
    expect(await acts(stage)).toEqual([]);
  });

  test('a category lists its own items only, and up and down stay in it', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyD');
    const weapons = (await listed(stage)).filter((row) => row.filter & WEAPONS);
    for (let step = 0; step < weapons.length + 2; step += 1) {
      expect((await selected(stage)).filter & WEAPONS, `step ${step}`).toBeTruthy();
      await page.keyboard.press('KeyS');
    }
    await expect(rows(page)).toHaveCount(weapons.length);
  });

  test('the mouse picks a category', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await page.getByRole('tab', { name: 'Books' }).click();
    await expect(kind(page)).toHaveText('Books');
    expect((await selected(stage)).type).toBe(27);
    expect(await acts(stage)).toEqual([]);
  });

  test('a category the last item of which is gone gives way to All', async ({ page }) => {
    const stage = await open(page, 'inventory', 'fresh');
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('Weapons');
    const sword = await selected(stage);
    expect(sword.text).toBe('Iron Sword');
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual([`drop|${sword.index}|1`]);
    await expect(kind(page)).toHaveText('All');
    await expect(kinds(page)).toHaveText(['All', 'Apparel', 'Potions', 'Keys', 'Misc']);
    expect(await selected(stage)).not.toBeNull();
  });

  test('the page comes back up on the category it was left on', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('Favorites');
    await stage.harness((h) => h.event('closes'));
    await stage.harness((h) => h.open());
    await expect(kind(page)).toHaveText('Favorites');
  });

  test('an empty list has no categories to step through', async ({ page }) => {
    const stage = await open(page, 'inventory', 'empty');
    await expect(kinds(page)).toHaveCount(0);
    const before = await said(stage);
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyA');
    expect(await said(stage)).toEqual(before);
  });

  test('magic is listed by school, shouts, powers and effects', async ({ page }) => {
    const stage = await open(page, 'magic', 'typical');
    await expect(kinds(page)).toHaveText(['All', 'Favorites', 'Alteration', 'Illusion', 'Destruction', 'Conjuration', 'Restoration', 'Shouts', 'Powers', 'Effects']);
    await page.getByRole('tab', { name: 'Shouts' }).click();
    expect((await selected(stage)).type).toBe(119);
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('Powers');
    await expect(rows(page)).toHaveCount(3);
  });

  test('each side of a container has its own categories, and turning sides goes back to All', async ({ page }) => {
    const stage = await open(page, 'container', 'typical');
    await expect(kinds(page)).toHaveText(['All', 'Weapons', 'Apparel', 'Potions', 'Food', 'Keys', 'Misc']);
    await page.keyboard.press('KeyD');
    await expect(kind(page)).toHaveText('Weapons');
    const theirs = await selected(stage);
    expect(theirs.mine).toBe(false);
    expect(theirs.filter & (WEAPONS << OTHER_SIDE), 'the flags of the other side are ten bits up').toBeTruthy();
    await expect(rows(page)).toHaveCount(2);

    await page.keyboard.press('KeyQ');
    await expect(kind(page)).toHaveText('All');
    expect((await selected(stage)).mine).toBe(true);
    await expect(kinds(page)).toHaveCount(11);
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyD');
    const mine = await selected(stage);
    expect(mine.mine).toBe(true);
    expect(mine.filter & WEAPONS).toBeTruthy();
    expect(await acts(stage)).toEqual([]);
  });

  test('the mouse turns sides on their tabs', async ({ page }) => {
    const stage = await open(page, 'barter', 'typical');
    await page.locator('.sides').getByRole('tab', { name: 'Carried' }).click();
    expect((await selected(stage)).mine).toBe(true);
    await page.locator('.sides').getByRole('tab', { name: 'Belethor' }).click();
    expect((await selected(stage)).mine).toBe(false);
    expect(await acts(stage)).toEqual([]);
  });

  test('accept in a category acts on the item selected there', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await page.getByRole('tab', { name: 'Potions' }).click();
    const potion = await selected(stage);
    expect(potion.type).toBe(46);
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${potion.index}|-1`]);
  });
});

test.describe('item menus: untidy items', () => {
  test('an item with no name is drawn as Unnamed, and figures have their thousands apart', async ({ page }) => {
    const stage = await open(page, 'inventory', 'stress');
    // Sorted by the name it is shown with, under U.
    const unnamed = (await listed(stage)).find((row) => !row.text.trim());
    await page.keyboard.press('Space');
    await page.keyboard.type('Unnamed');
    await expect(page.getByRole('option', { selected: true })).toContainText('Unnamed');
    expect((await selected(stage)).index).toBe(unnamed.index);
    await page.keyboard.press('Escape');
    await page.getByRole('tab', { name: 'Misc' }).click();
    for (let step = 0; step < 400; step += 1) {
      if ((await selected(stage)).text === 'Worth everything') break;
      await page.keyboard.press('KeyW');
    }
    const row = page.getByRole('option', { selected: true });
    await expect(row).toContainText('Worth everything');
    await expect(row).toContainText('2,147,483,647');
  });

  test('a long name stays on one line of its row, and the row is no wider than the list', async ({ page }) => {
    const stage = await open(page, 'container', 'stress');
    for (let step = 0; step < 6; step += 1) await page.keyboard.press('KeyS');
    const list = await page.getByRole('listbox').boundingBox();
    for (const row of await rows(page).all()) {
      const box = await row.boundingBox();
      if (!box) continue;
      expect(box.x + box.width).toBeLessThanOrEqual(list.x + list.width + 1);
      expect(box.height).toBeLessThan(70);
    }
    expect(stage.errors).toEqual([]);
  });

  test('a very long title leaves the tabs and the list inside the plate', async ({ page }) => {
    await open(page, 'container', 'stress');
    const plate = await page.locator('.list').first().boundingBox();
    for (const part of ['.sides [role=tablist]', '.kinds [role=tablist]']) {
      const box = await page.locator(part).boundingBox();
      expect(box.x, part).toBeGreaterThanOrEqual(plate.x);
      expect(box.x + box.width, part).toBeLessThanOrEqual(plate.x + plate.width);
    }
  });

  test('ItemCard renders themed LoreBox paragraphs when card.lore is present and omits them on brief comparison cards', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    await expect(page.locator('.card:not(.versus) .itemcard .lore')).toHaveCount(0);
    await stage.harness((h) => h.event('attachLore'));
    const lore = page.locator('.card:not(.versus) .itemcard .lore');
    await expect(lore).toBeVisible();
    await expect(lore.locator('.lore-cap')).toHaveText('Lore');
    await expect(lore.locator('.lore-para')).toHaveCount(2);
    await expect(lore.locator('.lore-para').first()).toContainText("Lorkhan's crystallized blood");
    await expect(page.locator('.card.versus .itemcard .lore')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });
});
