// The crafting menu on its stand-in: the list and what is selected, making and improving, alchemy's mix,
// enchanting's categories, strength and name, and what the game asks in boxes of its own.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const updates = (stage) => stage.harness((h) => h.received('update').map((text) => JSON.parse(text)));
const lastList = async (stage) => (await updates(stage)).filter((update) => update.items).at(-1);
const lastShow = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)));
const since = async (stage, from) => (await said(stage)).slice(from);
const isUp = (stage) => stage.harness((h) => h.isUp());
const box = (stage) => stage.harness((h) => h.box());
const tap = (stage, ...controls) => stage.harness((h, all) => all.forEach((control) => h.input.tap(control)), controls);

async function press(page, ...codes) {
  for (const code of codes) await page.keyboard.press(code);
}

async function pressTimes(page, code, times) {
  for (let step = 0; step < times; step += 1) await page.keyboard.press(code);
}

// What the page said from an act on, its own answer to the act first. (Where the game answers with a new
// list, the page tells it the selection again a moment later.)
async function after(stage, act) {
  const from = (await said(stage)).length;
  await act();
  return since(stage, from);
}

// A hint in the bar at the foot, by its words; all of them; and the bar's hint to click.
const hint = (page, word) => page.locator('.foot .hints .label').filter({ hasText: new RegExp(`^${word}$`) });
const hints = (page) => page.locator('.foot .hints .label').allTextContents();
const hintButton = (page, word) => page.locator('.foot .hint').filter({ hasText: word });
// The workbench's name, and how many the list has.
const title = (page) => page.locator('.list h2');
const count = (page) => page.locator('.list .count');
// The rows the list has drawn, and the one the keys are on.
const rows = (page) => page.locator('.list [role=option]');
const current = (page) => page.locator('.list [role=option][aria-selected=true]');
// What stands under the card: a recipe's needs, or what is chosen.
const bench = (page) => page.locator('.bench');
const picked = (page) => page.locator('.bench .slot.filled');
const card = (page) => page.locator('.card .itemcard');
// A recipe's needs as "wants name carried": "5 Iron Ingot 9".
const needsOf = (page) =>
  page
    .locator('.bench .need')
    .evaluateAll((needs) => needs.map((need) => [need.querySelector('.wants').textContent, need.querySelector('.name').textContent, need.querySelector('.have').textContent.replace('carried', '')].map((text) => text.trim()).join(' ')));
// The column of categories at the left: one by its words, all their words, and the one the list is in.
const cat = (page, word) => page.locator('.rail .cat').filter({ has: page.locator('.word', { hasText: new RegExp(`^${word}$`) }) });
const catWords = (page) => page.locator('.rail .cat .word').allTextContents();
const catHere = (page) => page.locator('.rail .cat[aria-current=true] .word');

// The last list in the page's order: by name, then by the game's number. Sorted where the page is, so the
// order is this browser's.
const listed = (stage) =>
  stage.harness((h) =>
    h
      .received('update')
      .map((text) => JSON.parse(text))
      .filter((update) => update.items)
      .at(-1)
      .items.sort((a, b) => (a.text ?? '').localeCompare(b.text ?? '') || a.index - b.index),
  );

// A row's name as the player reads it.
const label = (row) => (row.text ?? '').trim() || 'Unnamed';

const sizes = [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }];
// Is every one of these inside the screen, and above the bar at the foot?
const onScreen = (page, selector) =>
  page.evaluate((selector) => {
    const bar = document.querySelector('.foot .bar').getBoundingClientRect();
    return [...document.querySelectorAll(selector)]
      .filter((element) => element.offsetWidth)
      .every((element) => {
        const box = element.getBoundingClientRect();
        return box.left >= 0 && box.top >= 0 && box.right <= window.innerWidth && box.bottom <= bar.top + 1;
      });
  }, selector);

test.describe('crafting', () => {
  test('comes up on the first recipe by name, with its card and what it needs', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toEqual(['items', 'select|12']);
    expect((await lastShow(stage)).state).toEqual({ selected: -1, category: -1 });
    await expect(title(page)).toHaveText('Blacksmith Forge');
    await expect(count(page)).toHaveText('59');
    await expect(current(page)).toContainText('Banded Iron Armor');
    await expect(card(page).locator('h2')).toHaveText('Banded Iron Armor');
    await expect(page.getByText('Requires', { exact: true })).toBeVisible();
    await expect.poll(() => needsOf(page)).toEqual(['5 Iron Ingot 9', '1 Corundum Ingot 2', '3 Leather Strips 14']);
    await expect(hint(page, 'Craft'), "the game's name for making").toBeVisible();
    expect(await hints(page)).toEqual(['Craft', 'Zoom', 'Category', 'Sort', 'Close']);

    const all = await updates(stage);
    expect(all.at(-1)).toEqual({
      needs: [
        { Name: 'Iron Ingot', RequiredCount: 5, PlayerCount: 9 },
        { Name: 'Corundum Ingot', RequiredCount: 1, PlayerCount: 2 },
        { Name: 'Leather Strips', RequiredCount: 3, PlayerCount: 14 },
      ],
      of: 12,
      needsTitle: 'Requires',
    });
    expect(all.at(-2)).toMatchObject({ of: 12, card: { name: 'Banded Iron Armor' } });
    expect(all[0]).toMatchObject({ title: 'Blacksmith Forge', kind: 'recipes', craft: false, buttons: ['Craft', 'Exit', '', ''] });
    expect(all[0].items).toHaveLength(59);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('3D model of "Banded Iron Armor"'));
  });

  test('the keyboard: S and W step and wrap, PageDown and PageUp page to the ends and no further', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await press(page, 'KeyS', 'KeyS', 'KeyW', 'KeyW', 'KeyW');
    expect(await since(stage, 2)).toEqual(['select|13', 'select|38', 'select|13', 'select|12', 'select|20']);
    await expect(current(page)).toContainText('Steel Warhammer');
    await expect(current(page)).toBeInViewport();
    await expect(rows(page).filter({ hasText: 'Banded Iron Armor' }), 'only the rows in the window are drawn').toHaveCount(0);
    await press(page, 'KeyS');
    expect((await said(stage)).at(-1), 'down from the last row is the first').toBe('select|12');

    const order = (await listed(stage)).map((row) => row.index);
    await press(page, 'PageDown');
    const paged = Number((await said(stage)).at(-1).split('|')[1]);
    expect(order.indexOf(paged), 'a window of rows at a time').toBeGreaterThan(5);
    await press(page, 'PageDown', 'PageDown', 'PageDown', 'PageDown', 'PageDown');
    expect((await said(stage)).at(-1)).toBe('select|20');
    const atEnd = (await said(stage)).length;
    await press(page, 'PageDown');
    expect(await said(stage), 'PageDown at the end does not wrap').toHaveLength(atEnd);

    await press(page, 'PageUp', 'PageUp', 'PageUp', 'PageUp', 'PageUp', 'PageUp');
    expect((await said(stage)).at(-1)).toBe('select|12');
    const atTop = (await said(stage)).length;
    await press(page, 'PageUp');
    expect(await said(stage)).toHaveLength(atTop);
    await expect.poll(() => needsOf(page), 'the card of the row it ended on').toContain('5 Iron Ingot 9');
  });

  test('the pad: the d-pad and the stick step, the triggers page', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await tap(stage, 'dpadDown', 'stickDown', 'dpadUp', 'stickUp', 'dpadUp');
    expect(await since(stage, 2)).toEqual(['select|13', 'select|38', 'select|13', 'select|12', 'select|20']);
    expect(await page.evaluate(() => document.documentElement.dataset.mlInput)).toBe('gamepad');

    await tap(stage, 'leftTrigger', 'leftTrigger', 'leftTrigger', 'leftTrigger', 'leftTrigger', 'leftTrigger');
    expect((await said(stage)).at(-1)).toBe('select|12');
    await tap(stage, 'rightTrigger', 'rightTrigger', 'rightTrigger', 'rightTrigger', 'rightTrigger', 'rightTrigger');
    expect((await said(stage)).at(-1)).toBe('select|20');
    const atEnd = (await said(stage)).length;
    await tap(stage, 'rightTrigger');
    expect(await said(stage)).toHaveLength(atEnd);
    await expect(current(page)).toContainText('Steel Warhammer');
    await expect(current(page)).toBeInViewport();
  });

  test('the mouse: a row is selected by moving over it and made with a click, and the hints are buttons', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const order = await listed(stage);
    await page.waitForTimeout(700); // the plate has risen
    const third = await rows(page).nth(3).boundingBox();
    await page.mouse.move(third.x + 200, third.y + 10);
    await page.mouse.move(third.x + 210, third.y + 20);
    await expect.poll(async () => (await said(stage)).at(-1)).toBe(`select|${order[3].index}`);
    await expect(card(page).locator('h2')).toHaveText(label(order[3]));

    await rows(page).nth(5).click();
    expect((await said(stage)).slice(-2)).toEqual([`select|${order[5].index}`, `make|${order[5].index}`]);
    await expect.poll(() => box(stage)).toEqual({ text: `Would you like to create ${order[5].text}?`, buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(1));
    await expect.poll(() => isUp(stage)).toBe(true);
    await expect.poll(async () => (await said(stage)).at(-1)).toBe(`select|${order[5].index}`);

    expect((await after(stage, () => hintButton(page, 'Craft').click()))[0], 'the hint makes what the keys are on').toBe(`make|${order[5].index}`);
    await expect.poll(() => box(stage)).not.toBe(null);
    await stage.harness((h) => h.answer(1));
    await expect.poll(() => isUp(stage)).toBe(true);

    await page.mouse.move(third.x + 220, third.y + 30);
    await page.mouse.wheel(0, 120);
    await expect.poll(async () => (await said(stage)).at(-1), 'the wheel moves the list three rows under the pointer').toBe(`select|${order[6].index}`);
    await expect(rows(page).filter({ hasText: label(order[0]) })).not.toBeInViewport();

    await hintButton(page, 'Close').click();
    expect((await said(stage)).at(-1)).toBe('close');
    expect(await isUp(stage)).toBe(false);
  });

  test('making: the game asks in a box of its own, and the page comes back on its recipe', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => needsOf(page)).toContain('5 Iron Ingot 9');
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('make|12');
    await expect.poll(() => box(stage)).toEqual({ text: 'Would you like to create Banded Iron Armor?', buttons: ['Yes', 'No'] });
    expect(await stage.harness((h) => h.state())).toBe('aside');
    await press(page, 'KeyS');
    expect((await said(stage)).at(-1), 'a page that is aside hears no keys').toBe('make|12');

    await stage.harness((h) => h.answer(1));
    await expect.poll(() => since(stage, 3), 'No: the page comes back and asks again').toEqual(['items', 'select|12']);
    expect((await lastShow(stage)).state).toEqual({ selected: 12, category: -1 });
    await expect.poll(() => needsOf(page)).toContain('5 Iron Ingot 9');

    await tap(stage, 'south');
    expect((await said(stage)).at(-1)).toBe('make|12');
    await expect.poll(() => box(stage)).not.toBe(null);
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => since(stage, 6)).toEqual(['items', 'select|12']);
    await expect.poll(() => needsOf(page)).toEqual(['5 Iron Ingot 4', '1 Corundum Ingot 1', '3 Leather Strips 11']);
    await expect(bench(page).locator('.state'), 'the ingots are spent').toHaveText('1 short');
    expect((await lastList(stage)).items.find((row) => row.index === 12).enabled).toBe(false);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('"Banded Iron Armor" is added to the pack'));
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await press(page, 'F2', 'ArrowDown', 'KeyS', 'Enter');
    expect(await since(stage, 2)).toEqual(['select|13', 'select|38', 'make|38']);
    await expect.poll(() => box(stage)).toEqual({ text: 'Would you like to create Dwarven Armor?', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(1));
    await expect.poll(() => isUp(stage)).toBe(true);
    await press(page, 'Backspace');
    expect(await isUp(stage), 'B ends the menu in the host').toBe(false);
  });

  test('cancel asks the game to close, Escape ends the menu in the host, and the next open is a new menu', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await press(page, 'KeyS', 'Tab');
    expect(await since(stage, 2)).toEqual(['select|13', 'close']);
    expect(await isUp(stage)).toBe(false);
    expect(await box(stage), 'a forge has nothing to ask on the way out').toBe(null);
    const down = () => page.evaluate(() => [document.documentElement.dataset.lsDown !== undefined, getComputedStyle(document.body).visibility]);
    expect(await down(), 'the closed menu draws nothing until its next show').toEqual([true, 'hidden']);

    await press(page, 'F4');
    await expect.poll(() => since(stage, 4), 'on the recipe it was left on').toEqual(['items', 'select|13']);
    expect((await down())[0], 'and is drawn again from its show on').toBe(false);
    expect(await page.locator('.side').evaluate((side) => getComputedStyle(side).animationName), 'with its entry animation').not.toBe('none');
    expect((await lastShow(stage)).state).toEqual({ selected: -1, category: -1 });
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage), "Escape is the host's: the page says nothing").toHaveLength(6);
  });

  test('what a recipe needs: a mark for each, how many are short, and a thing has the icon of its name', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect(bench(page).locator('.need')).toHaveCount(3);
    await expect(bench(page).locator('.need.short')).toHaveCount(0);
    await expect(bench(page).locator('.state'), 'the 9 iron ingots make one, not two').toHaveText('Enough for one');
    await expect(bench(page).locator('.need img[src*="objective-done"]')).toHaveCount(3);
    await expect(current(page).locator('img[src*="armor-heavy-body"]'), 'armor, by its name').toHaveCount(1);
    await expect(card(page).locator('.kicker'), "what the game's card says it is").toHaveText('Apparel');

    await pressTimes(page, 'KeyS', 8);
    expect((await said(stage)).at(-1)).toBe('select|42');
    await expect(current(page).locator('img[src*="/bow.png"]')).toHaveCount(1);
    await expect(current(page).locator('.row'), 'a recipe the player lacks things for is dim').toHaveClass(/dim/);
    await expect(bench(page).locator('.need.short')).toHaveCount(2);
    await expect(bench(page).locator('.need img[src*="objective-failed"]')).toHaveCount(2);
    await expect(bench(page).locator('.state')).toHaveText('2 short');
    await expect(bench(page).locator('.state')).toHaveClass(/short/);
    await expect(card(page).locator('.kicker')).toHaveText('Weapon');
  });

  test('a recipe the player lacks things for: the game answers in the HUD, with no box', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'lacking');
    await expect(title(page)).toHaveText('Cooking Pot');
    await expect(count(page)).toHaveText('20');
    await expect(page.locator('.list .panel img[src*="cooking-pot"]').first(), "the workbench's own icon").toBeVisible();
    await expect(hint(page, 'Cook')).toBeVisible();
    await expect.poll(() => needsOf(page)).toContainEqual(expect.stringMatching(/^1 .+ 0$/));
    await expect(bench(page).locator('.state')).toHaveText('3 short');
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('make|0');
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('You lack the required items to create this.'));
    expect(await box(stage)).toBe(null);
    expect(await isUp(stage)).toBe(true);
  });

  test('a grindstone: improving asks, and the item comes back better', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'tempering');
    await expect.poll(() => said(stage)).toEqual(['items', 'select|7']);
    await expect(title(page)).toHaveText('Grindstone');
    await expect(count(page)).toHaveText('16');
    await expect(hint(page, 'Improve')).toBeVisible();
    await expect.poll(() => needsOf(page)).toEqual([expect.stringMatching(/^1 .+ 2$/)]);
    await expect(page.locator('.heads .column'), 'the list shows how good each is').toHaveText('Quality');
    await expect(current(page).locator('.label'), 'the quality is drawn, not written').toHaveText('Ancient Nord Sword');
    await expect(current(page).locator('.quality [role=meter]')).toHaveAttribute('aria-valuenow', '0');

    await press(page, 'KeyS');
    await expect(card(page).locator('h2'), 'its card').toHaveText('Axe of Whiterun');
    await press(page, 'KeyE');
    expect(await since(stage, 2)).toEqual(['select|15', 'make|15']);
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('You lack the required skill to improve this.'));
    expect(await box(stage)).toBe(null);

    await press(page, 'KeyW', 'KeyE');
    expect(await since(stage, 4)).toEqual(['select|7', 'make|7']);
    await expect.poll(() => box(stage)).toEqual({ text: 'Would you like to improve Ancient Nord Sword?', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => since(stage, 6)).toEqual(['items', 'select|7']);
    await expect(current(page).locator('.label')).toHaveText('Ancient Nord Sword');
    await expect(current(page).locator('.quality [role=meter]'), 'Superior: two marks').toHaveAttribute('aria-valuenow', '2');
    await expect(card(page).locator('h2'), 'the card has the quality in words').toHaveText('Ancient Nord Sword (Superior)');
    await expect.poll(() => needsOf(page)).toEqual([expect.stringMatching(/^1 .+ 1$/)]);
    await expect(card(page).locator('.lead .amount'), 'its damage, two steps better').toHaveText('10');
  });

  test('alchemy: ingredients are chosen, mixed and let go', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'alchemy');
    await expect.poll(() => said(stage)).toEqual(['items', 'select|25']);
    await expect(title(page)).toHaveText('Alchemy Lab');
    await expect(count(page)).toHaveText('40');
    await expect(hint(page, 'Select')).toBeVisible();
    await expect(bench(page).locator('.slot .cap')).toHaveText(['First ingredient', 'Second ingredient', 'Third, if you like']);
    await expect(bench(page).getByText('Not chosen')).toHaveCount(3);
    await expect(picked(page)).toHaveCount(0);

    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    expect((await since(stage, 2)).slice(0, 4)).toEqual(['select|23', 'select|5', 'select|0', 'make|0']);
    await expect(picked(page).locator('.name')).toHaveText(['Blue Mountain Flower']);
    await expect(bench(page).locator('.state'), 'one of the three places').toHaveText('1 of 3');
    await expect(current(page).locator('.row'), 'the chosen row is marked as a worn item is').toHaveClass(/equipped/);
    await expect(current(page).locator('.mark img, .mark svg')).toHaveCount(1);
    expect((await lastList(stage)).craft, 'one ingredient makes nothing').toBe(false);

    const chosen = await after(stage, () => press(page, 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE'));
    expect(chosen.slice(0, 5)).toEqual(['select|5', 'select|23', 'select|25', 'select|1', 'make|1']);
    await expect(card(page).locator('h2'), 'the card is what the mix makes').toHaveText('Potion of Restore Health');
    await expect(card(page).locator('.kicker')).toHaveText('Potion');
    await expect(picked(page).locator('.name')).toHaveText(['Blue Mountain Flower', 'Wheat']);
    await expect(bench(page).locator('.state')).toHaveText('Ready');
    await expect(hint(page, 'Clear'), "the game's other button").toBeVisible();
    expect(await hints(page)).toEqual(['Select', 'Craft', 'Clear', 'Zoom', 'Category', 'Sort', 'Close']);
    const can = await lastList(stage);
    expect(can).toMatchObject({ kind: 'alchemy', craft: true, aux: 'Clear', buttons: ['Select', 'Exit', 'Clear', 'Craft'] });
    expect(can.items.filter((row) => row.picked).map((row) => row.text)).toEqual(['Blue Mountain Flower', 'Wheat']);

    expect((await after(stage, () => press(page, 'KeyR')))[0]).toBe('craft');
    await expect(current(page).locator('.note')).toHaveText('(4)');
    expect((await lastList(stage)).items.find((row) => row.text === 'Blue Mountain Flower').count).toBe(6);
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('"Potion of Restore Health" is added to the pack'));

    expect((await after(stage, () => tap(stage, 'west')))[0], "the pad's X crafts").toBe('craft');
    await expect(current(page).locator('.note')).toHaveText('(3)');

    expect((await after(stage, () => tap(stage, 'north')))[0], "the pad's Y is the other button").toBe('aux');
    await expect(picked(page)).toHaveCount(0);
    await expect(hint(page, 'Clear')).toHaveCount(0);
    expect(await lastList(stage)).toMatchObject({ craft: false });
    expect(await lastList(stage)).not.toHaveProperty('aux');

    const quiet = (await said(stage)).length;
    await press(page, 'KeyR', 'KeyT');
    expect(await said(stage), "neither button is the game's to press now").toHaveLength(quiet);
  });

  test('alchemy with the mouse: the hints mix and let go', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'alchemy');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE', 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE');
    await expect(bench(page).locator('.state')).toHaveText('Ready');
    expect((await after(stage, () => hintButton(page, 'Craft').click()))[0]).toBe('craft');
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('"Potion of Restore Health" is added to the pack'));
    expect((await after(stage, () => hintButton(page, 'Clear').click()))[0]).toBe('aux');
    await expect(picked(page)).toHaveCount(0);
  });

  test('alchemy: leaving with something chosen, the game asks first', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'alchemy');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    await expect(picked(page)).toHaveCount(1);

    expect((await after(stage, () => press(page, 'Tab')))[0]).toBe('close');
    await expect.poll(() => box(stage)).toEqual({ text: 'Quit alchemy? The ingredients you have chosen will be let go.', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(1));
    await expect.poll(() => isUp(stage), 'No: back at the lab').toBe(true);
    await expect(picked(page)).toHaveCount(1);
    await expect.poll(async () => (await said(stage)).at(-1), 'on the ingredient it was on').toBe('select|0');
    expect((await lastShow(stage)).state).toEqual({ selected: 0, category: -1 });

    await press(page, 'Escape');
    await expect.poll(() => box(stage), 'Escape and B ask the same').not.toBe(null);
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => stage.harness((h) => h.state())).toBe('closed');

    await press(page, 'F4');
    await expect.poll(async () => (await said(stage)).slice(-2), 'on the ingredient it was left on').toEqual(['items', 'select|0']);
    await expect(count(page)).toHaveText('40');
    await expect(picked(page)).toHaveCount(0);
  });

  test('enchanting: the categories turn with the keys and the shoulders, and wrap', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await expect.poll(() => said(stage)).toEqual(['items', 'category|0', 'select|2', 'select|2']);
    expect(await catWords(page)).toEqual(['Disenchant', 'Item', 'Enchantment', 'Soul Gem']);
    await expect(catHere(page)).toHaveText('Disenchant');
    await expect(page.locator('.rail .cat .many')).toHaveText(['5', '11', '10', '6']);
    await expect(title(page)).toHaveText('Arcane Enchanter');
    await expect(count(page)).toHaveText('5');
    await expect(hint(page, 'Disenchant'), 'the first button takes an enchantment off here').toBeVisible();

    await press(page, 'KeyD');
    await expect(count(page)).toHaveText('11');
    await expect(catHere(page)).toHaveText('Item');
    await expect(page.locator('.task .ask'), 'what the player is asked to do here').toHaveText(/item/i);
    await expect(hint(page, 'Select'), 'the first button is Select again').toBeVisible();
    await tap(stage, 'rightShoulder');
    await expect(count(page)).toHaveText('10');
    await tap(stage, 'rightShoulder');
    await expect(count(page)).toHaveText('6');
    await press(page, 'KeyD');
    await expect(count(page)).toHaveText('5');
    await tap(stage, 'leftShoulder');
    await expect(count(page)).toHaveText('6');
    await press(page, 'KeyA');
    await expect(count(page)).toHaveText('10');

    const turns = (await said(stage)).filter((text) => text.startsWith('category|'));
    expect(turns).toEqual(['category|0', 'category|2', 'category|3', 'category|4', 'category|0', 'category|4', 'category|3']);
    await expect.poll(async () => (await said(stage)).at(-1), 'each category starts at its first row').toBe('select|18');
    await expect(page.getByText('Absorb 12 points of health.', { exact: true })).toBeVisible();
    await expect(current(page).locator('.sub'), 'what an enchantment goes on').toHaveText('For a weapon');
  });

  // Chooses the Steel Sword, the Grand Soul Gem and Fire Damage, which has the game ask how strong.
  async function chooseAll(page, stage) {
    await expect.poll(() => said(stage)).toHaveLength(4);
    await press(page, 'KeyD');
    await expect(count(page)).toHaveText('11');
    await press(page, 'KeyW', 'KeyE');
    await expect(picked(page)).toHaveCount(1);
    await press(page, 'KeyD', 'KeyD');
    await expect(count(page)).toHaveText('6');
    await press(page, 'KeyS', 'KeyS', 'KeyE');
    await expect.poll(async () => (await lastList(stage)).items.filter((row) => row.picked).length).toBe(2);
    await press(page, 'KeyA');
    await expect(count(page)).toHaveText('10');
    await press(page, 'KeyS', 'KeyE');
    await expect(page.getByText('Strength', { exact: true })).toBeVisible();
  }

  test('enchanting: the game asks how strong, and Escape leaves the question, not the menu', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await chooseAll(page, stage);
    const made = (await said(stage)).filter((text) => text.startsWith('make|'));
    expect(made).toEqual(['make|5', 'make|30', 'make|16']);
    expect((await updates(stage)).filter((update) => update.slider).at(-1)).toEqual({ slider: { max: 17, min: 1, value: 17, step: 1 } });
    await expect(page.getByRole('dialog', { name: 'How strong?' })).toBeVisible();
    await expect(page.locator('.dialog .amount')).toHaveText('17');
    await expect(page.getByText('1 to 17', { exact: true })).toBeVisible();
    expect(await hints(page)).toEqual(['Weaker, stronger', 'Settle', 'Back']);

    let from = (await said(stage)).length;
    await press(page, 'KeyA', 'KeyA', 'KeyD', 'KeyD', 'KeyD', 'KeyA', 'KeyS', 'KeyR', 'KeyT');
    expect(await since(stage, from), 'the strength alone moves, between its ends').toEqual(['charge|16', 'charge|15', 'charge|16', 'charge|17', 'charge|16']);
    await expect(page.locator('.dialog .amount')).toHaveText('16');
    await expect(page.getByRole('slider', { name: 'Strength' })).toHaveAttribute('aria-valuenow', '16');
    await press(page, 'Escape');
    expect((await said(stage)).at(-1)).toBe('slider|0|16');
    expect(await isUp(stage), 'the menu is still up').toBe(true);
    await expect(page.getByText('Strength', { exact: true })).toHaveCount(0);
    await expect(page.getByText('Burns the target for 17 points. Targets on fire take extra damage.'), 'as strong as it was').toBeVisible();

    // Let go and chosen again, the game asks again.
    await press(page, 'KeyE');
    await expect.poll(async () => (await lastList(stage)).items.filter((row) => row.picked).length).toBe(2);
    await press(page, 'KeyE');
    await expect(page.getByText('Strength', { exact: true })).toBeVisible();

    // The game moves the strength itself.
    await stage.harness((h) => h.event('strength'));
    expect((await updates(stage)).filter((update) => update.sliderValue !== undefined).at(-1)).toEqual({ sliderValue: 1 });
    await expect(page.locator('.dialog .amount')).toHaveText('1');
    from = (await said(stage)).length;
    await press(page, 'KeyA', 'KeyD', 'KeyD', 'KeyE');
    expect(await since(stage, from), 'at its lowest it goes no lower').toEqual(['charge|2', 'charge|3', 'slider|1|3']);
    await expect(page.getByText('Burns the target for 3 points. Targets on fire take extra damage.')).toBeVisible();
    await expect(hint(page, 'Rename Item')).toBeVisible();
    expect(await lastList(stage)).toMatchObject({ kind: 'enchanting', craft: true, aux: 'Rename Item' });
  });

  test('enchanting: what is chosen stands in its part, and a part is the way to its category', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await expect.poll(() => said(stage)).toHaveLength(4);
    await expect(bench(page).locator('.slot .cap')).toHaveText(['Item', 'Enchantment', 'Soul Gem']);
    await expect(bench(page).getByText('None chosen')).toHaveCount(3);
    await expect(picked(page)).toHaveCount(0);

    await chooseAll(page, stage);
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('slider|1|17');
    await expect(picked(page)).toHaveCount(3);
    await expect(bench(page).locator('.slot .name')).toHaveText(['Steel Sword', 'Fire Damage', 'Grand Soul Gem (Grand)']);
    await expect(bench(page).locator('.state')).toHaveText('Ready');
    expect(await hints(page)).toEqual(['Select', 'Craft', 'Rename Item', 'Zoom', 'Category', 'Sort', 'Close']);
    await expect(current(page).locator('.row')).toHaveClass(/equipped/);

    expect((await after(stage, () => bench(page).locator('.slot').nth(2).click()))[0], 'the mouse on a part').toBe('category|4');
    await expect(catHere(page)).toHaveText('Soul Gem');
    await expect(count(page)).toHaveText('6');
    expect((await after(stage, () => cat(page, 'Item').click()))[0], 'the mouse on a category').toBe('category|2');
    await expect(count(page)).toHaveText('11');
    await expect(picked(page), 'what is chosen stays chosen').toHaveCount(3);
  });

  test('enchanting: the item is named, then made', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await chooseAll(page, stage);
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('slider|1|17');
    await expect(hint(page, 'Rename Item')).toBeVisible();

    await press(page, 'KeyT');
    expect((await said(stage)).at(-1)).toBe('aux');
    await expect(hint(page, 'Name it')).toBeVisible();
    await expect(page.getByRole('dialog', { name: 'Name the item' })).toBeVisible();
    expect((await updates(stage)).at(-1)).toEqual({ name: { text: 'Steel Sword', max: 32 } });
    await expect(page.getByRole('textbox')).toHaveValue('Steel Sword');
    await page.keyboard.type('Emberfang');
    await expect(page.getByText('9 of 32 letters')).toBeVisible();
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe('rename|1|Emberfang');
    await expect(hint(page, 'Name it')).toHaveCount(0);
    await expect(bench(page).locator('.slot .name').first(), 'the item has its new name where it is chosen').toHaveText('Emberfang');

    await tap(stage, 'north');
    await expect(page.getByRole('textbox')).toHaveValue('Emberfang');
    await page.keyboard.type('Rust');
    await tap(stage, 'east');
    expect((await said(stage)).at(-1), 'B leaves the naming, with no name').toBe('rename|0|');
    expect(await isUp(stage)).toBe(true);
    await expect(page.getByRole('textbox')).toHaveCount(0);

    await tap(stage, 'west');
    expect((await said(stage)).at(-1)).toBe('craft');
    await expect.poll(() => box(stage)).toEqual({ text: 'Enchant Steel Sword? The soul gem will be used up.', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => isUp(stage)).toBe(true);
    expect((await lastShow(stage)).state, 'back in the category it was in').toEqual({ selected: 16, category: 3 });
    await expect(count(page)).toHaveText('10');
    await expect(picked(page)).toHaveCount(0);
    await expect.poll(async () => (await lastList(stage)).items.map((row) => row.text)).not.toContain('Steel Sword');
    expect((await lastList(stage)).items.map((row) => row.text)).not.toContain('Grand Soul Gem (Grand)');
    expect(await notes(stage)).toContainEqual(expect.stringContaining('"Emberfang" is added to the pack: Burns the target for 17 points.'));
  });

  test("enchanting: Escape leaves the naming, and the keys are the page's again", async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await chooseAll(page, stage);
    await press(page, 'KeyE', 'KeyT');
    await expect(page.getByRole('textbox')).toHaveValue('Steel Sword');
    await press(page, 'Escape');
    expect((await said(stage)).at(-1)).toBe('rename|0|');
    expect(await isUp(stage), 'the menu is still up').toBe(true);
    await expect(page.getByRole('textbox')).toHaveCount(0);

    await press(page, 'KeyS');
    expect((await said(stage)).at(-1), 'the list moves again').toBe('select|17');

    // And after a name is given with Enter.
    await press(page, 'KeyW', 'KeyT');
    await expect(page.getByRole('textbox')).toHaveValue('Steel Sword');
    await page.keyboard.type('Ash');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe('rename|1|Ash');
    await expect(page.getByRole('textbox')).toHaveCount(0);
    await press(page, 'KeyS');
    expect((await said(stage)).at(-1)).toBe('select|17');
  });

  test('enchanting with the mouse: the strength is set on its groove, and both questions have buttons', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await chooseAll(page, stage);
    const dialog = page.locator('.dialog');
    await page.waitForTimeout(400);
    expect((await after(stage, () => dialog.locator('.slider .track').click()))[0], 'the middle of 1 to 17').toBe('charge|9');
    await expect(dialog.locator('.amount')).toHaveText('9');
    await dialog.getByRole('button', { name: 'Back' }).click();
    expect((await said(stage)).at(-1)).toBe('slider|0|9');
    await expect(page.getByText('Strength', { exact: true })).toHaveCount(0);

    await press(page, 'KeyE');
    await expect.poll(async () => (await lastList(stage)).items.filter((row) => row.picked).length).toBe(2);
    await press(page, 'KeyE');
    await expect(page.getByText('Strength', { exact: true })).toBeVisible();
    await page.waitForTimeout(400);
    await dialog.getByRole('button', { name: 'Settle' }).click();
    expect((await said(stage)).at(-1)).toBe('slider|1|17');

    await page.waitForTimeout(300);
    await hintButton(page, 'Rename Item').click();
    expect((await said(stage)).at(-1)).toBe('aux');
    await expect(page.getByRole('textbox')).toHaveValue('Steel Sword');
    await page.keyboard.type('Dawnbreaker of the West');
    await page.waitForTimeout(400);
    await dialog.getByRole('button', { name: 'Name it' }).click();
    expect((await said(stage)).at(-1)).toBe('rename|1|Dawnbreaker of the West');
    await expect(page.getByRole('textbox')).toHaveCount(0);

    await hintButton(page, 'Rename Item').click();
    await expect(page.getByRole('textbox')).toHaveValue('Dawnbreaker of the West');
    await page.waitForTimeout(400);
    await dialog.getByRole('button', { name: 'Back' }).click();
    expect((await said(stage)).at(-1)).toBe('rename|0|');
    expect(await isUp(stage)).toBe(true);
  });

  test('enchanting on the pad: A chooses, B leaves the strength, then asks to leave the menu', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await expect.poll(() => said(stage)).toHaveLength(4);
    await tap(stage, 'rightShoulder');
    await expect(count(page)).toHaveText('11');
    await tap(stage, 'dpadUp', 'south');
    await expect(picked(page)).toHaveCount(1);
    await tap(stage, 'rightShoulder', 'rightShoulder');
    await expect(count(page)).toHaveText('6');
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect.poll(async () => (await lastList(stage)).items.filter((row) => row.picked).length).toBe(2);
    await tap(stage, 'leftShoulder');
    await expect(count(page)).toHaveText('10');
    await tap(stage, 'dpadDown', 'south');
    await expect(page.getByText('Strength', { exact: true })).toBeVisible();

    await tap(stage, 'dpadLeft', 'leftShoulder', 'west', 'north');
    expect((await said(stage)).at(-1), 'only the strength moves while the game asks').toBe('charge|16');
    await tap(stage, 'east');
    expect((await said(stage)).at(-1)).toBe('slider|0|16');
    expect(await isUp(stage)).toBe(true);

    await tap(stage, 'east');
    await expect.poll(() => box(stage)).toEqual({ text: 'Quit enchanting? What you have chosen will be let go.', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => stage.harness((h) => h.state())).toBe('closed');
  });

  test('enchanting: taking an enchantment off destroys the item and teaches it', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await expect.poll(() => said(stage)).toHaveLength(4);
    await expect(page.getByText('Sneaking is 15% better.', { exact: true })).toBeVisible();
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('make|2');
    await expect
      .poll(() => box(stage))
      .toEqual({ text: 'Disenchanting Hide Boots of Minor Sneaking will destroy it. Do you want to proceed?', buttons: ['Yes', 'No'] });
    await stage.harness((h) => h.answer(0));
    await expect(count(page)).toHaveText('4');
    expect((await lastShow(stage)).state).toEqual({ selected: 2, category: 0 });
    await expect(page.getByText('Hide Boots of Minor Sneaking')).toHaveCount(0);

    await press(page, 'KeyD', 'KeyD');
    await expect(count(page)).toHaveText('11');
    await expect(rows(page).filter({ hasText: 'Fortify Sneak' })).toHaveCount(1);
  });

  test('game events: new items list again, a skill level shows the selection anew', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await pressTimes(page, 'KeyS', 8);
    expect((await said(stage)).at(-1)).toBe('select|42');
    await expect.poll(() => needsOf(page)).toEqual([expect.stringMatching(/^2 .+ 1$/), expect.stringMatching(/^1 .+ 0$/)]);
    await press(page, 'KeyE');
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('You lack the required items'));
    expect(await box(stage)).toBe(null);

    const lists = (await updates(stage)).filter((update) => update.items).length;
    await stage.harness((h) => h.event('itemAdded'));
    await expect.poll(() => needsOf(page)).toEqual([expect.stringMatching(/^2 .+ 4$/), expect.stringMatching(/^1 .+ 2$/)]);
    await expect(bench(page).locator('.state')).toHaveText('Enough for 2');
    const all = (await updates(stage)).filter((update) => update.items);
    expect(all, 'the list is sent unasked').toHaveLength(lists + 1);
    expect(all.at(-1).items.find((row) => row.index === 42)).toMatchObject({ text: 'Elven Bow', enabled: true });
    expect((await said(stage)).at(-1), 'the page stays on its recipe').toBe('select|42');

    const before = (await updates(stage)).length;
    await stage.harness((h) => h.event('skillUp'));
    await expect.poll(async () => (await updates(stage)).length, 'the card and the needs again').toBe(before + 2);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('Smithing increased to 43'));

    await press(page, 'KeyE');
    await expect.poll(() => box(stage)).toEqual({ text: 'Would you like to create Elven Bow?', buttons: ['Yes', 'No'] });
  });

  test('a forge: its materials in a column at the left, each with how many, and the list narrows to one', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const sent = await lastList(stage);
    const kinds = sent.categories;
    const of = (one) => sent.items.filter((row) => row.flag & one.flag).sort((a, b) => a.text.localeCompare(b.text) || a.index - b.index);
    expect(kinds.map((one) => one.text)).toEqual(['Hide', 'Iron', 'Steel', 'Leather', 'Dwarven', 'Elven', 'Jewelry', 'Misc']);
    expect(await catWords(page), '"All" first, then the materials as the game numbers them').toEqual(['All', ...kinds.map((one) => one.text)]);
    await expect(page.locator('.rail .cat .many')).toHaveText(['59', ...kinds.map((one) => String(of(one).length))]);
    await expect(catHere(page)).toHaveText('All');
    await expect(page.locator('.heads .what')).toHaveText('Name');
    await expect(page.locator('.heads .column'), 'how many one making gives').toHaveText('Makes');
    expect((await said(stage)).some((text) => text.startsWith('category|')), 'the game is told of no category at a forge').toBe(false);

    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Hide');
    await expect(page.locator('.heads .what')).toHaveText('Hide');
    await expect(count(page)).toHaveText(String(of(kinds[0]).length));
    expect((await said(stage)).at(-1), 'on its first by name').toBe(`select|${of(kinds[0])[0].index}`);
    await tap(stage, 'leftShoulder', 'leftShoulder');
    await expect(catHere(page), 'round from the first to the last').toHaveText('Misc');

    const iron = of(kinds[1]);
    expect((await after(stage, () => cat(page, 'Iron').click()))[0]).toBe(`select|${iron[0].index}`);
    await expect(count(page)).toHaveText(String(iron.length));
    await expect(rows(page).locator('.label')).toHaveText(iron.map((row) => row.text));
    const arrow = rows(page).filter({ hasText: 'Iron Arrow' });
    await expect(arrow.locator('.yield'), 'a making that gives more than one says how many').toHaveText('×24');
    await expect(arrow.locator('.note'), 'and not as a count carried').toHaveCount(0);
    await expect(rows(page).filter({ hasText: 'Iron Dagger' }).locator('.yield')).toHaveCount(0);

    await press(page, 'KeyS', 'Tab');
    await press(page, 'F4');
    await expect.poll(async () => (await said(stage)).at(-1)).toBe(`select|${iron[1].index}`);
    await expect(catHere(page), 'the forge opens on the material it was left on').toHaveText('Iron');
    expect(await page.evaluate(() => document.querySelector('.list').getBoundingClientRect().width), 'the column widens the plate').toBeGreaterThan(900);
  });

  test('alchemy: the effects the player has found are the categories', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'alchemy');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const sent = await lastList(stage);
    const found = [...new Set(sent.items.flatMap((row) => row.effects ?? []))].sort((a, b) => a.localeCompare(b));
    expect(found.length).toBeGreaterThan(3);
    expect(await catWords(page)).toEqual(['All ingredients', ...found]);
    await cat(page, found[0]).click();
    const having = sent.items.filter((row) => row.effects?.includes(found[0]));
    await expect(count(page)).toHaveText(String(having.length));
    await expect(page.locator('.heads .what')).toHaveText(found[0]);
    await expect(page.locator('.heads .column'), 'no column of counts made at a lab').toHaveCount(0);
    await expect(page.locator('.task .ask')).toHaveText('Combine two or three ingredients to make a potion');

    // A chosen ingredient is let go with a click on its place.
    await press(page, 'KeyE');
    await expect(picked(page)).toHaveCount(1);
    const chosen = (await lastList(stage)).items.find((row) => row.picked);
    expect((await after(stage, () => picked(page).first().click()))[0]).toBe(`make|${chosen.index}`);
    await expect(picked(page)).toHaveCount(0);
  });

  test('sorting: C, the left stick and a click on the heading put what can be made first, and the page remembers', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const byName = (await listed(stage));
    const ready = [...byName.filter((row) => row.enabled !== false), ...byName.filter((row) => row.enabled === false)];
    expect(ready.map((row) => row.index), 'the fixture has something to put first').not.toEqual(byName.map((row) => row.index));
    await expect(page.locator('.heads .sorted')).toHaveText('A to Z');
    await expect(hint(page, 'Sort')).toBeVisible();

    const from = (await said(stage)).length;
    await press(page, 'KeyC');
    await expect(page.locator('.heads .sorted')).toHaveText('Usable first');
    await expect(rows(page).first().locator('.label')).toHaveText(label(ready[0]));
    await expect(current(page).locator('.label'), 'what was selected stays selected').toHaveText('Banded Iron Armor');
    expect(await since(stage, from), 'sorting is the page\'s own: the game hears nothing').toEqual([]);

    await tap(stage, 'leftThumb');
    await expect(page.locator('.heads .sorted')).toHaveText('A to Z');
    await page.locator('.heads .sorted').click();
    await expect(page.locator('.heads .sorted')).toHaveText('Usable first');

    await press(page, 'Tab', 'F4');
    await expect.poll(() => said(stage).then((all) => all.at(-1))).toBe('select|12');
    await expect(page.locator('.heads .sorted'), 'remembered').toHaveText('Usable first');
  });

  test("the foot: the skill the work trains, toward its next level, and what the player carries and has", async ({ page }) => {
    await openStage(page, 'crafting', 'typical');
    const foot = page.locator('.foot');
    await expect(foot.locator('.skill .trade')).toHaveText('Smithing');
    await expect(foot.locator('.skill .level')).toHaveText(['42', '43']);
    await expect(foot.locator('.skill [role=meter], .skill [role=progressbar]').first()).toBeVisible();
    await expect(foot.locator('.stat .sum')).toHaveText(['142.5 / 300', '2,380']);
    await expect(foot.locator('.stat.over')).toHaveCount(0);
    await expect(page.locator('.task .ask')).toHaveText(/./);

    await openStage(page, 'crafting', 'smelting');
    await expect(title(page)).toHaveText('Smelter');
    await expect(foot.locator('.skill'), 'a smelter trains no skill').toHaveCount(0);
    await expect(foot.locator('.stat .sum')).toHaveText(['286 / 300', '1,566']);
    await expect(page.locator('.rail'), 'one material: no column').toHaveCount(0);
    await expect(page.locator('.task .ask')).toHaveText(/smelt|ingot|ore/i);
    expect(await page.evaluate(() => document.querySelector('.list').getBoundingClientRect().width)).toBeLessThan(900);

    await openStage(page, 'crafting', 'stress');
    await expect(foot.locator('.stat.over'), 'more than can be carried is red').toHaveCount(1);
  });

  test('empty: a workbench with nothing to make', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'empty');
    await expect.poll(() => said(stage)).toEqual(['items', 'select|-1']);
    await expect(page.getByText('Nothing here.')).toBeVisible();
    await expect(page.getByText('There is nothing to work on here.')).toBeVisible();
    await expect(title(page), "the page's own word where the game names no workbench").toHaveText('Workbench');
    await expect(count(page)).toHaveText('0');
    expect(await hints(page), 'nothing to make: the bar has only the way out').toEqual(['Close']);
    await expect(card(page)).toHaveCount(0);
    await expect(bench(page)).toHaveCount(0);
    await press(page, 'KeyE', 'KeyS', 'KeyW', 'KeyR', 'KeyT', 'PageDown');
    await tap(stage, 'south', 'dpadDown', 'west', 'north', 'rightTrigger');
    expect(await said(stage), 'nothing to select, make or craft').toHaveLength(2);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('nothing is selected'));
    await press(page, 'Tab');
    expect((await said(stage)).at(-1)).toBe('close');
    expect(await isUp(stage)).toBe(false);
  });

  test('empty: alchemy with no ingredients, enchanting with nothing in any category', async ({ page }) => {
    let stage = await openStage(page, 'crafting', 'emptyAlchemy');
    await expect(title(page)).toHaveText('Alchemy Lab');
    await expect(count(page)).toHaveText('0');
    await expect(page.getByText('Nothing here.')).toBeVisible();
    await expect(page.getByText('You carry no ingredients.')).toBeVisible();
    await expect(bench(page).getByText('Not chosen')).toHaveCount(3);
    await press(page, 'KeyE', 'KeyR', 'KeyT');
    expect(await said(stage)).toEqual(['items', 'select|-1']);

    stage = await openStage(page, 'crafting', 'emptyEnchanting');
    await expect(title(page)).toHaveText('Arcane Enchanter');
    await expect(count(page)).toHaveText('0');
    await expect(page.getByText('You carry nothing with an enchantment you could learn.')).toBeVisible();
    const says = { 2: 'You carry nothing that can be enchanted.', 3: 'You know no enchantment yet. Take one off an item to learn it.', 4: 'You carry no soul gem.', 0: 'You carry nothing with an enchantment you could learn.' };
    for (const turn of [2, 3, 4, 0]) {
      await press(page, 'KeyD');
      await expect.poll(async () => (await said(stage)).filter((text) => text.startsWith('category|')).at(-1)).toBe(`category|${turn}`);
      await expect(page.getByText('Nothing here.')).toBeVisible();
      await expect(page.getByText(says[turn])).toBeVisible();
    }
    expect((await said(stage)).filter((text) => text.startsWith('select|')).every((text) => text === 'select|-1')).toBe(true);
    expect(await hints(page)).toEqual(['Category', 'Close']);
    await expect(bench(page).getByText('None chosen')).toHaveCount(3);
  });

  test('stress: hundreds of recipes, and the selected row stays in view', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'stress');
    await expect.poll(() => said(stage)).toEqual(['items', 'select|654']);
    await expect(count(page)).toHaveText('656');
    await expect(page.getByText('$Requires', { exact: true }), 'a name the game did not translate is shown as it came').toBeVisible();
    await expect(hint(page, 'Make'), "the page's own word for an untranslated button").toBeVisible();
    await expect(current(page).locator('.label'), 'an entry with no name').toHaveText('Unnamed');
    await expect(card(page).locator('h2')).toHaveText('Unnamed');
    expect(await rows(page).count(), 'only the rows in the window are drawn').toBeLessThan(40);
    const all = await listed(stage);
    expect(all).toHaveLength(656);

    await pressTimes(page, 'KeyS', 45);
    expect((await said(stage)).at(-1)).toBe(`select|${all[45].index}`);
    await expect(current(page).locator('.label')).toHaveText(label(all[45]));
    await expect(current(page)).toBeInViewport();

    await pressTimes(page, 'PageDown', 60);
    expect((await said(stage)).at(-1)).toBe(`select|${all.at(-1).index}`);
    await expect(current(page).locator('.label')).toHaveText(label(all.at(-1)));
    await expect(current(page)).toBeInViewport();

    await press(page, 'KeyS');
    expect((await said(stage)).at(-1), 'down from the last wraps to the first').toBe('select|654');
    await expect(current(page)).toBeInViewport();
    await press(page, 'KeyW');
    await expect(current(page).locator('.label')).toHaveText(label(all.at(-1)));
    await expect(current(page)).toBeInViewport();
  });

  test('stress: a recipe of 28 materials shows twelve, what is short first; markup is never run', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'stress');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const all = await listed(stage);
    const many = all.findIndex((row) => row.text === 'Needs every material there is');
    await pressTimes(page, 'KeyW', all.length - many);
    expect((await said(stage)).at(-1)).toBe(`select|${all[many].index}`);
    await expect(bench(page).locator('.need')).toHaveCount(12);
    await expect(bench(page).locator('.needs')).toHaveClass(/two/);
    await expect(bench(page).locator('.need.short')).toHaveCount(10);
    await expect(bench(page).locator('.state')).toHaveText('10 short');
    await expect(bench(page).locator('.more')).toHaveText('and 16 more');
    expect(await bench(page).locator('.need').evaluateAll((needs) => needs.map((need) => need.classList.contains('short')))).toEqual([...Array(10).fill(true), false, false]);

    await expect(card(page).locator('.prose strong').first(), "the game's emphasis is the page's own").toHaveText('250');
    await expect(card(page).locator('font')).toHaveCount(0);
    await expect(card(page).locator('.prose'), 'a long text is cut short').toHaveClass(/cut/);
    await page.waitForTimeout(700);
    expect(await onScreen(page, '.list, .side, .card, .itemcard, .bench'), 'both plates are on the screen').toBe(true);

    // A recipe the game sends no card and no needs for.
    await press(page, 'KeyS', 'KeyS');
    await expect(current(page).locator('.label')).toHaveText('No card and no needs from the game');
    await expect(card(page).locator('h2')).toHaveText('No card and no needs from the game');
    await expect(bench(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('stress: long lists at alchemy and enchanting page with the triggers', async ({ page }) => {
    let stage = await openStage(page, 'crafting', 'stressAlchemy');
    await expect(count(page)).toHaveText('326');
    await expect(hint(page, 'Choose'), "the page's own word for an untranslated button").toBeVisible();
    let all = await listed(stage);
    for (let pull = 0; pull < 30; pull += 1) await stage.harness((h) => h.input.tap('rightTrigger'));
    expect((await said(stage)).at(-1)).toBe(`select|${all.at(-1).index}`);
    await expect(current(page).locator('.label')).toHaveText(label(all.at(-1)));
    await expect(current(page)).toBeInViewport();
    expect((await after(stage, () => tap(stage, 'south')))[0]).toBe(`make|${all.at(-1).index}`);
    await expect(picked(page)).toHaveCount(1);

    stage = await openStage(page, 'crafting', 'stressEnchanting');
    await expect(count(page)).toHaveText('13');
    await tap(stage, 'rightShoulder', 'rightShoulder');
    await expect(count(page)).toHaveText('132');
    all = (await listed(stage)).filter((row) => (row.flag & 0x30) !== 0);
    for (let pull = 0; pull < 14; pull += 1) await stage.harness((h) => h.input.tap('rightTrigger'));
    expect((await said(stage)).at(-1)).toBe(`select|${all.at(-1).index}`);
    await expect(current(page).locator('.label')).toHaveText(label(all.at(-1)));
    await expect(current(page)).toBeInViewport();
    for (let pull = 0; pull < 14; pull += 1) await stage.harness((h) => h.input.tap('leftTrigger'));
    expect((await said(stage)).at(-1)).toBe(`select|${all[0].index}`);
    await expect(current(page).locator('.label')).toHaveText(label(all[0]));
    await expect(current(page)).toBeInViewport();
  });

  test('stress: nothing leaves the screen or runs under the bar, at three sizes', async ({ page }) => {
    for (const size of sizes) {
      const at = `at ${size.width}x${size.height}`;
      await page.setViewportSize(size);
      let stage = await openStage(page, 'crafting', 'stress');
      await page.evaluate(() => document.fonts.ready);
      await page.waitForTimeout(700);
      expect(await onScreen(page, '.list, .list .panel, .side, .card, .itemcard, .bench'), `the forge ${at}`).toBe(true);
      const cut = await page.evaluate(() => {
        const name = document.querySelector('.list h2');
        return name.scrollHeight > name.clientHeight || name.scrollWidth > name.clientWidth || name.getBoundingClientRect().height < 200;
      });
      expect(cut, `the long name keeps to its heading ${at}`).toBe(true);
      const foot = await page.evaluate(() => {
        const bar = document.querySelector('.foot .bar').getBoundingClientRect();
        const hints = document.querySelector('.foot .hints').getBoundingClientRect();
        return { bottom: bar.bottom, left: hints.left, right: hints.right };
      });
      expect(foot.bottom, `the bar is on the screen ${at}`).toBeLessThanOrEqual(size.height);
      expect(foot.left).toBeGreaterThanOrEqual(0);
      expect(foot.right).toBeLessThanOrEqual(size.width);

      stage = await openStage(page, 'crafting', 'stressEnchanting');
      await expect.poll(() => said(stage)).toHaveLength(4);
      await page.waitForTimeout(700);
      expect(await onScreen(page, '.list, .list .panel, .rail, .rail .cat, .side, .card, .itemcard, .bench, .bench .slot'), `the enchanter ${at}`).toBe(true);
      const spill = await page.evaluate(() => {
        const side = document.querySelector('.side').getBoundingClientRect();
        return [...document.querySelectorAll('.side .name, .side h2, .side .cap')].map((element) => element.getBoundingClientRect()).filter((box) => box.left < side.left - 1 || box.right > side.right + 1).length;
      });
      expect(spill, `no name runs out of the right column ${at}`).toBe(0);
    }
  });

  test('custom keyword categories (CraftingCategories JSON): renders section headers and filters by cats array', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);

    const payload = {
      title: 'Cooking Pot',
      kind: 'recipes',
      craft: false,
      buttons: ['Cook', '', '', ''],
      categories: [
        { id: 0, text: 'Bread', section: 'Food', art: 'cat-food' },
        { id: 1, text: 'Soup', section: 'Food', art: 'cat-food' },
        { id: 2, text: 'Ale', section: 'Drink', art: 'drink' },
      ],
      items: [
        { index: 0, text: 'Apple Pie', enabled: true, count: 1, cats: [0] },
        { index: 1, text: 'Garlic Bread', enabled: true, count: 1, cats: [0] },
        { index: 2, text: 'Vegetable Soup', enabled: true, count: 1, cats: [1] },
        { index: 3, text: 'Nord Mead', enabled: true, count: 1, cats: [2] },
      ],
    };
    await stage.harness((h, p) => h.deliver('update', p), payload);

    // Two distinct section headers rendered in the category rail, plus All + 3 custom categories.
    await expect(page.locator('.rail .rail-section')).toHaveText(['Food', 'Drink']);
    expect(await catWords(page)).toEqual(['All', 'Bread', 'Soup', 'Ale']);
    await expect(count(page)).toHaveText('4');

    // Selecting Bread filters strictly to the 2 Bread recipes.
    await page.locator('.rail .cat', { hasText: 'Bread' }).click();
    await expect(catHere(page)).toHaveText('Bread');
    await expect(count(page)).toHaveText('2');
    await expect(page.getByRole('option')).toHaveCount(2);

    // Keyboard Right steps to Soup (1 recipe), then Ale (1 recipe).
    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Soup');
    await expect(count(page)).toHaveText('1');
    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Ale');
    await expect(count(page)).toHaveText('1');
    expect(stage.errors).toEqual([]);
  });

  test('enchanting: sorts eligible items and enchantments before ineligible ones by default', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'enchanting');
    await expect.poll(() => said(stage)).toHaveLength(4);
    await expect(page.locator('.heads .sorted')).toHaveText('Usable first');

    // Pick a weapon (Steel Sword): eligible weapon enchantments sort before ineligible armor enchantments.
    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Item');
    await press(page, 'KeyW', 'KeyE');
    await expect(picked(page)).toHaveCount(1);
    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Enchantment');
    await expect(rows(page).locator('.label')).toHaveText([
      'Absorb Health',
      'Fire Damage',
      'Frost Damage',
      'Soul Trap',
      'Fortify Carry Weight',
      'Fortify Health',
      'Fortify One-handed',
      'Fortify Smithing',
      'Muffle',
      'Resist Fire',
    ]);
    await expect(current(page).locator('.label')).toHaveText('Absorb Health');

    // Move onto Frost Damage, then switch Item to armor (Gold Ring): returning to Enchantment lands on the
    // first eligible armor enchantment instead of jumping down to the now-ineligible Frost Damage.
    await press(page, 'KeyS', 'KeyS');
    await expect(current(page).locator('.label')).toHaveText('Frost Damage');
    await press(page, 'KeyA');
    await expect(catHere(page)).toHaveText('Item');
    await press(page, 'KeyE'); // unpick Steel Sword
    await expect(picked(page)).toHaveCount(0);
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE'); // wrap to Dwarven Bow -> Elven Dagger -> Gold Ring
    await expect(picked(page)).toHaveCount(1);
    await press(page, 'KeyD');
    await expect(catHere(page)).toHaveText('Enchantment');
    await expect(rows(page).locator('.label')).toHaveText([
      'Fortify Carry Weight',
      'Fortify Health',
      'Fortify One-handed',
      'Fortify Smithing',
      'Muffle',
      'Resist Fire',
      'Absorb Health',
      'Fire Damage',
      'Frost Damage',
      'Soul Trap',
    ]);
    await expect(current(page).locator('.label')).toHaveText('Fortify Carry Weight');

    // Pick an armor enchantment (Fortify Carry Weight), unpick Gold Ring, and check Item: eligible armor items
    // sort before ineligible weapons.
    await press(page, 'KeyE');
    await press(page, 'KeyA');
    await expect(catHere(page)).toHaveText('Item');
    await expect(rows(page).locator('.label')).toHaveText([
      'Gold Ring',
      'Hide Shield',
      'Iron Helmet',
      'Leather Boots',
      'Leather Bracers',
      'Silver Necklace',
      'Steel Armor',
      'Dwarven Bow',
      'Elven Dagger',
      'Iron Mace',
      'Steel Sword',
    ]);

    // Disenchant with mixed eligible and ineligible (already-known) items: eligible items sort first.
    const disenchantPayload = {
      title: 'Arcane Enchanter',
      kind: 'enchanting',
      craft: false,
      buttons: ['Disenchant', 'Exit', 'Rename Item', 'Craft'],
      categories: [
        { index: 0, text: 'Disenchant', flag: 0x0a },
        { index: 2, text: 'Item', flag: 0x05 },
        { index: 3, text: 'Enchantment', flag: 0x30 },
        { index: 4, text: 'Soul Gem', flag: 0x40 },
      ],
      items: [
        { index: 0, text: 'Amulet of Minor Health', enabled: false, picked: false, flag: 0x08 },
        { index: 1, text: 'Hide Boots of Minor Sneaking', enabled: true, picked: false, flag: 0x08 },
        { index: 2, text: 'Iron War Axe of Sparks', enabled: true, picked: false, flag: 0x02 },
        { index: 3, text: 'Steel Sword of Embers', enabled: false, picked: false, flag: 0x02 },
      ],
    };
    await cat(page, 'Disenchant').click();
    await expect(catHere(page)).toHaveText('Disenchant');
    await expect(count(page)).toHaveText('5');
    await stage.harness((h, p) => h.deliver('update', p), disenchantPayload);
    await expect(rows(page).locator('.label')).toHaveText([
      'Hide Boots of Minor Sneaking',
      'Iron War Axe of Sparks',
      'Amulet of Minor Health',
      'Steel Sword of Embers',
    ]);
    await expect(rows(page).nth(0).locator('.row')).not.toHaveClass(/dim/);
    await expect(rows(page).nth(1).locator('.row')).not.toHaveClass(/dim/);
    await expect(rows(page).nth(2).locator('.row')).toHaveClass(/dim/);
    await expect(rows(page).nth(3).locator('.row')).toHaveClass(/dim/);

    // Pressing C switches to A to Z, and the choice is remembered across reopen in the same session.
    await press(page, 'KeyC');
    await expect(page.locator('.heads .sorted')).toHaveText('A to Z');
    await expect(rows(page).locator('.label')).toHaveText([
      'Amulet of Minor Health',
      'Hide Boots of Minor Sneaking',
      'Iron War Axe of Sparks',
      'Steel Sword of Embers',
    ]);
    await press(page, 'Tab');
    await stage.harness((h) => h.answer(0));
    await expect.poll(() => stage.harness((h) => h.state())).toBe('closed');
    await press(page, 'F4');
    await expect.poll(() => isUp(stage)).toBe(true);
    await expect(page.locator('.heads .sorted')).toHaveText('A to Z');
    expect(stage.errors).toEqual([]);
  });

  test('duplicate custom category labels never crash rendering (each_key_duplicate guard)', async ({ page }) => {
    const stage = await openStage(page, 'crafting', 'typical');
    await expect.poll(() => said(stage)).toHaveLength(2);
    await stage.harness((h, p) => h.deliver('update', p), {
      title: 'Tanning Rack',
      kind: 'recipes',
      craft: false,
      buttons: ['Craft', 'Exit', '', ''],
      categories: [
        { id: 0, text: 'Dark Brotherhood', section: 'Armor & Clothing', art: 'cat-apparel' },
        { id: 1, text: 'Dark Brotherhood', section: 'Armor & Clothing', art: 'cat-apparel' },
        { id: 2, text: 'Dunmer', section: 'Armor & Clothing', art: 'cat-apparel' },
      ],
      items: [
        { index: 0, text: 'Shrouded Armor', enabled: true, cats: [0] },
        { index: 1, text: 'Shrouded Robes', enabled: true, cats: [1] },
        { index: 2, text: 'Bonemold Cuirass', enabled: true, cats: [2] },
      ],
    });
    await expect(title(page)).toHaveText('Tanning Rack');
    await expect(count(page)).toHaveText('3');
    await expect(page.locator('.rail .cat')).toHaveCount(4);
    await expect(rows(page)).toHaveCount(3);
    expect(stage.errors).toEqual([]);
  });
});
