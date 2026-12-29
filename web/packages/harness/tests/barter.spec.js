// The barter menu on the stage: what the page says to the game for each thing the player does, on the keyboard
// and on the pad, and what it shows of the game's answers. Items are found by what the page tells the game is
// selected, never by where the page draws them.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// What the game last sent with its list: { items, gold, theirGold }.
const listing = (stage) =>
  stage.harness((h) => {
    const updates = h.received('update');
    for (let at = updates.length - 1; at >= 0; at -= 1) {
      const message = JSON.parse(updates[at]);
      if (message.items) return message;
    }
    return null;
  });

const listed = async (stage) => (await listing(stage))?.items ?? null;
const gold = async (stage) => {
  const { gold: mine, theirGold } = await listing(stage);
  return [mine, theirGold];
};

// The item the page last told the game is selected, as the game listed it (or as in `rows`, a list already
// in hand). Null when none is.
async function selected(stage, rows) {
  const index = await stage.harness((h) => Number(h.sent('menu').findLast((text) => text.startsWith('select|'))?.slice(7) ?? -1));
  return (rows ?? (await listed(stage)))?.find((row) => row.index === index) ?? null;
}

// The named item on one side: the player's (mine) or the merchant's.
const named = async (stage, text, mine) => (await listed(stage)).find((row) => row.text === text && row.mine === mine);

// What the page has said besides asking for the list and telling its selection.
const acts = async (stage) => (await said(stage)).filter((text) => text !== 'items' && !text.startsWith('select|'));

// What the page was shown with.
const shownWith = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)).state);

// The card the game last sent.
const card = (stage) => stage.harness((h) => h.received('update').map((text) => JSON.parse(text)).findLast((message) => message.card)?.card);

// The menu, once the page has the list and has told the game its selection.
async function open(page, scenario) {
  const stage = await openStage(page, 'barter', scenario);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

// Steps down the side in view until the named item is selected, and returns it.
async function goTo(page, stage, text) {
  for (let step = 0; step < 200; step += 1) {
    const row = await selected(stage);
    if (row?.text === text) return row;
    await page.keyboard.press('KeyS');
  }
  throw new Error(`"${text}" was never selected`);
}

test.describe('barter', () => {
  test('the page comes up on the merchant\'s side, with each side\'s gold', async ({ page }) => {
    const stage = await open(page, 'typical');
    expect(await shownWith(stage)).toEqual({ closeKeys: [], menu: 'barter', sides: true, title: 'Belethor', transfer: true, verbs: ['Buy', 'Sell'] });
    const row = await selected(stage);
    expect(await said(stage)).toEqual(['items', `select|${row.index}`]);
    expect(row.mine).toBe(false);
    expect(await gold(stage)).toEqual([1847, 750]);
    await expect(page.getByText('Belethor').first()).toBeVisible();
    await expect(page.getByText(/750/).first()).toBeVisible();
    await expect(page.getByText(/1,?847/).first()).toBeVisible();
    await expect(page.getByText('Buy').first()).toBeVisible();
  });

  test('an item\'s value is the price it changes hands for, in the list and on its card', async ({ page }) => {
    const stage = await open(page, 'typical');
    // Worth 25, bought at 1.9 times that; worth 70, sold at 0.36 times that; and nothing costs less than 1.
    expect((await named(stage, 'Iron Sword', false)).value).toBe(48);
    expect((await named(stage, 'Skyforge Steel Sword', true)).value).toBe(25);
    expect((await named(stage, 'Garlic', false)).value).toBe(2);
    expect((await named(stage, 'Roll of Paper', true)).value).toBe(1);

    await goTo(page, stage, 'Iron Sword');
    await expect.poll(async () => (await card(stage)).name).toBe('Iron Sword');
    expect((await card(stage)).value).toBe(48);
  });

  test('Q and the shoulders change sides; up and down stay on one', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyS');
    expect((await selected(stage)).mine).toBe(false);
    await page.keyboard.press('KeyQ');
    expect((await selected(stage)).mine).toBe(true);
    await expect(page.getByText('Sell').first()).toBeVisible();
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect((await selected(stage)).mine).toBe(true);
    await stage.harness((h) => h.input.tap('leftShoulder'));
    expect((await selected(stage)).mine).toBe(false);
    await stage.harness((h) => h.input.tap('rightShoulder'));
    expect((await selected(stage)).mine).toBe(true);
    await page.keyboard.press('KeyQ');
    expect((await selected(stage)).mine).toBe(false);

    // Left and right step the page's categories: the game hears of nothing but the selection.
    await stage.harness((h) => h.input.tap('dpadRight'));
    await stage.harness((h) => h.input.tap('stickLeft'));
    expect(await acts(stage)).toEqual([]);
  });

  test('PageDown and PageUp, and the triggers, move a window of items on the side in view', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    const stepsBack = async () => {
      for (let steps = 0; steps < 100; steps += 1) {
        if ((await selected(stage)).index === first.index) return steps;
        await page.keyboard.press('KeyW');
      }
      return -1;
    };
    await page.keyboard.press('PageDown');
    const paged = await stepsBack();
    expect(paged).toBeGreaterThan(5);
    await stage.harness((h) => h.input.tap('rightTrigger'));
    expect((await selected(stage)).mine).toBe(false);
    expect(await stepsBack(), 'a trigger pages as the key does').toBe(paged);
    const before = (await said(stage)).length;
    await stage.harness((h) => h.input.tap('leftTrigger'));
    await page.keyboard.press('PageUp');
    expect((await said(stage)).length, 'nothing above the first item').toBe(before);
  });

  test('accept buys the selected item: gold changes on both sides', async ({ page }) => {
    const stage = await open(page, 'typical');
    const sword = await goTo(page, stage, 'Iron Sword');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${sword.index}|0`]);
    await expect.poll(() => gold(stage)).toEqual([1799, 798]);
    expect(await named(stage, 'Iron Sword', false)).toBeUndefined();
    expect((await named(stage, 'Iron Sword', true)).value, 'it sells for less than it cost').toBe(9);
    await expect(page.getByText(/1,?799/).first()).toBeVisible();
    await expect(page.getByText(/798/).first()).toBeVisible();
  });

  test('on the player\'s side accept sells, on the pad too', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyQ');
    const garnet = await goTo(page, stage, 'Garnet');
    expect(garnet.value).toBe(36);
    await stage.harness((h) => h.input.tap('south'));
    expect(await acts(stage)).toEqual([`transfer|${garnet.index}|0`]);
    await expect.poll(() => gold(stage)).toEqual([1883, 714]);
    expect((await named(stage, 'Garnet', false)).value, 'the merchant asks more for it').toBe(190);
  });

  test('of a large stack the player is asked how many to buy or sell', async ({ page }) => {
    const stage = await open(page, 'typical');
    const ale = await goTo(page, stage, 'Ale');
    expect(ale).toMatchObject({ count: 6, value: 10 });
    await page.keyboard.press('KeyE');
    await expect(page.getByText(/buy how many/i)).toBeVisible();
    expect(await acts(stage)).toEqual([]);
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${ale.index}|4`]);
    await expect.poll(() => gold(stage)).toEqual([1807, 790]);

    await page.keyboard.press('KeyQ');
    const flowers = await goTo(page, stage, 'Blue Mountain Flower');
    expect(flowers).toMatchObject({ count: 11, value: 1 });
    await stage.harness((h) => h.input.tap('south'));
    await expect(page.getByText(/sell how many/i)).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'B answered the question only').toBe(true);
    await stage.harness((h) => {
      h.input.tap('south');
      h.input.tap('south');
    });
    expect((await acts(stage)).at(-1)).toBe(`transfer|${flowers.index}|11`);
    await expect.poll(() => gold(stage)).toEqual([1818, 779]);
  });

  test('a merchant with little gold: the page asks before a sale for less than the price', async ({ page }) => {
    const stage = await open(page, 'poorMerchant');
    expect(await gold(stage)).toEqual([1847, 43]);
    await page.keyboard.press('KeyQ');
    const ruby = await goTo(page, stage, 'Flawless Ruby');
    expect(ruby.value).toBe(105);

    await page.keyboard.press('KeyE');
    await expect(page.getByText(/only 43 gold/)).toBeVisible();
    expect(await acts(stage), 'nothing is sold before the answer').toEqual([]);
    await page.keyboard.press('Tab');
    await expect(page.getByText(/only 43 gold/)).toHaveCount(0);
    expect(await acts(stage), 'kept').toEqual([]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${ruby.index}|0`]);
    await expect.poll(() => gold(stage), 'the merchant pays what they have').toEqual([1890, 0]);
    await expect(page.getByText(/only/)).toHaveCount(0);
  });

  test('what costs no more than the merchant has is sold without a question', async ({ page }) => {
    const stage = await open(page, 'poorMerchant');
    await page.keyboard.press('KeyQ');
    const paper = await goTo(page, stage, 'Roll of Paper');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${paper.index}|0`]);
    await expect.poll(() => gold(stage)).toEqual([1848, 42]);
  });

  test('the question about a sale for less is answered on the pad', async ({ page }) => {
    const stage = await open(page, 'poorMerchant');
    await stage.harness((h) => h.input.tap('rightShoulder'));
    const ruby = await goTo(page, stage, 'Flawless Ruby');
    await stage.harness((h) => h.input.tap('south'));
    await expect(page.getByText(/only 43 gold/)).toBeVisible();
    await stage.harness((h) => h.input.tap('south'));
    expect(await acts(stage)).toEqual([`transfer|${ruby.index}|0`]);
    await expect.poll(() => gold(stage)).toEqual([1890, 0]);
  });

  test('B answers the question about a sale for less with no, and the menu stays', async ({ page }) => {
    const stage = await open(page, 'poorMerchant');
    await stage.harness((h) => h.input.tap('rightShoulder'));
    await goTo(page, stage, 'Flawless Ruby');
    await stage.harness((h) => h.input.tap('south'));
    await expect(page.getByText(/only 43 gold/)).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('too little gold to buy: the game says no, and the page asks for the list itself', async ({ page }) => {
    const stage = await open(page, 'noGold');
    expect(await gold(stage)).toEqual([9, 750]);
    const armor = await goTo(page, stage, 'Leather Armor');
    expect(armor.value).toBe(238);
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${armor.index}|0`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect(await gold(stage)).toEqual([9, 750]);
    expect(await named(stage, 'Leather Armor', false)).toBeDefined();

    // Bread is 4 gold, which the player has.
    const bread = await goTo(page, stage, 'Bread');
    await page.keyboard.press('KeyE');
    expect((await acts(stage)).at(-1)).toBe(`transfer|${bread.index}|0`);
    await expect.poll(() => gold(stage)).toEqual([5, 754]);
  });

  test('prices unknown to the game\'s movie: items show their worth, and nothing is bought or sold', async ({ page }) => {
    const stage = await open(page, 'noPrices');
    expect((await named(stage, 'Iron Sword', false)).value).toBe(25);
    const sword = await goTo(page, stage, 'Iron Sword');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${sword.index}|0`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect(await gold(stage)).toEqual([1847, 750]);
    expect(await named(stage, 'Iron Sword', false)).toBeDefined();
  });

  test('nothing here is dropped, held or made a favorite: R, X, F, Y, 1 and 2 say nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    for (const key of ['KeyR', 'KeyF', 'Digit1', 'Digit2']) await page.keyboard.press(key);
    await stage.harness((h) => ['west', 'north'].forEach((control) => h.input.tap(control)));
    await page.keyboard.press('KeyQ');
    for (const key of ['KeyR', 'KeyF', 'Digit1', 'Digit2']) await page.keyboard.press(key);
    await stage.harness((h) => ['west', 'north'].forEach((control) => h.input.tap(control)));
    expect(await acts(stage)).toEqual([]);
  });

  test('Escape and B end the menu in the host; cancel asks the game to close it', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('Escape');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);

    await page.keyboard.press('F4');
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    await stage.harness((h) => h.input.tap('east'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await page.keyboard.press('F4');
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(3);
    await page.keyboard.press('Tab');
    expect(await acts(stage)).toEqual(['close']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('game events: the list and the gold the page shows follow the game', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('theirGoldChanged'));
    await expect.poll(() => gold(stage)).toEqual([1847, 1250]);
    await expect(page.getByText(/1,?250/).first()).toBeVisible();

    await stage.harness((h) => h.event('goldChanged'));
    await expect.poll(() => gold(stage)).toEqual([1947, 1250]);
    await expect(page.getByText(/1,?947/).first()).toBeVisible();

    await stage.harness((h) => h.event('itemAdded'));
    await expect(page.getByText('Elven Dagger')).toBeVisible();
    await stage.harness((h) => h.event('itemRemoved'));
    await expect.poll(() => named(stage, 'Elven Dagger', false)).toBeUndefined();

    await stage.harness((h) => h.event('relisted'));
    await stage.harness((h) => h.event('closes'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('a merchant with nothing and no gold, and nothing carried', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect((await shownWith(stage)).title).toBe('Merchant');
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    expect(await gold(stage)).toEqual([0, 0]);
    await expect(page.getByText('Merchant').first()).toBeVisible();
    await expect(page.getByText('Nothing here.')).toBeVisible();
    for (const key of ['KeyS', 'KeyE', 'KeyR', 'KeyQ', 'KeyE', 'PageDown']) await page.keyboard.press(key);
    await stage.harness((h) => ['dpadDown', 'south', 'west', 'north', 'rightTrigger', 'dpadLeft', 'south'].forEach((control) => h.input.tap(control)));
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('about 2,000 items on two sides: the selection stays in view as each side is paged through', async ({ page }) => {
    const stage = await open(page, 'stress');
    const rows = await listed(stage);
    expect(rows.length).toBeGreaterThan(1900);
    expect(await gold(stage)).toEqual([2147483647, 99999999]);
    await expect(page.getByText(/2,?147,?483,?647/).first()).toBeVisible();
    const once = (text) => rows.filter((row) => row.text === text).length === 1;
    const plain = (text) => text.length > 5 && text.length < 60 && text === text.trim() && !/\s\s|[\n\t]/.test(text);

    // An item with a plain name that no other has, so that it can be looked for on the screen.
    const settle = async () => {
      for (let step = 0; step < 40; step += 1) {
        const row = await selected(stage, rows);
        if (row.count === 1 && plain(row.text) && once(row.text)) return row;
        await page.keyboard.press('KeyS');
      }
      throw new Error('no plainly named item near the selection');
    };
    const inView = async (mine) => {
      const row = await settle();
      expect(row.mine).toBe(mine);
      const shown = await page.getByText(row.text, { exact: true }).all();
      expect(shown.length).toBeGreaterThan(0);
      for (const one of shown) await expect(one).toBeInViewport();
    };

    for (let pages = 0; pages < 8; pages += 1) await page.keyboard.press('PageDown');
    await inView(false);
    await page.keyboard.press('KeyQ');
    await stage.harness((h) => {
      for (let pages = 0; pages < 20; pages += 1) h.input.tap('rightTrigger');
    });
    await inView(true);
    for (let pages = 0; pages < 6; pages += 1) await page.keyboard.press('PageUp');
    await inView(true);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });
});
