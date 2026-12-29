// The gift menu on the stage: what the page says to the game for each thing the player does, on the keyboard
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

// What the page was shown with.
const shownWith = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)).state);

// The menu, once the page has the list and has told the game its selection.
async function open(page, scenario) {
  const stage = await openStage(page, 'gift', scenario);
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

test.describe('gift', () => {
  test('the page comes up with what may be given, all of it the player\'s', async ({ page }) => {
    const stage = await open(page, 'typical');
    expect(await shownWith(stage)).toEqual({ closeKeys: [], menu: 'gift', title: 'Lucia', transfer: true, verbs: ['Take', 'Give'] });
    const rows = await listed(stage);
    expect(rows).toHaveLength(13);
    expect(rows.every((row) => row.mine)).toBe(true);
    const row = await selected(stage);
    expect(await said(stage)).toEqual(['items', `select|${row.index}`]);
    await expect(page.getByText(/Lucia/).first()).toBeVisible();
    await expect(page.getByText(row.text).first()).toBeVisible();
    await expect(page.getByText('Give').first()).toBeVisible();
  });

  test('the keyboard and the pad move the selection, one item for each press', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    await page.keyboard.press('KeyS');
    const second = await selected(stage);
    expect(second.index).not.toBe(first.index);
    await page.keyboard.press('ArrowDown');
    const third = await selected(stage);
    await stage.harness((h) => h.input.tap('dpadUp'));
    expect((await selected(stage)).index).toBe(second.index);
    await stage.harness((h) => h.input.tap('stickDown'));
    expect((await selected(stage)).index).toBe(third.index);
    await page.keyboard.press('KeyW');
    await page.keyboard.press('ArrowUp');
    expect((await selected(stage)).index).toBe(first.index);

    // A step up from the first item goes round to the last, and a step down from there comes back.
    expect(first.text).toBe('Apple Pie');
    await page.keyboard.press('KeyW');
    expect((await selected(stage)).text).toBe('Yellow Book of Riddles');
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect((await selected(stage)).index).toBe(first.index);
  });

  test('there is one side only: Q and the shoulders say nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    const before = await said(stage);
    await page.keyboard.press('KeyQ');
    await stage.harness((h) => ['leftShoulder', 'rightShoulder'].forEach((control) => h.input.tap(control)));
    expect(await said(stage)).toEqual(before);
    await expect(page.getByText('Carried')).toHaveCount(0);
  });

  // Thirteen rows are a little more than the window under the filter's field holds: two pages.
  test('PageDown and PageUp, and the triggers, go to the ends of the list and stop there', async ({ page }) => {
    const stage = await open(page, 'typical');
    const rows = await listed(stage);
    const first = await selected(stage);
    await page.keyboard.press('PageDown');
    await page.keyboard.press('PageDown');
    const last = await selected(stage);
    expect(last.text).toBe('Yellow Book of Riddles');
    const before = (await said(stage)).length;
    await page.keyboard.press('PageDown');
    await stage.harness((h) => h.input.tap('rightTrigger'));
    expect((await said(stage)).length, 'paging stops at the last item').toBe(before);
    await stage.harness((h) => ['leftTrigger', 'leftTrigger'].forEach((control) => h.input.tap(control)));
    expect((await selected(stage)).index).toBe(first.index);
    await stage.harness((h) => ['rightTrigger', 'rightTrigger'].forEach((control) => h.input.tap(control)));
    expect((await selected(stage)).index).toBe(last.index);
    await page.keyboard.press('PageUp');
    await page.keyboard.press('PageUp');
    expect((await selected(stage)).index).toBe(first.index);
    expect(rows).toHaveLength(13);
  });

  test('accept gives the selected item, and it is gone from the list', async ({ page }) => {
    const stage = await open(page, 'typical');
    const doll = await goTo(page, stage, "Child's Doll");
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${doll.index}|0`]);
    await expect.poll(async () => (await listed(stage)).length).toBe(12);
    expect(await named(stage, "Child's Doll")).toBeUndefined();
    await expect(page.getByText("Child's Doll")).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'the menu stays for another gift').toBe(true);
  });

  test('a plain press gives one of a small stack, on the pad too', async ({ page }) => {
    const stage = await open(page, 'typical');
    const rolls = await goTo(page, stage, 'Sweet Roll');
    expect(rolls.count).toBe(3);
    await stage.harness((h) => h.input.tap('south'));
    expect(await acts(stage)).toEqual([`transfer|${rolls.index}|0`]);
    await expect.poll(async () => (await named(stage, 'Sweet Roll')).count).toBe(2);
    await expect(page.getByText(/how many/i)).toHaveCount(0);
  });

  test('of a large stack the player is asked how many to give', async ({ page }) => {
    const stage = await open(page, 'typical');
    const apples = await goTo(page, stage, 'Red Apple');
    expect(apples.count).toBe(7);
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Give how many of Red Apple?')).toBeVisible();
    await expect(page.getByText('7 of 7')).toBeVisible();
    expect(await acts(stage)).toEqual([]);
    for (let fewer = 0; fewer < 4; fewer += 1) await page.keyboard.press('KeyA');
    await expect(page.getByText('3 of 7')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${apples.index}|3`]);
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    await expect.poll(async () => (await named(stage, 'Red Apple')).count).toBe(4);
  });

  test('the question is answered on the pad, and B and cancel take it back', async ({ page }) => {
    const stage = await open(page, 'typical');
    const taffy = await goTo(page, stage, 'Long Taffy Treat');
    expect(taffy.count).toBe(12);
    await stage.harness((h) => h.input.tap('south'));
    await expect(page.getByText('12 of 12')).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'B answered the question only').toBe(true);

    await page.keyboard.press('KeyE');
    await expect(page.getByText(/how many/i)).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await stage.harness((h) => h.isUp()), 'Escape answered the question only').toBe(true);

    await page.keyboard.press('KeyE');
    await page.keyboard.press('Tab');
    await expect(page.getByText(/how many/i)).toHaveCount(0);
    expect(await acts(stage)).toEqual([]);

    await stage.harness((h) => {
      h.input.tap('south');
      for (let fewer = 0; fewer < 2; fewer += 1) h.input.tap('dpadLeft');
      h.input.tap('dpadRight');
    });
    await expect(page.getByText('11 of 12')).toBeVisible();
    await stage.harness((h) => h.input.tap('south'));
    expect(await acts(stage)).toEqual([`transfer|${taffy.index}|11`]);
    await expect.poll(async () => (await named(stage, 'Long Taffy Treat')).count).toBe(1);
  });

  test('nothing here is dropped, held or made a favorite: R, X, F, Y, 1 and 2 say nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    for (const key of ['KeyR', 'KeyF', 'Digit1', 'Digit2']) await page.keyboard.press(key);
    await stage.harness((h) => ['west', 'north'].forEach((control) => h.input.tap(control)));
    expect(await acts(stage)).toEqual([]);
    await expect(page.getByText('Left hand')).toHaveCount(0);
    await expect(page.getByText('Favorite')).toHaveCount(0);
  });

  test('taking a gift: the items are the other one\'s, and accept takes', async ({ page }) => {
    const stage = await open(page, 'taking');
    expect((await shownWith(stage)).title).toBe('Eorlund Gray-Mane');
    const rows = await listed(stage);
    expect(rows).toHaveLength(6);
    expect(rows.every((row) => row.mine === false)).toBe(true);
    await expect(page.getByText('Take').first()).toBeVisible();

    const sword = await goTo(page, stage, 'Skyforge Steel Sword');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`transfer|${sword.index}|0`]);
    await expect.poll(async () => (await listed(stage)).length).toBe(5);

    const arrows = await named(stage, 'Steel Arrow');
    expect(arrows.count).toBe(50);
    await goTo(page, stage, 'Steel Arrow');
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Take how many of Steel Arrow?')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect((await acts(stage)).at(-1)).toBe(`transfer|${arrows.index}|50`);
    await expect.poll(async () => (await listed(stage)).length).toBe(4);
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
    await expect.poll(async () => (await named(stage, 'Sweet Roll')).count, 'more of what is there joins its stack').toBe(4);
    await stage.harness((h) => h.event('itemAdded'));
    await expect(page.getByText('Troll Skull')).toBeVisible();
    expect(await listed(stage)).toHaveLength(14);

    await stage.harness((h) => h.event('itemRemoved'));
    await expect.poll(async () => (await listed(stage)).length).toBe(13);
    await expect(page.getByText('Troll Skull')).toHaveCount(0);

    await stage.harness((h) => h.event('relisted'));
    await stage.harness((h) => h.event('closes'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('nothing to give, to someone with no name', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect((await shownWith(stage)).title).toBe('Gift');
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    await expect(page.getByText('Nothing here.')).toBeVisible();
    for (const key of ['KeyS', 'KeyE', 'KeyR', 'KeyD', 'PageDown']) await page.keyboard.press(key);
    await stage.harness((h) => ['dpadDown', 'south', 'west', 'north', 'rightTrigger'].forEach((control) => h.input.tap(control)));
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('1,500 items: the selection stays in view as the list is paged through', async ({ page }) => {
    const stage = await open(page, 'stress');
    const rows = await listed(stage);
    expect(rows.length).toBeGreaterThanOrEqual(1500);
    const once = (text) => rows.filter((row) => row.text === text).length === 1;
    const plain = (text) => text.length > 5 && text.length < 60 && text === text.trim() && !/\s\s|[\n\t]/.test(text);

    // An item with a plain name that no other has, so that it can be looked for on the screen.
    const inView = async () => {
      for (let step = 0; step < 40; step += 1) {
        const row = await selected(stage, rows);
        if (row.count === 1 && plain(row.text) && once(row.text)) {
          const shown = await page.getByText(row.text, { exact: true }).all();
          expect(shown.length).toBeGreaterThan(0);
          for (const one of shown) await expect(one).toBeInViewport();
          return;
        }
        await page.keyboard.press('KeyS');
      }
      throw new Error('no plainly named item near the selection');
    };

    for (let pages = 0; pages < 12; pages += 1) await page.keyboard.press('PageDown');
    await inView();
    await stage.harness((h) => {
      for (let pages = 0; pages < 30; pages += 1) h.input.tap('rightTrigger');
    });
    await inView();
    for (let pages = 0; pages < 9; pages += 1) await page.keyboard.press('PageUp');
    await inView();
    await stage.harness((h) => {
      for (let pages = 0; pages < 400; pages += 1) h.input.tap('leftTrigger');
    });
    await inView();
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });
});
