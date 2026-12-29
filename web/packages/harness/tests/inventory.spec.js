// The inventory on the stage: what the page says to the game for each thing the player does, on the keyboard
// and on the pad, and what it shows of the game's answers. Items are found by what the page tells the game is
// selected, never by where the page draws them.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// The items as the game last listed them for the page.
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

const named = async (stage, text) => (await listed(stage)).find((row) => row.text === text);

// What the page has said besides asking for the list and telling its selection.
const acts = async (stage) => (await said(stage)).filter((text) => text !== 'items' && !text.startsWith('select|'));

// Clicks a row where it is drawn. Playwright's own click scrolls what it clicks into view, which moves the list
// under the pointer as nothing in the game does.
async function clickRow(page, text, button = 'left') {
  const box = await page.getByRole('listbox').getByText(text).boundingBox();
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2, { button });
}

// The menu, once the page has the list and has told the game its selection.
async function open(page, scenario) {
  const stage = await openStage(page, 'inventory', scenario);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

// Steps down the list until the named item is selected, and returns it.
async function goTo(page, stage, text) {
  for (let step = 0; step < 200; step += 1) {
    const row = await selected(stage);
    if (row?.text === text) return row;
    await page.keyboard.press('KeyS');
  }
  throw new Error(`"${text}" was never selected`);
}

test.describe('inventory', () => {
  test('the page asks for the list as it comes up and tells the game what is selected', async ({ page }) => {
    const stage = await open(page, 'typical');
    const row = await selected(stage);
    expect(await said(stage)).toEqual(['items', `select|${row.index}`]);
    expect(await listed(stage)).toHaveLength(71);
    await expect(page.getByText(row.text).first()).toBeVisible();
    // The game answers a selection with the item's card.
    const card = await stage.harness((h) => JSON.parse(h.received('update').at(-1)));
    expect(card.of).toBe(row.index);
    expect(card.card.name).toBe(row.text);
  });

  test('the keyboard moves the selection, one item for each press', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    await page.keyboard.press('KeyS');
    const second = await selected(stage);
    expect(second.index).not.toBe(first.index);
    await page.keyboard.press('KeyS');
    expect((await selected(stage)).index).not.toBe(second.index);
    await page.keyboard.press('KeyW');
    await page.keyboard.press('KeyW');
    expect((await selected(stage)).index).toBe(first.index);
    expect(await acts(stage), 'moving says nothing but the selection').toEqual([]);
  });

  test('the pad moves the selection: the d-pad, the stick, and the keyboard standing in for them', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    await stage.harness((h) => h.input.tap('dpadDown'));
    const second = await selected(stage);
    expect(second.index).not.toBe(first.index);
    await stage.harness((h) => h.input.tap('stickDown'));
    expect((await selected(stage)).index).not.toBe(second.index);
    await stage.harness((h) => h.input.tap('dpadUp'));
    expect((await selected(stage)).index).toBe(second.index);

    await page.keyboard.press('F2');
    await page.keyboard.press('ArrowUp');
    expect((await selected(stage)).index).toBe(first.index);
    expect(await page.evaluate(() => document.documentElement.dataset.mlInput)).toBe('gamepad');
  });

  test('PageDown and PageUp, and the triggers, move a window of items and stop at the ends', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    const before = (await said(stage)).length;
    await page.keyboard.press('PageUp');
    await stage.harness((h) => h.input.tap('leftTrigger'));
    expect((await said(stage)).length, 'nothing above the first item').toBe(before);

    // How far a page is: the single steps it takes to come back.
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
    expect(await stepsBack(), 'a trigger pages as the key does').toBe(paged);

    await page.keyboard.press('PageDown');
    await page.keyboard.press('PageUp');
    expect((await selected(stage)).index).toBe(first.index);
  });

  test('the mouse selects the item it is moved over', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.getByText('Cabbage').first().hover();
    expect((await selected(stage)).text).toBe('Cabbage');
  });

  test('accept uses the item its own way, and the game lists its items again', async ({ page }) => {
    const stage = await open(page, 'typical');
    const potion = await goTo(page, stage, 'Potion of Healing');
    expect(potion.count).toBe(2);
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${potion.index}|-1`]);
    await expect.poll(async () => (await named(stage, 'Potion of Healing')).count).toBe(1);

    const helmet = await goTo(page, stage, 'Steel Plate Helmet');
    expect(helmet.equipState).toBe(1);
    await stage.harness((h) => h.input.tap('south'));
    expect((await acts(stage)).at(-1)).toBe(`use|${helmet.index}|-1`);
    await expect.poll(async () => (await named(stage, 'Steel Plate Helmet')).equipState).toBe(0);
  });

  test('1 and 2 put the item in the left and the right hand', async ({ page }) => {
    const stage = await open(page, 'typical');
    const dagger = await goTo(page, stage, 'Dwarven Dagger');
    await page.keyboard.press('Digit1');
    expect(await acts(stage)).toEqual([`use|${dagger.index}|1`]);
    await expect.poll(async () => (await named(stage, 'Dwarven Dagger')).equipState, 'in the left hand').toBe(2);

    // The sword that was in the right hand gives way to the second dagger.
    const again = await selected(stage);
    await page.keyboard.press('Digit2');
    expect((await acts(stage)).at(-1)).toBe(`use|${again.index}|0`);
    await expect.poll(async () => (await named(stage, 'Dwarven Dagger')).equipState, 'in both hands').toBe(4);
    expect((await named(stage, 'Skyforge Steel Sword')).equipState).toBe(0);
    await expect(page.getByText('Both hands')).toBeVisible();
  });

  test("a right click puts a weapon in the left hand, a left click in the right, and a second left click in the left, as in the game's own menu", async ({ page }) => {
    const stage = await open(page, 'typical');
    const sword = await named(stage, 'Dawnbreaker');
    expect(sword.equipState).toBe(0);
    await clickRow(page, 'Dawnbreaker', 'right');
    expect(await acts(stage)).toEqual([`use|${sword.index}|1`]);
    await expect.poll(async () => (await named(stage, 'Dawnbreaker')).equipState, 'in the left hand').toBe(2);

    await clickRow(page, 'Dawnbreaker');
    expect((await acts(stage)).at(-1)).toBe(`use|${sword.index}|0`);
    await expect.poll(async () => (await named(stage, 'Dawnbreaker')).equipState, 'in the right hand').toBe(3);
    expect((await named(stage, 'Skyforge Steel Sword')).equipState, 'the sword that was there gave way').toBe(0);

    // Clicked again while in the right hand, it goes to the left.
    await clickRow(page, 'Dawnbreaker');
    expect((await acts(stage)).at(-1)).toBe(`use|${sword.index}|1`);
    await expect.poll(async () => (await named(stage, 'Dawnbreaker')).equipState, 'in the left hand again').toBe(2);

    // What no hand holds is used its own way, by either button.
    const pie = await named(stage, 'Apple Pie');
    await clickRow(page, 'Apple Pie', 'right');
    expect((await acts(stage)).at(-1)).toBe(`use|${pie.index}|-1`);
    expect(stage.errors).toEqual([]);
  });

  test('R drops one item at once, and X on the pad does the same', async ({ page }) => {
    const stage = await open(page, 'typical');
    const garnet = await goTo(page, stage, 'Garnet');
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual([`drop|${garnet.index}|1`]);
    await expect.poll(() => named(stage, 'Garnet')).toBeUndefined();
    await expect(page.getByText('Garnet')).toHaveCount(0);

    const ruby = await goTo(page, stage, 'Flawless Ruby');
    await stage.harness((h) => h.input.tap('west'));
    expect((await acts(stage)).at(-1)).toBe(`drop|${ruby.index}|1`);
  });

  test('of a large stack the player is asked how many to drop', async ({ page }) => {
    const stage = await open(page, 'typical');
    const flowers = await goTo(page, stage, 'Blue Mountain Flower');
    expect(flowers.count).toBe(11);
    await page.keyboard.press('KeyR');
    await expect(page.getByText(/how many/i)).toBeVisible();
    expect(await acts(stage), 'nothing is dropped before the answer').toEqual([]);

    // Fewer, fewer, more: 10 of the 11.
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`drop|${flowers.index}|10`]);
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    await expect.poll(async () => (await named(stage, 'Blue Mountain Flower')).count).toBe(1);
  });

  test('the question is answered on the pad, and B or Escape takes it back without leaving the menu', async ({ page }) => {
    const stage = await open(page, 'typical');
    const flowers = await goTo(page, stage, 'Blue Mountain Flower');

    await stage.harness((h) => h.input.tap('west'));
    await expect(page.getByText(/how many/i)).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'B answered the question only').toBe(true);

    await page.keyboard.press('KeyR');
    await expect(page.getByText(/how many/i)).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'Escape answered the question only').toBe(true);
    expect(await acts(stage)).toEqual([]);

    await stage.harness((h) => {
      h.input.tap('west');
      h.input.tap('dpadLeft');
      h.input.tap('south');
    });
    expect(await acts(stage)).toEqual([`drop|${flowers.index}|10`]);
  });

  test('the cancel key takes the question back, and the menu stays', async ({ page }) => {
    const stage = await open(page, 'typical');
    await goTo(page, stage, 'Blue Mountain Flower');
    await page.keyboard.press('KeyR');
    await expect(page.getByText(/how many/i)).toBeVisible();
    await page.keyboard.press('Tab');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await acts(stage)).toEqual([]);
  });

  test('a new list from the game rebinds the question to the item\'s new place in the list', async ({ page }) => {
    const stage = await open(page, 'typical');
    const before = await goTo(page, stage, 'Blue Mountain Flower');
    await page.keyboard.press('KeyR');
    await expect(page.getByText(/how many/i)).toBeVisible();
    await stage.harness((h) => h.event('itemAdded'));
    await expect.poll(async () => (await listed(stage)).length).toBe(72);
    await expect(page.getByText(/how many/i)).toBeVisible();
    expect(await acts(stage)).toEqual([]);

    // Every item moved one place further on in the new list; confirming uses the refreshed index, not the old one.
    await page.keyboard.press('KeyE');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect((await acts(stage))[0]).toMatch(new RegExp(`^drop\\|${before.index + 1}\\|`));
  });

  test('a quest item is not dropped: the game says no and the list stays', async ({ page }) => {
    const stage = await open(page, 'typical');
    const stone = await goTo(page, stage, 'Dragonstone');
    await page.keyboard.press('KeyR');
    expect(await acts(stage)).toEqual([`drop|${stone.index}|1`]);
    await expect.poll(() => stage.harness((h) => h.log.some((entry) => entry.way === 'note' && entry.text.includes('Quest items cannot be removed')))).toBe(true);
    // No new list comes, so the page asks for it.
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect(await named(stage, 'Dragonstone')).toBeDefined();
  });

  test('F and Y make an item a favorite, and no longer one', async ({ page }) => {
    const stage = await open(page, 'typical');
    const shield = await goTo(page, stage, 'Dwarven Shield');
    expect(shield.favorite).toBe(false);
    await page.keyboard.press('KeyF');
    expect(await acts(stage)).toEqual([`favorite|${shield.index}`]);
    await expect.poll(async () => (await named(stage, 'Dwarven Shield')).favorite).toBe(true);

    await stage.harness((h) => h.input.tap('north'));
    expect((await acts(stage)).at(-1)).toBe(`favorite|${shield.index}`);
    await expect.poll(async () => (await named(stage, 'Dwarven Shield')).favorite).toBe(false);
  });

  test('what the game lets nobody favorite stays as it was, and the page asks for the list itself', async ({ page }) => {
    const stage = await open(page, 'typical');
    const book = await goTo(page, stage, 'The Book of the Dragonborn');
    await page.keyboard.press('KeyF');
    expect(await acts(stage)).toEqual([`favorite|${book.index}`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect((await named(stage, 'The Book of the Dragonborn')).favorite).toBe(false);
  });

  test('a poison: the game asks in a message box, and the page comes up again after the answer', async ({ page }) => {
    const stage = await open(page, 'typical');
    const venom = await goTo(page, stage, 'Frostbite Venom');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${venom.index}|-1`]);
    await expect.poll(() => stage.harness((h) => h.box()?.text)).toContain('poison your Skyforge Steel Sword');
    expect(await stage.harness((h) => h.isUp()), 'the page steps aside').toBe(false);

    await stage.harness((h) => h.answer(0));
    await expect.poll(() => stage.harness((h) => h.received('show').length)).toBe(2);
    await expect.poll(async () => (await named(stage, 'Frostbite Venom')).count).toBe(2);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('Escape and B end the menu in the host', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('Escape');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);

    await page.keyboard.press('F4');
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(true);
    await stage.harness((h) => h.input.tap('east'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('the cancel key and the key that opens the inventory ask the game to close it', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('Tab');
    expect(await acts(stage)).toContain('close');
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await page.keyboard.press('F4');
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    await page.keyboard.press('KeyI');
    expect((await acts(stage)).filter((text) => text === 'close').length).toBeGreaterThan(1);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('game events: the list the page shows follows the game', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('itemAdded'));
    await expect(page.getByText('Bounty Letter')).toBeVisible();
    expect(await listed(stage)).toHaveLength(72);

    await stage.harness((h) => h.event('goldChanged'));
    await expect.poll(async () => (await named(stage, 'Gold')).count).toBe(2097);
    await goTo(page, stage, 'Gold');
    await expect(page.getByText(/2,?097/)).toBeVisible();

    await stage.harness((h) => h.event('itemRemoved'));
    await expect.poll(async () => (await listed(stage)).length).toBe(71);
    await expect(page.getByText('Bounty Letter')).toHaveCount(0);

    await stage.harness((h) => h.event('equipChanged'));
    await expect.poll(async () => (await named(stage, 'Skyforge Steel Sword')).equipState).toBe(0);

    await stage.harness((h) => h.event('relisted'));
    await stage.harness((h) => h.event('closes'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('nothing carried: no selection, and nothing to act on', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    await expect(page.getByText('Nothing here.')).toBeVisible();
    for (const key of ['KeyS', 'KeyW', 'KeyE', 'KeyR', 'KeyF', 'Digit1', 'Digit2', 'PageDown']) await page.keyboard.press(key);
    await stage.harness((h) => ['dpadDown', 'south', 'west', 'north', 'rightTrigger', 'leftShoulder', 'rightShoulder'].forEach((control) => h.input.tap(control)));
    expect(await said(stage)).toEqual(['items', 'select|-1']);

    // No key is bound to the menu in this scenario, so only the menu's cancel closes it.
    await page.keyboard.press('KeyI');
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('2,000 items: the selection stays in view as the list is paged through', async ({ page }) => {
    const stage = await open(page, 'stress');
    expect(await listed(stage)).toHaveLength(2000);
    const rows = await listed(stage);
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
    const inView = async () => {
      const row = await settle();
      const shown = await page.getByText(row.text, { exact: true }).all();
      expect(shown.length).toBeGreaterThan(0);
      for (const one of shown) await expect(one).toBeInViewport();
    };

    for (let pages = 0; pages < 12; pages += 1) await page.keyboard.press('PageDown');
    await inView();
    await stage.harness((h) => {
      for (let pages = 0; pages < 12; pages += 1) h.input.tap('rightTrigger');
    });
    await inView();
    for (let pages = 0; pages < 5; pages += 1) await page.keyboard.press('PageUp');
    await inView();
    await stage.harness((h) => {
      for (let steps = 0; steps < 30; steps += 1) h.input.tap('dpadDown');
    });
    await inView();

    // The item under the selection can still be acted on, by its place in the game's list.
    const row = await selected(stage, rows);
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${row.index}|-1`]);
    expect(stage.errors).toEqual([]);
  });

  test('2,000 items: how long the list takes to come up and to move through', async ({ page }) => {
    const stage = await open(page, 'stress');
    const times = await stage.harness(async (h) => {
      const selects = () => h.sent('menu').filter((text) => text.startsWith('select|')).length;
      // From the show to the second frame with the list on it, the page warm.
      h.close();
      const before = selects();
      const shown = performance.now();
      h.open();
      while (selects() === before) await new Promise((resolve) => setTimeout(resolve, 1));
      await new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(resolve)));
      const up = performance.now() - shown;
      // Thirty steps down: the page's own work for each, with the layout it leaves to be done. Frames are not
      // counted: a browser without a screen keeps its own time for those.
      const moved = performance.now();
      for (let step = 0; step < 30; step += 1) {
        h.input.tap('dpadDown');
        for (let turn = 0; turn < 8; turn += 1) await Promise.resolve();
        document.body.getBoundingClientRect();
      }
      return { up: Math.round(up), step: Math.round(((performance.now() - moved) / 30) * 10) / 10 };
    });
    const timing = `2,000 items: on screen ${times.up} ms after the show, ${times.step} ms of work for each step down`;
    test.info().annotations.push({ type: 'timing', description: timing });
    console.log(`[inventory, ${test.info().project.name}] ${timing}`);
    expect(times.up, 'the list is on screen within three seconds').toBeLessThan(3000);
    expect(times.step, 'a step leaves most of a frame free').toBeLessThan(50);
  });
});
