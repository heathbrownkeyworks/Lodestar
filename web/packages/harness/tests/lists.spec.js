// What every list page shares: the filter that narrows a list as the player types (filter.svelte.js,
// Filter.svelte), the place each list is found in again (memory.js, List.svelte's place), the category icons
// standing from the left, and the gold of what is worn or in hand.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const press = async (page, ...codes) => {
  for (const code of codes) await page.keyboard.press(code);
};
const isUp = (stage) => stage.harness((h) => h.isUp());
const lastSelect = async (stage) => (await said(stage)).findLast((text) => text.startsWith('select|') || text.includes('|select|'));

// The rows' names, as drawn.
const names = (page, rows) => page.locator(rows).locator('.label, .what, .name').allTextContents();
// The letters lit in each row's name.
const lit = (page, rows) => page.locator(rows).locator('.label .lit, .what .lit, .name .lit').allTextContents();
const field = (page) => page.getByRole('search');

// Every list page, with how to get to its list, where its rows are, and what to type: a word some names
// hold and others do not.
const pages = [
  { menu: 'inventory', scenario: 'typical', rows: '[role=option]', type: 'steel' },
  { menu: 'magic', scenario: 'typical', rows: '[role=option]', type: 'fl' },
  { menu: 'container', scenario: 'typical', rows: '[role=option]', type: 'gold' },
  { menu: 'barter', scenario: 'typical', rows: '[role=option]', type: 'iron' },
  { menu: 'gift', scenario: 'typical', rows: '[role=option]', type: 'book' },
  { menu: 'crafting', scenario: 'typical', rows: '[role=option]', type: 'dwarven' },
  { menu: 'crafting', scenario: 'alchemy', rows: '[role=option]', type: 'mountain' },
  { menu: 'favorites', scenario: 'typical', rows: '.tile', type: 'potion' },
  { menu: 'skills', scenario: 'typical', rows: '[role=option]', type: 'arm' },
  { menu: 'journal', scenario: 'typical', rows: '[role=listbox][aria-label=Quests] [role=option]', type: 'the' },
  { menu: 'journal', scenario: 'typical', rows: '.cell', type: 'kill', to: ['Digit2'] },
  { menu: 'journal', scenario: 'typical', rows: '[role=listbox][aria-label="Saved games"] [role=option]', type: 'whiterun', to: ['Digit3', 'KeyS', 'KeyE'], wait: 'Sleeping Giant Inn' },
  { menu: 'journal', scenario: 'typical', rows: '[role=listbox][aria-label="Help topics"] [role=option]', type: 'mode', to: ['Digit3', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyE'], wait: 'Survival Mode' },
  { menu: 'journal', scenario: 'typical', rows: '.binding', type: 'sprint', to: ['Digit3', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyE'], wait: 'Ready/Sheathe' },
  { menu: 'mainmenu', scenario: 'typical', rows: '[role=listbox][aria-label="Saved games"] [role=option]', type: 'whiterun', to: ['KeyS', 'KeyS', 'KeyE'], wait: 'Sleeping Giant Inn' },
];

async function reach(page, spec) {
  const stage = await openStage(page, spec.menu, spec.scenario);
  await expect(page.getByRole('search').or(page.getByRole('listbox')).first()).toBeVisible();
  await page.waitForTimeout(400); // the plate has risen
  if (spec.to) {
    for (const code of spec.to) {
      await press(page, code);
      await page.waitForTimeout(300); // each step's part has come up
    }
    if (spec.wait) await expect(page.getByText(spec.wait).first()).toBeVisible();
    await expect(page.locator(spec.rows).first()).toBeVisible();
  }
  return stage;
}

test.describe('lists: typing filters every list', () => {
  for (const spec of pages) {
    test(`${spec.menu} ${spec.scenario}${spec.to ? ` (${spec.to.join(' ')})` : ''}: narrows as the player types, lights the letters, Escape clears`, async ({ page }) => {
      const stage = await reach(page, spec);
      const before = await names(page, spec.rows);
      await expect(field(page)).toContainText('Filter');

      await press(page, 'Space');
      await page.keyboard.type(spec.type);
      await expect(field(page)).toContainText(spec.type);
      await expect.poll(async () => (await names(page, spec.rows)).length, 'the list narrows').toBeLessThan(before.length);
      const after = await names(page, spec.rows);
      expect(after.length).toBeGreaterThan(0);
      for (const name of after) expect(name.toLowerCase()).toContain(spec.type);
      const marked = await lit(page, spec.rows);
      expect(marked.length, 'every row lights what matched').toBe(after.length);
      for (const letters of marked) expect(letters.toLowerCase()).toBe(spec.type);
      await expect(field(page)).toContainText(`${after.length} of`);

      // A word nothing holds empties the list, and the list says so.
      await page.keyboard.type('qqq');
      await expect(page.locator(spec.rows)).toHaveCount(0);
      await expect(page.getByText('Esc clears the filter.')).toBeVisible();

      // Escape clears it, and the menu stays up.
      await press(page, 'Escape');
      expect(await isUp(stage)).toBe(true);
      await expect(field(page)).toContainText('Filter');
      await expect.poll(async () => (await names(page, spec.rows)).length).toBe(before.length);
      expect(await lit(page, spec.rows)).toEqual([]);
    });
  }
});

test.describe('lists: the keys while typing', () => {
  test("the menu's keys type instead of acting, and Enter gives them back", async ({ page }) => {
    const stage = await reach(page, pages[0]);
    const start = (await said(stage)).length;
    await press(page, 'Space');
    // R drops, F favorites, E uses, Q turns, W and S move, 1 and 2 put in a hand, I and Tab close... but not
    // while they are letters of a name.
    await page.keyboard.type('swe');
    await press(page, 'Backspace', 'Backspace');
    await page.keyboard.type('teel');
    await expect(field(page)).toContainText('steel');
    const acted = (await said(stage)).slice(start).filter((text) => !text.startsWith('select|'));
    expect(acted, 'nothing but the selection was said').toEqual([]);
    expect(await isUp(stage)).toBe(true);

    // The arrows still move the list.
    const first = await lastSelect(stage);
    await press(page, 'ArrowDown');
    expect(await lastSelect(stage)).not.toBe(first);

    // Enter: done typing, the filter stays, and the keys are the menu's again.
    await press(page, 'Enter');
    await expect(field(page)).not.toHaveClass(/typing/);
    await expect(field(page)).toContainText('steel');
    await press(page, 'KeyS');
    await expect(field(page)).toContainText('steel');
    expect((await said(stage)).at(-1)).toMatch(/^select\|/);

    // Escape clears, and a second Escape ends the menu as it did before.
    await press(page, 'Escape');
    await expect(field(page)).toContainText('Filter');
    expect(await isUp(stage)).toBe(true);
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
  });

  test('the selection stays on its row while the row still matches, and goes to the first that does when not', async ({ page }) => {
    const stage = await reach(page, pages[0]);
    const rows = page.getByRole('option');
    const chosen = () => page.locator('[role=option][aria-selected=true] .label').textContent();
    // Down to a steel thing, then narrow to "steel": it stays selected.
    await press(page, 'Space');
    await page.keyboard.type('steel');
    await press(page, 'ArrowDown', 'ArrowDown');
    const steel = await chosen();
    await press(page, 'Backspace', 'Backspace', 'Backspace', 'Backspace', 'Backspace');
    await expect(rows.first()).toBeVisible();
    expect(await chosen(), 'clearing keeps it').toBe(steel);
    await page.keyboard.type('ste');
    expect(await chosen(), 'narrowing keeps it').toBe(steel);
    // A word it does not hold: the first that does.
    await press(page, 'Backspace', 'Backspace', 'Backspace');
    await page.keyboard.type('potion');
    await expect(rows).not.toHaveCount(0);
    const first = await rows.first().locator('.label').textContent();
    expect(await chosen()).toBe(first);
    expect(first).toBe('Potion of Enhanced Stamina');
    expect(await lastSelect(stage)).toMatch(/^select\|\d+$/);
  });

  test('a click on the field starts typing, and the filter is clear each time the menu comes up', async ({ page }) => {
    const stage = await reach(page, pages[0]);
    await field(page).click();
    await expect(field(page)).toHaveClass(/typing/);
    await page.keyboard.type('iron');
    await expect(field(page)).toContainText('iron');
    await stage.harness((h) => h.close());
    await stage.harness((h) => h.open());
    await expect(field(page)).toContainText('Filter');
    await expect(field(page)).not.toHaveClass(/typing/);
  });

  test('while the pad is in hand an empty field shows only its line', async ({ page }) => {
    await reach(page, pages[0]);
    await page.evaluate(() => (document.documentElement.dataset.mlInput = 'gamepad'));
    await expect(field(page).locator('.text')).toBeHidden();
    await page.evaluate(() => (document.documentElement.dataset.mlInput = 'keyboardMouse'));
    await expect(field(page).locator('.text')).toBeVisible();
  });
});

test.describe('lists: each list is found as it was left', () => {
  const chosen = (page) => page.locator('[role=option][aria-selected=true] .label');
  const kind = (page) => page.locator('.kinds [role=tab][aria-selected=true]');

  test('the inventory keeps each category its own row and scroll, across categories and a close', async ({ page }) => {
    const stage = await reach(page, pages[0]);
    await press(page, ...Array(20).fill('KeyS'));
    const all = await chosen(page).textContent();
    const top = await page.locator('.rows .rows').evaluate((rows) => rows.style.transform);
    await press(page, 'KeyD', 'KeyD');
    await expect(kind(page)).toHaveText('Weapons');
    await press(page, 'KeyS', 'KeyS');
    const weapon = await chosen(page).textContent();

    // Back to All, and to the weapons again: each where it was.
    await press(page, 'KeyA', 'KeyA');
    await expect(kind(page)).toHaveText('All');
    await expect(chosen(page)).toHaveText(all);
    expect(await page.locator('.rows .rows').evaluate((rows) => rows.style.transform), 'scrolled as it was').toBe(top);
    await press(page, 'KeyD', 'KeyD');
    await expect(chosen(page)).toHaveText(weapon);

    // Closed and opened again: the weapons, on the same weapon, and the game is told so.
    await stage.harness((h) => h.close());
    await stage.harness((h) => h.open());
    await expect(kind(page)).toHaveText('Weapons');
    await expect(chosen(page)).toHaveText(weapon);
    const index = Number((await lastSelect(stage)).slice(7));
    const items = await stage.harness((h) => JSON.parse(h.received('update').findLast((text) => text.includes('"items"'))).items);
    expect(items.find((item) => item.index === index)?.text).toBe(weapon);
  });

  test('a row that is gone is found by where it stood', async ({ page }) => {
    const stage = await reach(page, pages[0]);
    await press(page, 'KeyS', 'KeyS', 'KeyS');
    const at = await page.locator('[role=option]').evaluateAll((rows) => rows.findIndex((row) => row.getAttribute('aria-selected') === 'true'));
    // Drop it: the game lists one fewer.
    await press(page, 'KeyR');
    await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('drop|'))).toBe(true);
    await stage.harness((h) => h.close());
    await stage.harness((h) => h.open());
    await expect(chosen(page)).toBeVisible();
    expect(await page.locator('[role=option]').evaluateAll((rows) => rows.findIndex((row) => row.getAttribute('aria-selected') === 'true'))).toBe(at);
  });

  test('the same chest comes back on the category it was left on', async ({ page }) => {
    const stage = await reach(page, pages[2]);
    await press(page, 'KeyD', 'KeyS');
    await stage.harness((h) => h.close());
    // The same chest: where it was.
    await stage.harness((h) => h.open());
    await expect(kind(page)).not.toHaveText('All');
  });

  test('the favorites keep their tab, and the favorite and scroll under each', async ({ page }) => {
    const stage = await reach(page, pages[7]);
    const tile = (page) => page.locator('.tile.selected .label');
    await press(page, 'KeyC', 'KeyS', 'KeyD');
    const gear = await tile(page).textContent();
    await press(page, 'KeyZ');
    await press(page, 'KeyS');
    const all = await tile(page).textContent();
    await press(page, 'KeyC');
    await expect(tile(page)).toHaveText(gear);
    await stage.harness((h) => h.close());
    await stage.harness((h) => h.open());
    await expect(page.getByRole('tab', { name: /^Gear/ })).toHaveAttribute('aria-selected', 'true');
    await expect(tile(page)).toHaveText(gear);
    await press(page, 'KeyZ');
    await expect(tile(page)).toHaveText(all);
  });

  test('the journal keeps its quest and its scroll across tabs and a close', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'stress');
    const quest = page.locator('[role=listbox][aria-label=Quests] [aria-selected=true] .label');
    await expect(quest).toBeVisible();
    await press(page, ...Array(30).fill('KeyS'));
    const name = await quest.textContent();
    const top = () => page.locator('[role=listbox][aria-label=Quests] .rows').evaluate((rows) => rows.style.transform);
    const scrolled = await top();
    await press(page, 'Digit2');
    await press(page, 'Digit1');
    await expect(quest).toHaveText(name);
    expect(await top()).toBe(scrolled);
    await stage.harness((h) => h.close());
    await stage.harness((h) => h.open());
    await expect(quest).toHaveText(name);
    expect(await top()).toBe(scrolled);
  });
});

test.describe("lists: the journal's pages are found as they were left", () => {
  test('controls and settings come back on the action and the setting they were left on', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await press(page, 'Digit3');
    await expect(page.getByText('Quit', { exact: true })).toBeVisible();
    // Controls: the sixth entry, after Save, Load, Settings, Lodestar Settings and Mod Configuration.
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    const action = page.locator('.binding.selected .name');
    await expect(action).toBeVisible();
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyS');
    const name = await action.textContent();
    await press(page, 'Tab');
    await expect(action).toHaveCount(0);
    await press(page, 'KeyE');
    await expect(action).toHaveText(name);

    // Settings: the second category, its third setting; out to the tab's list (which saves), and back.
    await press(page, 'Tab', 'KeyW', 'KeyW', 'KeyW', 'KeyE');
    await expect(page.getByText('Gameplay').first()).toBeVisible();
    await press(page, 'KeyS', 'KeyE');
    const setting = page.locator('.field.selected .label');
    await expect(setting).toBeVisible();
    await press(page, 'KeyS', 'KeyS');
    const which = await setting.textContent();
    await press(page, 'Tab', 'Tab');
    await expect(setting).toHaveCount(0);
    await page.waitForTimeout(1600); // the game saves before the page goes
    await press(page, 'KeyE');
    await expect(page.getByText('Gameplay').first()).toBeVisible();
    await press(page, 'KeyE');
    await expect(setting).toHaveText(which);
  });
});

test.describe('lists: the category icons stand from the left', () => {
  const cases = [
    { menu: 'inventory', scenario: 'typical', bar: '.kinds' },
    { menu: 'magic', scenario: 'typical', bar: '.kinds' },
    { menu: 'container', scenario: 'typical', bar: '.kinds' },
    { menu: 'skills', scenario: 'typical', bar: '.groups' },
  ];
  for (const { menu, scenario, bar } of cases) {
    test(`${menu} ${scenario}: the first icon is over the rows' icons, and the strip starts at the plate's left`, async ({ page }) => {
      await openStage(page, menu, scenario);
      await expect(page.locator(`${bar} [role=tab]`).first()).toBeVisible();
      await page.waitForTimeout(700); // the plate has risen
      const strip = await page.locator(`${bar} [role=tablist]`).boundingBox();
      const holder = await page.locator(bar).boundingBox();
      const icon = await page.locator(`${bar} [role=tab] .icon`).first().boundingBox();
      const rowIcon = await page.locator('[role=option] .art').first().boundingBox();
      // Centred, a strip narrower than its plate would stand off its left by half the room it leaves.
      expect(strip.x - holder.x).toBeLessThan(40);
      expect(strip.x + strip.width).toBeLessThan(holder.x + holder.width - 20);
      expect(Math.abs(icon.x - rowIcon.x), 'the first icon over the rows\' icons').toBeLessThan(menu === 'inventory' || menu === 'magic' || menu === 'container' ? 6 : 24);
    });
  }
});

test.describe("lists: what is worn or in hand is gold", () => {
  const gold = '226, 178, 92';
  async function look(row) {
    return row.evaluate((element) => {
      const own = getComputedStyle(element);
      const bar = getComputedStyle(element, '::before');
      return { wash: own.backgroundImage, bar: bar.content !== 'none' && bar.content !== '' ? bar.width : '', barImage: bar.backgroundImage };
    });
  }

  // Each list narrowed to a few, some worn or in hand and some not.
  for (const { menu, scenario, row, type } of [
    { menu: 'inventory', scenario: 'typical', row: '.row', type: 'steel' },
    { menu: 'magic', scenario: 'typical', row: '.row', type: 'f' },
    { menu: 'favorites', scenario: 'typical', row: '.tile .row', type: 'steel' },
  ]) {
    test(`${menu}: a bar at the left edge and a wash across the row, chosen or not`, async ({ page }) => {
      await openStage(page, menu, scenario);
      await expect(page.locator(row).first()).toBeVisible();
      await press(page, 'Space');
      await page.keyboard.type(type);
      await press(page, 'Enter');
      await expect(page.locator(`${row}.equipped`).first()).toBeVisible();
      const worn = page.locator(`${row}.equipped:not(.selected)`).first();
      const plain = page.locator(`${row}:not(.equipped)`).first();
      const seen = await look(worn);
      expect(seen.wash).toContain(gold);
      expect(parseFloat(seen.bar)).toBeGreaterThanOrEqual(3);
      expect(seen.barImage).toContain('linear-gradient');
      const other = await look(plain);
      expect(other.wash).not.toContain(gold);
      expect(other.bar).toBe('');
      // Chosen: still gold over the light.
      const chosen = page.locator(`${row}.equipped.selected`);
      if (await chosen.count()) {
        const lit = await look(chosen.first());
        expect(lit.wash).toContain(gold);
        expect(parseFloat(lit.bar)).toBeGreaterThanOrEqual(3);
      }
    });
  }
});
