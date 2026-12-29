// Quick loot on the stage: the panel by the crosshair for a container or a body, what it shows, when it does not
// show, the selection, the sort orders and taking. docs/contracts/quickloot.md.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

// What the page was sent on 'quickloot', the empty texts that hide it included.
const received = (stage) => stage.harness((h) => h.received('quickloot'));
const states = async (stage) => (await received(stage)).filter(Boolean).map((text) => JSON.parse(text));
const last = async (stage) => (await states(stage)).at(-1);
const event = (stage, id) => stage.harness((h, id) => h.event(id), id);
// What the page said to the plugin.
const said = (stage) => stage.harness((h) => h.sent('lootselect'));

test.describe('quickloot', () => {
  test('typical: the page is sent the Thief Cache and shows its title and every item\'s name', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    const first = (await states(stage))[0];
    expect(first.title).toBe('Thief Cache');
    expect(first.items).toHaveLength(7);
    await expect(stage.frame.getByText('Thief Cache', { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('Iron Arrow', { exact: false }).first()).toBeVisible();
    await expect(stage.frame.getByText('Aquamarine', { exact: false }).first()).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('the panel goes when the player looks away and comes back with the same target', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    const id = (await last(stage)).id;
    await event(stage, 'lookAway');
    expect((await received(stage)).at(-1)).toBe('');
    await expect(stage.frame.getByText('Thief Cache', { exact: true })).toHaveCount(0);
    await event(stage, 'lookBack');
    expect((await last(stage)).id).toBe(id);
    await expect(stage.frame.getByText('Thief Cache', { exact: true })).toBeVisible();
  });

  for (const scenario of ['locked', 'combat', 'dragon', 'emptyHidden']) {
    test(`it does not show: ${scenario}`, async ({ page }) => {
      const stage = await openStage(page, 'quickloot', scenario);
      expect(await states(stage)).toEqual([]);
    });
  }

  test('switched off, it never shows', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'disabled');
    await event(stage, 'lookAway');
    await event(stage, 'lookBack');
    await event(stage, 'newTarget');
    expect(await states(stage)).toEqual([]);
  });

  test('a locked chest shows once it is unlocked', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'locked');
    await event(stage, 'unlock');
    expect((await last(stage)).title).toBe('Strongbox');
  });

  // ---- The panel's look ----

  const row = (stage, name) => stage.frame.getByRole('listitem').filter({ hasText: name });
  const cell = (stage, name, column) => row(stage, name).locator(`[data-part="${column}"]`);
  const panel = (stage, title) => stage.frame.getByRole('region', { name: title });

  test('columns: the dagger reads 1507, 5.5 and 274, and the arrows 1 with no weight', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await expect(stage.frame.getByText('VAL', { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('V/W', { exact: true })).toBeVisible();
    await expect(cell(stage, 'Dragonbone Dagger', 'value')).toHaveText('1507');
    await expect(cell(stage, 'Dragonbone Dagger', 'weight')).toHaveText('5.5');
    await expect(cell(stage, 'Dragonbone Dagger', 'ratio')).toHaveText('274');
    await expect(cell(stage, 'Iron Arrow', 'value')).toHaveText('1');
    await expect(cell(stage, 'Iron Arrow', 'weight')).toHaveText('–');
    await expect(cell(stage, 'Iron Arrow', 'ratio')).toHaveText('–');
    await expect(row(stage, 'Iron Arrow')).toContainText('(10)');
  });

  test("columns 'vw' has no V/W, and 'none' no numbers at all", async ({ page }) => {
    let stage = await openStage(page, 'quickloot', 'columnsVw');
    await expect(stage.frame.getByText('WGT', { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('V/W', { exact: true })).toHaveCount(0);
    stage = await openStage(page, 'quickloot', 'columnsNone');
    await expect(stage.frame.getByText('VAL', { exact: true })).toHaveCount(0);
    await expect(cell(stage, 'Dragonbone Dagger', 'value')).toHaveCount(0);
  });

  test('stress: a long name ends in an ellipsis and the value column stays in line', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'stress');
    const lefts = await stage.frame.locator('[data-part="value"]').evaluateAll((cells) => cells.map((c) => Math.round(c.getBoundingClientRect().right)));
    expect(new Set(lefts).size).toBe(1);
    const cut = await stage.frame.locator('[data-part="label"]').evaluateAll((labels) => labels.some((l) => l.scrollWidth > l.clientWidth && getComputedStyle(l).textOverflow === 'ellipsis'));
    expect(cut).toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('maxRows 7 shows seven rows of 200 and says there are more below', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'stress');
    await expect(stage.frame.getByRole('listitem')).toHaveCount(7);
    await expect(stage.frame.getByLabel('More below')).toBeVisible();
    await expect(stage.frame.getByLabel('More above')).toHaveCount(0);
  });

  test('minRows 4 keeps four rows of room for two items', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'fewRows');
    const one = await stage.frame.getByRole('listitem').first().boundingBox();
    const list = await stage.frame.getByRole('list').boundingBox();
    expect(Math.abs(list.height - one.height * 4)).toBeLessThanOrEqual(2);
  });

  test('the carry weight reads now / most under the list', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await expect(stage.frame.getByText('132 / 1387', { exact: true })).toBeVisible();
  });

  test('the hints read Take, Take All and Search with E, R and Q', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    for (const [key, word] of [['E', 'Take'], ['R', 'Take All'], ['Q', 'Search']]) {
      await expect(stage.frame.getByText(word, { exact: true })).toBeVisible();
      await expect(stage.frame.getByText(key, { exact: true })).toBeVisible();
    }
  });

  test('steal: the hints read Steal, Steal All and Search, and every row is marked stolen', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'steal');
    for (const word of ['Steal', 'Steal All', 'Search']) await expect(stage.frame.getByText(word, { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('Take', { exact: true })).toHaveCount(0);
    await expect(row(stage, 'Steel Plate Armor').locator('img[src*="stolen"]')).toBeVisible();
  });

  test('empty: the panel reads Empty at 30% and offers only Search, on the activate key', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'empty');
    await expect(stage.frame.getByText('Empty', { exact: true })).toBeVisible();
    const opacity = await panel(stage, 'Barrel').evaluate((el) => Number(getComputedStyle(el).opacity));
    expect(opacity).toBeCloseTo(0.3, 2);
    await expect(stage.frame.getByText('Search', { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('E', { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('Take All', { exact: true })).toHaveCount(0);
  });

  test('pad: the hints show A, X and Back and no keyboard key', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'pad');
    for (const control of ['A', 'X', 'Back']) await expect(stage.frame.getByText(control, { exact: true })).toBeVisible();
    await expect(stage.frame.getByText('R', { exact: true })).toBeHidden();
  });

  test('anchored at the top right with no offset, the panel sits in the corner', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'topRight');
    const box = await panel(stage, 'Thief Cache').boundingBox();
    expect(Math.abs(box.x + box.width - 1920)).toBeLessThanOrEqual(2);
    expect(Math.abs(box.y)).toBeLessThanOrEqual(2);
  });

  test('by default the panel stands right of the crosshair, about the middle of the screen', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    const box = await panel(stage, 'Thief Cache').boundingBox();
    expect(box.x).toBeGreaterThan(960);
    expect(box.y).toBeLessThan(540);
    expect(box.y + box.height).toBeGreaterThan(540);
  });

  // ---- Selection, sorting and taking ----

  const names = (stage) => stage.frame.getByRole('listitem').locator('[data-part="label"]').allTextContents();
  const lastSelect = async (stage) => (await said(stage)).at(-1);
  const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
  const times = async (stage, id, n) => {
    for (let i = 0; i < n; i++) await event(stage, id);
  };
  // The Thief Cache in the default order: gold, then the most valuable. Item indexes as the fixture has them.
  const kCache = { septim: 1, dagger: 4, aquamarine: 6, garnet: 5, dragonArrow: 3, lockpick: 2, ironArrow: 0 };

  test('the default order puts the Septims first, then the most valuable', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    expect(await names(stage)).toEqual(['Septim', 'Dragonbone Dagger of Stasis', 'Aquamarine', 'Flawless Garnet', 'Dragonbone Arrow', 'Lockpick', 'Iron Arrow']);
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.septim}`);
  });

  test('sorted by value per weight: the weightless first by name, then Aquamarine, Flawless Garnet and the dagger', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'sortRatio');
    expect(await names(stage)).toEqual(['Dragonbone Arrow', 'Iron Arrow', 'Lockpick', 'Septim', 'Aquamarine', 'Flawless Garnet', 'Dragonbone Dagger of Stasis']);
  });

  test('down twice then Take takes the third row, and the carry weight grows by its weight', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await times(stage, 'down', 2);
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.aquamarine}`);
    await expect(stage.frame.getByRole('listitem').nth(2)).toHaveAttribute('aria-current', 'true');
    await event(stage, 'take');
    const now = await last(stage);
    expect(now.items.map((item) => item.text)).not.toContain('Aquamarine');
    expect(now.carry.now).toBeCloseTo(132.1, 5);
    await expect(stage.frame.getByText('132 / 1387', { exact: true })).toBeVisible();
  });

  test('taking the last row selects the new last row', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await times(stage, 'down', 6);
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.ironArrow}`);
    await event(stage, 'take');
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.lockpick}`);
    await expect(stage.frame.getByRole('listitem').last()).toHaveAttribute('aria-current', 'true');
  });

  test('an item added keeps the same item selected', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await times(stage, 'down', 2);
    await event(stage, 'itemAdded');
    expect((await last(stage)).items.map((item) => item.text)).toContain('Ruby');
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.aquamarine}`);
  });

  test('a new target starts at its top row', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await times(stage, 'down', 3);
    await event(stage, 'newTarget');
    await expect(stage.frame.getByText('Sack', { exact: true })).toBeVisible();
    await expect(stage.frame.getByRole('listitem').first()).toHaveAttribute('aria-current', 'true');
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.septim}`);
  });

  test('up at the top and down at the bottom stay where they are', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await event(stage, 'up');
    await expect(stage.frame.getByRole('listitem').first()).toHaveAttribute('aria-current', 'true');
    await times(stage, 'down', 12);
    await expect(stage.frame.getByRole('listitem').last()).toHaveAttribute('aria-current', 'true');
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.ironArrow}`);
  });

  test('the list scrolls to keep the selection in view, and then says there are more above', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'stress');
    await times(stage, 'down', 9);
    await expect(stage.frame.getByRole('listitem')).toHaveCount(7);
    await expect(stage.frame.getByRole('listitem').last()).toHaveAttribute('aria-current', 'true');
    await expect(stage.frame.getByLabel('More above')).toBeVisible();
  });

  test('Take All empties it and the panel goes', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await event(stage, 'takeAll');
    expect((await received(stage)).at(-1)).toBe('');
    await expect(stage.frame.getByText('Thief Cache', { exact: true })).toHaveCount(0);
  });

  test('Take All with "show when empty" on: the panel reads Empty and nothing is selected', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'keepEmpty');
    await event(stage, 'takeAll');
    expect((await last(stage)).empty).toBe(true);
    await expect(stage.frame.getByText('Empty', { exact: true })).toBeVisible();
    await expect(stage.frame.getByRole('listitem')).toHaveCount(0);
  });

  test('Search hides the panel and the container menu opens', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await event(stage, 'search');
    expect((await received(stage)).at(-1)).toBe('');
    expect((await notes(stage)).some((note) => /opens the container menu/.test(note))).toBe(true);
  });

  test('on an empty panel Search is left to the game, and the panel stays', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'empty');
    await event(stage, 'search');
    expect((await received(stage)).at(-1)).not.toBe('');
    expect((await notes(stage)).some((note) => /opens the container menu/.test(note))).toBe(false);
  });

  test('steal: Take is a crime a witness would see', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'steal');
    await event(stage, 'take');
    expect((await notes(stage)).some((note) => /stolen, and a witness/.test(note))).toBe(true);
  });

  test('the sort setting changed while the panel is up keeps the same item selected', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await times(stage, 'down', 2);
    await event(stage, 'sortName');
    expect(await names(stage)).toEqual(['Aquamarine', 'Dragonbone Arrow', 'Dragonbone Dagger of Stasis', 'Flawless Garnet', 'Iron Arrow', 'Lockpick', 'Septim']);
    await expect(stage.frame.getByRole('listitem').first()).toHaveAttribute('aria-current', 'true');
    await expect.poll(() => lastSelect(stage)).toBe(`select|${kCache.aquamarine}`);
  });

  test("the panel is set in Lodestar's font", async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    const font = await panel(stage, 'Thief Cache').evaluate((el) => getComputedStyle(el).fontFamily);
    expect(font).toMatch(/Jost/);
  });

  test('the page reports the selected item as soon as it has a list', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'typical');
    await expect.poll(() => said(stage)).toContainEqual(expect.stringMatching(/^select\|\d+$/));
  });

  test('compare: under the list, what the player has on where the selected item would go, and what taking it changes', async ({ page }) => {
    const stage = await openStage(page, 'quickloot', 'compare');
    const versus = stage.frame.locator('.versus');
    const boxBefore = await panel(stage, 'Bandit Chief').boundingBox();
    // Gold is first, and nothing is weighed against it.
    await expect(stage.frame.getByText('Bandit Chief', { exact: true })).toBeVisible();
    await expect(versus).toHaveCount(0);
    await event(stage, 'down');
    await event(stage, 'down');
    await expect(versus).toContainText('Currently Equipped');
    await expect(versus).toContainText('Fur Armor');
    await expect(versus.locator('.gain.better')).toHaveText(['+8', '+255']);
    await expect(versus.locator('.gain.worse')).toHaveText(['+29']);
    // Top-anchored vertically: showing the comparison line grows strictly downward without shifting the top edge up.
    const boxAfter = await panel(stage, 'Bandit Chief').boundingBox();
    expect(Math.abs(boxAfter.y - boxBefore.y)).toBeLessThan(1);
    expect(boxAfter.height).toBeGreaterThan(boxBefore.height);
    expect(stage.errors).toEqual([]);
  });

  test('scrollbar shows only when items overflow maxRows and its thumb tracks scrolling', async ({ page }) => {
    const fits = await openStage(page, 'quickloot', 'typical');
    await expect(fits.frame.locator('[data-part="scrollbar"]')).toHaveCount(0);

    const stage = await openStage(page, 'quickloot', 'stress');
    const rail = stage.frame.locator('[data-part="scrollbar"]');
    await expect(rail).toBeVisible();
    const thumb = rail.locator('.thumb');
    const topBefore = (await thumb.boundingBox()).y;
    await times(stage, 'down', 20);
    const topAfter = (await thumb.boundingBox()).y;
    expect(topAfter).toBeGreaterThan(topBefore);
  });
});
