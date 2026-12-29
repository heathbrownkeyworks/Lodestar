// The columns of the item menus (Name, Type, Weight, Value) and their sorting:
// a list opens by name A to Z; a click on a heading sorts by its column, and a second click turns it about;
// Name and Type start A to Z, Weight and Value from the most. C sorts by the next column and V turns it about,
// as the pad's left and right stick buttons do. The selected item stays selected, and each menu keeps its
// sort until the game quits. The magic menu has no columns.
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

async function open(page, menu, scenario = 'typical', options) {
  const stage = await openStage(page, menu, scenario, options);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

const heading = (page, name) => page.getByRole('columnheader', { name });
const headings = (page) => page.getByRole('columnheader');
const words = (page) => page.locator('[role=columnheader] .word');
// The names of the first rows drawn, top down.
const names = (page, count = 10) => page.locator('[role=option] .label').evaluateAll((labels, count) => labels.slice(0, count).map((label) => label.textContent), count);
const cells = (page, column) => page.locator(`[role=option] .cell.${column}`);

// What the list should be, worked out here from what the game listed, in the browser's own collation: the
// rows of one side, by the column and way given, alike rows by name A to Z.
const expected = (page, stage, by, way, { side, count } = {}) =>
  listed(stage).then((rows) =>
    page.evaluate(
      ({ rows, by, way, side, count }) => {
        const name = (row) => row.text.trim() || 'Unnamed';
        const flip = way === 'down' ? -1 : 1;
        const byName = (a, b) => name(a).localeCompare(name(b)) || a.index - b.index;
        const mine = side === undefined ? rows : rows.filter((row) => row.mine === side);
        const sorted = [...mine].sort((a, b) =>
          by === 'name' ? flip * byName(a, b) : flip * (a[by] - b[by]) || byName(a, b),
        );
        return sorted.slice(0, count ?? sorted.length).map(name);
      },
      { rows, by, way, side, count },
    ),
  );

// The rows drawn are, top down, a run of the list in the order given; at its start when `top`. The list keeps
// the selected row in view, so after a sort it may stand anywhere.
async function inOrder(page, stage, by, way, { side, top = false } = {}) {
  const drawn = await names(page, 12);
  const all = await expected(page, stage, by, way, { side });
  const at = all.indexOf(drawn[0]);
  expect(at, `"${drawn[0]}" is in the list`).toBeGreaterThanOrEqual(0);
  if (top) expect(at).toBe(0);
  expect(drawn).toEqual(all.slice(at, at + drawn.length));
}

test.describe('item columns', () => {
  test('the inventory opens sorted by name, A to Z, under four headings', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await expect(words(page)).toHaveText(['Name', 'Type', 'Weight', 'Value']);
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'ascending');
    for (const other of ['Type', 'Weight', 'Value']) await expect(heading(page, other)).toHaveAttribute('aria-sort', 'none');
    await inOrder(page, stage, 'name', 'up', { top: true });
    // The first row is the one selected, and each row has its type, weight and value.
    expect((await selected(stage)).text).toBe((await names(page, 1))[0]);
    await expect(cells(page, 'type').first()).not.toBeEmpty();
    expect(stage.errors).toEqual([]);
  });

  test('Name: a click turns it Z to A, and another back to A to Z', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await heading(page, 'Name').getByRole('button').click();
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'descending');
    await inOrder(page, stage, 'name', 'down');
    await heading(page, 'Name').getByRole('button').click();
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'ascending');
    await inOrder(page, stage, 'name', 'up');
  });

  test('Type: A to Z first, then Z to A, and items of one type by name', async ({ page }) => {
    await open(page, 'inventory');
    await heading(page, 'Type').getByRole('button').click();
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'ascending');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'none');
    const types = async () => (await cells(page, 'type').allTextContents()).slice(0, 12);
    const up = await types();
    expect(up).toEqual([...up].sort((a, b) => a.localeCompare(b)));
    expect(up[0]).toBe('Alcohol');
    expect(up[1]).toBe('Ammunition');
    // Within a type, by name.
    const arrows = (await names(page, 4)).slice(1);
    expect(arrows).toEqual([...arrows].sort((a, b) => a.localeCompare(b)));

    await heading(page, 'Type').getByRole('button').click();
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'descending');
    const down = await types();
    expect(down).toEqual([...down].sort((a, b) => b.localeCompare(a)));
  });

  test('Weight: the heaviest first, then the lightest, and back', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await heading(page, 'Weight').getByRole('button').click();
    await expect(heading(page, 'Weight')).toHaveAttribute('aria-sort', 'descending');
    await inOrder(page, stage, 'weight', 'down');
    await heading(page, 'Weight').getByRole('button').click();
    await expect(heading(page, 'Weight')).toHaveAttribute('aria-sort', 'ascending');
    await inOrder(page, stage, 'weight', 'up');
    await heading(page, 'Weight').getByRole('button').click();
    await expect(heading(page, 'Weight')).toHaveAttribute('aria-sort', 'descending');
  });

  test('Value: the dearest first, then the cheapest, and back', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await heading(page, 'Value').getByRole('button').click();
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'descending');
    await inOrder(page, stage, 'value', 'down');
    const values = (await cells(page, 'value').allTextContents()).slice(0, 10).map((text) => Number(text.replace(/,/g, '')));
    expect(values).toEqual([...values].sort((a, b) => b - a));
    await heading(page, 'Value').getByRole('button').click();
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'ascending');
    await inOrder(page, stage, 'value', 'up');
  });

  test('C sorts by the next column and V turns it about; the selected item stays selected and says nothing more', async ({ page }) => {
    const stage = await open(page, 'inventory');
    for (let i = 0; i < 4; i += 1) await page.keyboard.press('KeyS');
    const chosen = await selected(stage);
    const before = (await said(stage)).length;
    const sorts = [];
    for (const key of ['KeyC', 'KeyV', 'KeyC', 'KeyC', 'KeyV', 'KeyC']) {
      await page.keyboard.press(key);
      const on = page.locator('[role=columnheader]:not([aria-sort=none])');
      sorts.push(`${await on.locator('.word').textContent()} ${await on.getAttribute('aria-sort')}`);
    }
    expect(sorts).toEqual(['Type ascending', 'Type descending', 'Weight descending', 'Value descending', 'Value ascending', 'Name ascending']);
    expect((await selected(stage)).index, 'the same item').toBe(chosen.index);
    await expect(page.getByRole('option', { selected: true })).toContainText(chosen.text);
    expect((await said(stage)).length, 'a sort says nothing to the game').toBe(before);
    await expect(page.locator('footer')).toContainText('Sort');
  });

  test('the pad: the left stick button sorts by the next column, the right turns it about', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await stage.harness((h) => h.input.tap('leftThumb'));
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'ascending');
    await stage.harness((h) => h.input.tap('rightThumb'));
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'descending');
    await expect(page.locator('html')).toHaveAttribute('data-ml-input', 'gamepad');
    await expect(page.locator('footer')).toContainText('LS');
  });

  test('the sort is kept when the menu comes up again, and the filter narrows the sorted list', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await heading(page, 'Value').getByRole('button').click();
    await page.keyboard.press('Escape');
    await page.keyboard.press('F4');
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(true);
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'descending');
    await inOrder(page, stage, 'value', 'down');

    await page.keyboard.press('Space');
    await page.keyboard.type('arrow');
    const arrows = await names(page);
    expect(arrows.length).toBeGreaterThan(1);
    expect(arrows.every((name) => /arrow/i.test(name))).toBe(true);
    const values = (await cells(page, 'value').allTextContents()).map(Number);
    expect(values).toEqual([...values].sort((a, b) => b - a));
  });

  test('a category is sorted as the whole list is', async ({ page }) => {
    await open(page, 'inventory');
    await heading(page, 'Weight').getByRole('button').click();
    await page.getByRole('tab', { name: 'Weapons' }).click();
    const weights = (await cells(page, 'weight').allTextContents()).map(Number);
    expect(weights.length).toBeGreaterThan(2);
    expect(weights).toEqual([...weights].sort((a, b) => b - a));
    await expect(cells(page, 'type')).not.toContainText(['Food']);
  });

  test('the type says the most it can: a sword, a shield, light armor, food, alcohol', async ({ page }) => {
    await open(page, 'barter');
    const typeOf = async (name) => page.locator('[role=option]', { hasText: name }).locator('.cell.type').textContent();
    expect(await typeOf('Iron Sword')).toBe('Sword');
    expect(await typeOf('Iron Shield')).toBe('Shield');
    expect(await typeOf('Hide Helmet')).toBe('Light Armor');
    expect(await typeOf('Bread')).toBe('Food');
    expect(await typeOf('Ale')).toBe('Alcohol');
    expect(await typeOf('Cure Disease')).toBe('Potion');
  });

  test('drinks and alcohol use the drink icon and Drink/Alcohol labels inside the Food tab', async ({ page }) => {
    const stage = await open(page, 'inventory');
    await page.getByRole('tab', { name: 'Food' }).click();

    const mead = page.locator('[role=option]', { hasText: 'Nord Mead' });
    await expect(mead.locator('.cell.type')).toHaveText('Alcohol');
    await expect(mead.locator('img')).toHaveAttribute('src', /drink\.png/);
    await mead.hover();
    await expect(page.locator('.itemcard .kicker')).toHaveText('Alcohol');
    await expect(page.locator('.itemcard header img')).toHaveAttribute('src', /drink\.png/);

    const venison = page.locator('[role=option]', { hasText: 'Venison Chop' });
    await expect(venison.locator('.cell.type')).toHaveText('Food');
    await expect(venison.locator('img')).toHaveAttribute('src', /food-meat\.png/);

    // Plugin-supplied consumableClass (e.g. from OCF keywords) drives both Drink and non-obvious Alcohol names.
    await stage.harness((h) =>
      h.deliver('update', {
        rev: 99,
        items: [
          { index: 0, text: 'Jug of Milk', count: 2, equipState: 0, favorite: false, enabled: true, filter: 0x20, type: 46, value: 2, weight: 0.5, mine: true, stolen: false, art: 'drink', consumableClass: 'Drink' },
          { index: 1, text: 'Velvet LeChance', count: 1, equipState: 0, favorite: false, enabled: true, filter: 0x20, type: 46, value: 15, weight: 0.5, mine: true, stolen: false, art: 'drink', consumableClass: 'Alcohol' },
          { index: 2, text: 'Spiced Wine Cheese', count: 1, equipState: 0, favorite: false, enabled: true, filter: 0x20, type: 46, value: 10, weight: 0.5, mine: true, stolen: false, art: 'food-meat', consumableClass: 'Food' },
        ],
      }),
    );
    const milk = page.locator('[role=option]', { hasText: 'Jug of Milk' });
    await expect(milk.locator('.cell.type')).toHaveText('Drink');
    await expect(milk.locator('img')).toHaveAttribute('src', /drink\.png/);
    await milk.hover();
    await expect(page.locator('.itemcard:not(.brief) .kicker')).toHaveText('Drink');

    const special = page.locator('[role=option]', { hasText: 'Velvet LeChance' });
    await expect(special.locator('.cell.type')).toHaveText('Alcohol');
    await expect(special.locator('img')).toHaveAttribute('src', /drink\.png/);
    await special.hover();
    await expect(page.locator('.itemcard:not(.brief) .kicker')).toHaveText('Alcohol');

    const wineCheese = page.locator('[role=option]', { hasText: 'Spiced Wine Cheese' });
    await expect(wineCheese.locator('.cell.type')).toHaveText('Food');
    await expect(wineCheese.locator('img')).toHaveAttribute('src', /food-meat\.png/);
    await wineCheese.hover();
    await expect(page.locator('.itemcard:not(.brief) .kicker')).toHaveText('Food');
  });

  test('barter: each side is sorted, and the barter keeps its own sort apart from the inventory', async ({ page }) => {
    const stage = await open(page, 'barter');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'ascending');
    await heading(page, 'Value').getByRole('button').click();
    await inOrder(page, stage, 'value', 'down', { side: false });
    await page.keyboard.press('KeyQ');
    await inOrder(page, stage, 'value', 'down', { side: true });
  });

  test('where the whole word does not fit, Weight and Value are written short; the headings still say what they are', async ({ page }) => {
    await open(page, 'inventory', 'typical', { scale: '1.25' });
    await expect(heading(page, 'Weight').locator('.word')).toHaveText('Wt');
    await expect(heading(page, 'Value').locator('.word')).toHaveText('Val');
    await expect(heading(page, 'Name').locator('.word')).toHaveText('Name');
    for (const head of await headings(page).all()) {
      const word = head.locator('.word');
      expect(await word.evaluate((el) => el.scrollWidth <= el.clientWidth + 1)).toBe(true);
    }
    await heading(page, 'Weight').getByRole('button').click();
    await expect(heading(page, 'Weight')).toHaveAttribute('aria-sort', 'descending');
  });

  test('at the usual scale the whole words fit, and the numbers stand under them', async ({ page }) => {
    await open(page, 'inventory');
    await expect(heading(page, 'Weight').locator('.word')).toHaveText('Weight');
    await expect(heading(page, 'Value').locator('.word')).toHaveText('Value');
    for (const column of ['weight', 'value']) {
      const word = await heading(page, column === 'weight' ? 'Weight' : 'Value').locator('.word').boundingBox();
      const right = await cells(page, column).first().evaluate((el) => el.getBoundingClientRect().right - parseFloat(getComputedStyle(el).paddingRight));
      expect(Math.abs(word.x + word.width - right)).toBeLessThan(4);
    }
  });

  test('the magic menu has no columns', async ({ page }) => {
    await open(page, 'magic');
    await expect(headings(page)).toHaveCount(0);
    await expect(page.locator('.cell')).toHaveCount(0);
    await expect(page.locator('footer')).not.toContainText('Sort');
  });
});
