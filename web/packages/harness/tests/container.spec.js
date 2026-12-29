// The container menu on the stage: what the page says to the game for each thing the player does, on the
// keyboard and on the pad, and what it shows of the game's answers. Items are found by what the page tells the
// game is selected, never by where the page draws them.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// The items of both sides as the game last listed them for the page.
const listed = (stage) =>
  stage.harness((h) => {
    const updates = h.received('update');
    for (let at = updates.length - 1; at >= 0; at -= 1) {
      const { items } = JSON.parse(updates[at]);
      if (items) return items;
    }
    return null;
  });

// The item the page last told the game is selected, as the game listed it (or as in `rows`, a list already
// in hand). Null when none is.
async function selected(stage, rows) {
  const index = await stage.harness((h) => Number(h.sent('menu').findLast((text) => text.startsWith('select|'))?.slice(7) ?? -1));
  return (rows ?? (await listed(stage)))?.find((row) => row.index === index) ?? null;
}

// The named item on one side: the player's (mine) or the container's.
const named = async (stage, text, mine) => (await listed(stage)).find((row) => row.text === text && row.mine === mine);

// What the page has said besides asking for the list and telling its selection.
const acts = async (stage) => (await said(stage)).filter((text) => text !== 'items' && !text.startsWith('select|'));

// What the page was shown with.
const shownWith = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)).state);

// The card the game last sent.
const card = (stage) => stage.harness((h) => h.received('update').map((text) => JSON.parse(text)).findLast((message) => message.card)?.card);

// The menu, once the page has the list and has told the game its selection.
async function open(page, scenario) {
  const stage = await openStage(page, 'container', scenario);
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

test.describe('container', () => {
  test('the page comes up on the container\'s side, with both sides in the one list', async ({ page }) => {
    const stage = await open(page, 'typical');
    expect(await shownWith(stage)).toEqual({
      closeKeys: [],
      hands: true,
      menu: 'container',
      mode: 0,
      sides: true,
      takeAll: true,
      title: 'Bandit Chief',
      transfer: true,
      verbs: ['Take', 'Give'],
      weightless: true,
    });
    const row = await selected(stage);
    expect(await said(stage)).toEqual(['items', `select|${row.index}`]);
    expect(row.mine).toBe(false);
    const rows = await listed(stage);
    expect(rows.filter((one) => !one.mine)).toHaveLength(12);
    expect(rows.filter((one) => one.mine)).toHaveLength(71);
    await expect(page.getByText('Bandit Chief').first()).toBeVisible();
    await expect(page.getByText(row.text).first()).toBeVisible();
  });

  test('up and down stay on one side; Q and the shoulders change sides', async ({ page }) => {
    const stage = await open(page, 'typical');
    for (let step = 0; step < 14; step += 1) {
      await page.keyboard.press('KeyS');
      expect((await selected(stage)).mine, 'thirteen steps through twelve items').toBe(false);
    }
    await page.keyboard.press('KeyQ');
    expect((await selected(stage)).mine).toBe(true);
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect((await selected(stage)).mine).toBe(true);
    await page.keyboard.press('KeyQ');
    expect((await selected(stage)).mine).toBe(false);

    await stage.harness((h) => h.input.tap('rightShoulder'));
    expect((await selected(stage)).mine).toBe(true);
    await stage.harness((h) => h.input.tap('leftShoulder'));
    expect((await selected(stage)).mine).toBe(false);

    // Left and right step the page's categories: the game hears of nothing but the selection.
    await stage.harness((h) => h.input.tap('dpadRight'));
    await stage.harness((h) => h.input.tap('stickLeft'));
    expect(await acts(stage)).toEqual([]);
  });

  test('PageDown and PageUp, and the triggers, move a window of items on the side in view', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyQ');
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
    expect((await selected(stage)).mine).toBe(true);
    expect(await stepsBack(), 'a trigger pages as the key does').toBe(paged);
    const before = (await said(stage)).length;
    await stage.harness((h) => h.input.tap('leftTrigger'));
    await page.keyboard.press('PageUp');
    expect((await said(stage)).length, 'nothing above the first item').toBe(before);
  });

  test('accept takes the selected item, and the game lists both sides again', async ({ page }) => {
    const stage = await open(page, 'typical');
    const gem = await goTo(page, stage, 'Amethyst');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${gem.index}|0`]);
    await expect.poll(() => named(stage, 'Amethyst', true)).toBeDefined();
    expect(await named(stage, 'Amethyst', false)).toBeUndefined();

    // On the pad it is A.
    const next = await goTo(page, stage, 'Steel Armor');
    await stage.harness((h) => h.input.tap('south'));
    expect((await acts(stage)).at(-1)).toBe(`transfer|${next.index}|0`);
    await expect.poll(() => named(stage, 'Steel Armor', true)).toBeDefined();
  });

  test('a plain press takes every one of what weighs nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    const gold = await goTo(page, stage, 'Gold');
    expect(gold.count).toBe(87);
    await page.keyboard.press('KeyE');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await acts(stage)).toEqual([`transfer|${gold.index}|0`]);
    await expect.poll(async () => (await named(stage, 'Gold', true)).count).toBe(1934);
    expect(await named(stage, 'Gold', false)).toBeUndefined();
  });

  test('of a large stack that weighs something the player is asked how many to take', async ({ page }) => {
    const stage = await open(page, 'typical');
    const mead = await goTo(page, stage, 'Nord Mead');
    expect(mead.count).toBe(6);
    await page.keyboard.press('KeyE');
    await expect(page.getByText(/take how many/i)).toBeVisible();
    expect(await acts(stage)).toEqual([]);
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${mead.index}|4`]);
    await expect.poll(async () => (await named(stage, 'Nord Mead', false)).count).toBe(2);
    expect((await named(stage, 'Nord Mead', true)).count).toBe(10);
  });

  test('on the player\'s side accept gives, and a large stack is asked about', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyQ');
    const garnet = await goTo(page, stage, 'Garnet');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${garnet.index}|0`]);
    await expect.poll(() => named(stage, 'Garnet', false)).toBeDefined();

    const flowers = await goTo(page, stage, 'Blue Mountain Flower');
    await stage.harness((h) => h.input.tap('south'));
    await expect(page.getByText(/give how many/i)).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'B answered the question only').toBe(true);

    await stage.harness((h) => {
      h.input.tap('south');
      h.input.tap('south');
    });
    expect((await acts(stage)).at(-1)).toBe(`transfer|${flowers.index}|11`);
    await expect.poll(async () => (await named(stage, 'Blue Mountain Flower', false))?.count).toBe(11);
  });

  test('R takes everything, and the game closes the menu', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual(['takeall']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);

    await page.keyboard.press('F4');
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    await expect.poll(async () => (await listed(stage)).filter((row) => !row.mine).length).toBe(0);
    await expect(page.getByText('Nothing here.')).toBeVisible();
  });

  test('X on the pad takes everything; on the player\'s side there is nothing to take', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyQ');
    await page.keyboard.press('KeyR');
    await stage.harness((h) => h.input.tap('west'));
    expect(await acts(stage)).toEqual([]);

    await page.keyboard.press('KeyQ');
    await stage.harness((h) => h.input.tap('west'));
    expect(await acts(stage)).toEqual(['takeall']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
  });

  test('1 and 2 take one of the item and put it in a hand', async ({ page }) => {
    const stage = await open(page, 'typical');
    const axe = await goTo(page, stage, 'Orcish Battleaxe');
    await page.keyboard.press('Digit2');
    expect(await acts(stage)).toEqual([`use|${axe.index}|0`]);
    await expect.poll(async () => (await named(stage, 'Orcish Battleaxe', true))?.equipState, 'held in both hands').toBe(4);
    expect((await named(stage, 'Skyforge Steel Sword', true)).equipState).toBe(0);
  });

  test('a quest item is not given: the game says no, and the page asks for the list itself', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyQ');
    const stone = await goTo(page, stage, 'Dragonstone');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${stone.index}|0`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect(await named(stage, 'Dragonstone', true)).toBeDefined();
  });

  test('stealing: what is taken is marked stolen on its card', async ({ page }) => {
    const stage = await open(page, 'steal');
    expect((await shownWith(stage)).mode).toBe(1);
    const ring = await goTo(page, stage, 'Gold Diamond Ring');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${ring.index}|0`]);
    await expect.poll(() => named(stage, 'Gold Diamond Ring', true)).toBeDefined();

    await page.keyboard.press('KeyQ');
    await goTo(page, stage, 'Gold Diamond Ring');
    await expect.poll(async () => (await card(stage)).name).toBe('Gold Diamond Ring');
    expect((await card(stage)).stolen).toBe(true);
  });

  test('picking a pocket: each item has its chance, and a clumsy take ends the menu', async ({ page }) => {
    const stage = await open(page, 'pickpocket');
    expect((await shownWith(stage)).mode).toBe(2);
    await goTo(page, stage, 'Gold');
    await expect.poll(async () => (await card(stage)).pickpocketChance).toBe(61);

    // Take all is offered, and the game takes nothing in a pocket.
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual(['takeall']);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect((await listed(stage)).filter((row) => !row.mine)).toHaveLength(7);

    const dagger = await goTo(page, stage, 'Steel Dagger');
    await page.keyboard.press('KeyE');
    expect((await acts(stage)).at(-1)).toBe(`transfer|${dagger.index}|0`);
    await expect.poll(() => stage.harness((h) => h.isUp()), 'Nazeem noticed').toBe(false);
  });

  test('a follower: no taking everything, and no more than they can carry', async ({ page }) => {
    const stage = await open(page, 'follower');
    expect(await shownWith(stage)).toMatchObject({ title: 'Lydia', mode: 3, takeAll: false });
    await page.keyboard.press('KeyR');
    await stage.harness((h) => h.input.tap('west'));
    expect(await acts(stage)).toEqual([]);

    await page.keyboard.press('KeyQ');
    const bone = await goTo(page, stage, 'Dragon Bone');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${bone.index}|0`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length, 'too heavy: no new list comes').toBe(2);
    expect((await named(stage, 'Dragon Bone', true)).count).toBe(3);
    expect((await named(stage, 'Dragon Bone', false)).count).toBe(8);

    const garnet = await goTo(page, stage, 'Garnet');
    await page.keyboard.press('KeyE');
    expect((await acts(stage)).at(-1)).toBe(`transfer|${garnet.index}|0`);
    await expect.poll(() => named(stage, 'Garnet', false)).toBeDefined();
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

  test('game events: the list the page shows follows the game', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('itemAdded'));
    await expect.poll(async () => (await named(stage, 'Gold', false)).count).toBe(117);
    await goTo(page, stage, 'Gold');
    await expect(page.getByRole('option', { selected: true })).toContainText('(117)');

    await stage.harness((h) => h.event('itemAdded'));
    await goTo(page, stage, 'Iron Dagger');
    await expect(page.getByText('Iron Dagger').first()).toBeVisible();

    await stage.harness((h) => h.event('itemRemoved'));
    await expect.poll(() => named(stage, 'Iron Dagger', false)).toBeUndefined();

    await stage.harness((h) => h.event('relisted'));
    await stage.harness((h) => h.event('closes'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('an empty container and nothing carried: no selection on either side', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect((await shownWith(stage)).title).toBe('Container');
    await expect(page.getByText('Container').first()).toBeVisible();
    await expect(page.getByText('Nothing here.')).toBeVisible();
    for (const key of ['KeyS', 'KeyE', 'Digit1', 'KeyQ', 'KeyE', 'KeyR', 'PageDown']) await page.keyboard.press(key);
    await stage.harness((h) => ['dpadDown', 'south', 'north', 'west', 'rightTrigger', 'leftShoulder', 'south'].forEach((control) => h.input.tap(control)));
    expect(await acts(stage)).toEqual([]);
    expect((await said(stage)).filter((text) => text.startsWith('select|')).every((text) => text === 'select|-1')).toBe(true);

    // Take all is the one thing an empty container still lets the player ask for.
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual(['takeall']);
    expect(stage.errors).toEqual([]);
  });

  test('storing in an empty chest: the container\'s side is empty, the player\'s is not', async ({ page }) => {
    const stage = await open(page, 'storing');
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    await expect(page.getByText('Nothing here.')).toBeVisible();
    await page.keyboard.press('KeyQ');
    const row = await selected(stage);
    expect(row.mine).toBe(true);
    await expect(page.getByText('Nothing here.')).toHaveCount(0);
  });

  test('2,000 items on two sides: the selection stays in view as each side is paged through', async ({ page }) => {
    const stage = await open(page, 'stress');
    const rows = await listed(stage);
    expect(rows).toHaveLength(2000);
    expect(rows.filter((row) => !row.mine)).toHaveLength(500);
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

    // The item under the selection can still be given, by its place in the game's list.
    const row = await selected(stage, rows);
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${row.index}|0`]);
    expect(stage.errors).toEqual([]);
  });

  test('Currently Equipped: over the card of a weapon, the one in hand, with what the swap changes in green or red', async ({ page }) => {
    const stage = await open(page, 'typical');
    await goTo(page, stage, 'Orcish Battleaxe');
    const versus = stage.frame.locator('.versus');
    await expect(versus).toContainText('Currently Equipped');
    await expect(versus).toContainText('Skyforge Steel Sword');
    // The battleaxe does 8 more damage and is worth 95 more (better), and weighs 13 more (worse).
    await expect(versus.locator('.gain.better')).toHaveText(['+8', '+95']);
    await expect(versus.locator('.gain.worse')).toHaveText(['+13']);
    // It stands over the selected item's card.
    const over = await versus.boundingBox();
    const under = await stage.frame.locator('.card:not(.versus)').boundingBox();
    expect(over.y + over.height).toBeLessThanOrEqual(under.y);

    // Something with nothing to weigh it against has the card alone.
    await goTo(page, stage, 'Potion of Minor Healing');
    await expect(versus).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('Currently Equipped: armor is weighed against what is worn in its slot, and less weight is better', async ({ page }) => {
    const stage = await open(page, 'typical');
    await goTo(page, stage, 'Steel Armor');
    const versus = stage.frame.locator('.versus');
    await expect(versus).toContainText('Steel Plate Armor');
    await expect(versus.locator('.gain.worse')).toHaveText(['−9', '−350']);
    await expect(versus.locator('.gain.better')).toHaveText(['−3']);
    expect(stage.errors).toEqual([]);
  });
});
