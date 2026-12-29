// The Favorites menu on its stand-in: the favorites three abreast under their tabs, using a favorite, the
// hotkeys and their strip, the groups and how each is used, and the game's own question before a poison goes
// on.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const updates = (stage) => stage.harness((h) => h.received('update').map((text) => JSON.parse(text)));
const lastList = async (stage) => (await updates(stage)).at(-1);
const lastShow = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)));
const isUp = (stage) => stage.harness((h) => h.isUp());
const tap = (stage, ...controls) => stage.harness((h, all) => all.forEach((control) => h.input.tap(control)), controls);

async function press(page, ...codes) {
  for (const code of codes) await page.keyboard.press(code);
}

// What the page said besides asking for the list, which it does again after every change.
const asked = async (stage) => (await said(stage)).filter((text) => text !== 'favorites');

// A favorite in the list, by its whole name.
const tile = (page, name) => page.locator('.tile').filter({ has: page.locator('.label').getByText(name, { exact: true }) });
// The groups a favorite is marked as in, and the hotkey it is on.
const marks = (page, name) => tile(page, name).locator('.in').allTextContents();
const keyOf = (page, name) => tile(page, name).locator('.on');
// One of the three settings of a group, and its switch.
const option = (page, name) => page.locator('.option', { hasText: name });
const isOn = (page, name) => option(page, name).getByRole('switch').getAttribute('aria-checked');
// A hint at the foot, by its word.
const hint = (page, word) => page.locator('.foot .label', { hasText: new RegExp(`^${word}$`) });
// The question of which group.
const which = (page, name) => page.getByRole('dialog').getByText(`Group for ${name}`);
const selected = (page) => page.locator('.tile.selected .label');
const tab = (page, name) => page.getByRole('tab', { name: new RegExp(`^${name}( \\d+)?$`) });

test.describe('favorites', () => {
  test('comes up with the list as the game has it, three abreast and all of it in view', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    expect(await said(stage)).toEqual(['favorites']);
    expect((await lastShow(stage)).state).toEqual({
      closeKeys: ['KeyQ'],
      hotkeys: [['Digit1'], ['Digit2'], ['Digit3'], ['Digit4'], ['Digit5'], ['Digit6'], ['Digit7'], ['Digit8']],
    });

    for (const name of ['All', 'Gear', 'Aid', 'Magic', 'I', 'IV', 'VIII']) await expect(tab(page, name)).toBeVisible();
    await expect(tab(page, 'I'), 'a group that has favorites says how many').toContainText('5');
    await expect(tab(page, 'All')).toHaveAttribute('aria-selected', 'true');
    await expect(selected(page)).toHaveText('Banded Iron Shield');
    expect(await marks(page, 'Banded Iron Shield')).toEqual(['I']);
    await expect(tile(page, 'Banded Iron Shield')).toContainText('In use');
    expect(await marks(page, 'Hunting Bow')).toEqual(['II']);
    await expect(keyOf(page, 'Hunting Bow')).toHaveText('2');
    await expect(keyOf(page, 'Elven Dagger')).toHaveCount(0);
    await expect(tile(page, 'Potion of Minor Healing (6)')).toBeVisible();
    await expect(tile(page, 'Potion of Cure Disease'), 'one of a thing has no count').toBeVisible();
    for (const word of ['Use', 'Group', 'Hotkey', 'Close']) await expect(hint(page, word)).toBeVisible();

    // Three to a row, and every one of the 27 on the screen with no bar.
    await page.waitForTimeout(700); // the plate has risen
    const boxes = await page.locator('.tile').evaluateAll((all) => all.map((one) => one.getBoundingClientRect().toJSON()));
    expect(boxes).toHaveLength(27);
    expect(boxes[1].y).toBe(boxes[0].y);
    expect(boxes[2].y).toBe(boxes[0].y);
    expect(boxes[2].x).toBeGreaterThan(boxes[1].x);
    expect(boxes[3].y).toBeGreaterThan(boxes[0].y);
    expect(Math.abs(boxes[3].x - boxes[0].x)).toBeLessThan(1);
    await expect(tile(page, 'Whirlwind Sprint')).toBeInViewport({ ratio: 1 });
    await expect(page.locator('.window .thumb')).toHaveCount(0);

    const list = await lastList(stage);
    expect(list.favorites).toHaveLength(27);
    expect(list.favorites[21], 'the plugin as it is says no more of a favorite than this').toEqual({ index: 21, text: 'Steel Sword', equipState: 3, hotkey: 0, kind: 'gear', groups: [0], stolen: false });
    expect(list.sets).toHaveLength(8);
    expect(list.sets[0]).toEqual({ unequipArmor: false, unequipHands: true, main: 21, off: 0 });
    expect(list.sets[7]).toEqual({ unequipArmor: false, unequipHands: false, main: -1, off: -1 });
  });

  test('the keyboard: the four ways step over the rows, up and down come round, and accept uses the favorite', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Steel Sword')).toContainText('Right hand');
    await press(page, 'KeyS', 'KeyS', 'KeyD');
    await expect(selected(page)).toHaveText('Healing');
    await press(page, 'KeyE');
    await expect.poll(() => said(stage)).toEqual(['favorites', 'use|7', 'favorites', 'favorites']);
    await expect(tile(page, 'Healing')).toContainText('Right hand');
    await expect(tile(page, 'Steel Sword')).not.toContainText('Right hand');
    expect(await notes(stage)).toContainEqual(expect.stringContaining('"Healing" is now in use (right)'));

    // Right from the end of a row is the start of the next, and left the other way.
    await press(page, 'KeyD', 'KeyD');
    await expect(selected(page)).toHaveText('Oakflesh');
    await press(page, 'KeyA');
    await expect(selected(page)).toHaveText('Hunting Bow');

    await press(page, 'KeyW', 'KeyW', 'KeyW', 'KeyE');
    expect((await asked(stage)).at(-1), 'up from the first row is the last, in the same column').toBe('use|26');
    await expect(tile(page, 'Whirlwind Sprint')).toContainText('In use');
    await expect(tile(page, 'Unrelenting Force'), 'one shout at a time').not.toContainText('In use');

    await press(page, 'KeyD');
    await expect(selected(page), 'right of the last favorite is nothing').toHaveText('Whirlwind Sprint');
    await press(page, 'KeyS', 'KeyA', 'KeyA', 'KeyA', 'KeyE');
    expect((await asked(stage)).at(-1), 'down from the last row is the first, and left of the first is nothing').toBe('use|0');
    await expect(tile(page, 'Banded Iron Shield'), 'used while on, it comes off').not.toContainText('In use');

    // A held key stops at the top.
    await press(page, 'KeyS');
    await page.keyboard.down('KeyW');
    await page.keyboard.down('KeyW');
    await page.keyboard.down('KeyW');
    await page.keyboard.up('KeyW');
    await expect(selected(page)).toHaveText('Banded Iron Shield');
  });

  test('the pad: the d-pad and the stick step, the triggers page to the ends and no further, A uses', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Candlelight')).toBeVisible();
    await tap(stage, 'dpadDown', 'stickDown', 'dpadRight', 'south');
    expect(await asked(stage)).toEqual(['use|7']);
    await expect(tile(page, 'Healing')).toContainText('Right hand');
    expect(await page.evaluate(() => document.documentElement.dataset.mlInput)).toBe('gamepad');
    await expect(hint(page, 'Hotkey'), 'the pad has no hotkeys to press').toBeHidden();

    await tap(stage, 'rightTrigger', 'rightTrigger', 'south');
    expect((await asked(stage)).at(-1), 'the right trigger pages down to the last favorite and stays').toBe('use|26');
    await tap(stage, 'leftTrigger', 'leftTrigger', 'south');
    expect((await asked(stage)).at(-1), 'the left trigger pages up to the first and stays').toBe('use|0');
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'F2', 'ArrowDown', 'KeyS', 'Enter');
    expect(await asked(stage)).toEqual(['use|6']);
    await press(page, 'KeyX');
    await expect(which(page, 'Flames')).toBeVisible();
    await press(page, 'ArrowRight', 'Space');
    expect((await asked(stage)).at(-1)).toBe('group|6|1');
    await press(page, 'Backspace');
    expect(await isUp(stage), 'B ends the menu').toBe(false);
  });

  test('the tabs turn with Z and C, the shoulders and the mouse, and come round', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Battle Cry')).toBeVisible();

    await press(page, 'KeyC');
    await expect(tab(page, 'Gear')).toHaveAttribute('aria-selected', 'true');
    await expect(tile(page, 'Battle Cry'), 'no magic under Gear').toHaveCount(0);
    await expect(tile(page, 'Torch (3)')).toBeVisible();
    await press(page, 'KeyE');
    expect((await asked(stage)).at(-1), 'the first of the gear').toBe('use|0');

    await tap(stage, 'rightShoulder');
    await expect(tile(page, 'Torch (3)')).toHaveCount(0);
    await press(page, 'KeyD', 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('use|11');
    await expect(tile(page, 'Potion of Healing'), 'one is drunk, one is left').toBeVisible();
    expect(await notes(stage)).toContainEqual(expect.stringContaining('"Potion of Healing" is used; 1 left'));

    await tap(stage, 'rightShoulder', 'south');
    expect((await asked(stage)).at(-1), 'the first of the magic').toBe('use|1');
    await expect(tile(page, 'Venison Stew (2)')).toHaveCount(0);

    await press(page, 'KeyZ', 'KeyZ', 'KeyZ');
    await expect(tile(page, 'Venison Stew (2)'), 'All again').toBeVisible();
    await press(page, 'KeyA');
    await expect(tab(page, 'All'), 'left and right are the list\'s, not the tabs\'').toHaveAttribute('aria-selected', 'true');
    await press(page, 'KeyZ');
    await expect(page.getByText('Nothing in this group yet.'), 'before All is the eighth group').toBeVisible();
    await expect(page.locator('.kicker')).toHaveText('Group VIII');
    await tap(stage, 'leftShoulder', 'leftShoulder', 'leftShoulder', 'leftShoulder', 'leftShoulder');
    await expect(tile(page, 'Hunting Bow'), 'the third group').toHaveCount(0);
    await expect(tile(page, 'Flames')).toBeVisible();
    await tap(stage, 'leftShoulder');
    await expect(tile(page, 'Hunting Bow')).toBeVisible();
    await expect(tile(page, 'Flames')).toHaveCount(0);

    await tab(page, 'Magic').click();
    await expect(tile(page, 'Candlelight')).toBeVisible();
    await expect(tile(page, 'Hunting Bow')).toHaveCount(0);
    await tab(page, 'III').click();
    await expect(page.locator('.kicker')).toHaveText('Group III');
    await expect(tile(page, 'Potion of Minor Magicka (4)')).toBeVisible();
    expect(await asked(stage), 'turning a tab says nothing').toHaveLength(3);
  });

  test('the hotkeys: a number puts the favorite on that key, takes it from another, or takes it off', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(keyOf(page, 'Steel Sword')).toHaveText('1');
    const strip = page.locator('.keys > button');
    await expect(strip).toHaveCount(8);
    await expect(strip.nth(0)).toContainText('Steel Sword');
    await expect(strip.nth(4)).toContainText('Free');
    await expect(strip.nth(4)).toBeDisabled();

    await press(page, 'Digit5');
    await expect.poll(() => said(stage)).toEqual(['favorites', 'hotkey|0|4', 'favorites', 'favorites']);
    await expect(keyOf(page, 'Banded Iron Shield')).toHaveText('5');
    await expect(strip.nth(4)).toContainText('Banded Iron Shield');
    await expect(strip.nth(4), 'the key the selected favorite is on is lit').toHaveClass(/lit/);

    await press(page, 'Digit1');
    expect((await asked(stage)).at(-1)).toBe('hotkey|0|0');
    await expect(keyOf(page, 'Banded Iron Shield')).toHaveText('1');
    await expect(keyOf(page, 'Steel Sword'), 'the key is taken from the sword').toHaveCount(0);
    await expect(strip.nth(0)).toContainText('Banded Iron Shield');
    await expect(strip.nth(4)).toContainText('Free');

    await press(page, 'Digit1');
    await expect(keyOf(page, 'Banded Iron Shield'), 'its own key again takes it off').toHaveCount(0);
    await expect.poll(async () => (await lastList(stage)).favorites.filter((one) => one.hotkey >= 0).map((one) => [one.text, one.hotkey])).toEqual([
      ['Healing', 3],
      ['Hunting Bow', 1],
      ['Potion of Minor Healing (6)', 2],
    ]);

    // A click on a key of the strip finds what is on it, under All if the tab does not show it.
    await strip.nth(1).click();
    await expect(selected(page)).toHaveText('Hunting Bow');
    await press(page, 'KeyC', 'KeyC');
    await expect(tile(page, 'Hunting Bow')).toHaveCount(0);
    await strip.nth(2).click();
    await expect(tab(page, 'Aid'), 'a potion is under Aid: the tab stays').toHaveAttribute('aria-selected', 'true');
    await expect(selected(page)).toHaveText('Potion of Minor Healing (6)');
    await strip.nth(3).click();
    await expect(tab(page, 'All')).toHaveAttribute('aria-selected', 'true');
    await expect(selected(page)).toHaveText('Healing');
    expect(await asked(stage), 'finding says nothing').toHaveLength(3);
  });

  test('a group for a favorite: the page asks which, and Escape leaves the asking, not the menu', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyF');
    await expect(which(page, 'Banded Iron Shield')).toBeVisible();
    await expect(page.getByRole('dialog').getByText('In or out')).toBeVisible();
    const slots = page.locator('.slot');
    await expect(slots).toHaveCount(8);
    await expect(slots.nth(0), 'the group it is in').toHaveClass(/holds/);
    await expect(slots.nth(0)).toContainText('In it');
    await expect(slots.nth(1), 'how many another group has').toContainText('3');
    await expect(slots.nth(3)).toContainText('Empty');
    await press(page, 'KeyS', 'KeyR', 'KeyC', 'Escape');
    await expect(which(page, 'Banded Iron Shield')).toHaveCount(0);
    expect(await isUp(stage), 'the menu is still up').toBe(true);
    expect(await said(stage), 'nothing was said meanwhile').toEqual(['favorites']);
    await expect(selected(page), 'and nothing moved').toHaveText('Banded Iron Shield');
    await expect(tab(page, 'All')).toHaveAttribute('aria-selected', 'true');

    await press(page, 'KeyF', 'Digit2');
    expect(await asked(stage)).toEqual(['group|0|1']);
    await expect.poll(() => marks(page, 'Banded Iron Shield')).toEqual(['I', 'II']);
    await expect(which(page, 'Banded Iron Shield'), 'answered, the asking is over').toHaveCount(0);

    await press(page, 'KeyF', 'KeyF');
    await expect(which(page, 'Banded Iron Shield'), 'the group key again calls it off').toHaveCount(0);

    await press(page, 'KeyF', 'Digit1');
    expect(await asked(stage)).toEqual(['group|0|1', 'group|0|0']);
    await expect.poll(() => marks(page, 'Banded Iron Shield')).toEqual(['II']);
    const list = await lastList(stage);
    expect(list.favorites[0].groups).toEqual([1]);
    expect(list.sets[0], 'out of the group, it is no longer its off hand').toEqual({ unequipArmor: false, unequipHands: true, main: 21, off: -1 });
    expect(await said(stage), 'the game answers a group with the list: the page does not ask').toEqual(['favorites', 'group|0|1', 'group|0|0']);

    await press(page, 'Escape');
    expect(await isUp(stage), 'with nothing asked, Escape ends the menu').toBe(false);
  });

  test('a group for a favorite on the pad: X asks, left and right choose, A answers, B backs out', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await tap(stage, 'west');
    await expect(which(page, 'Banded Iron Shield')).toBeVisible();
    await tap(stage, 'dpadRight', 'dpadRight');
    await expect(page.locator('.slot').nth(2)).toHaveClass(/selected/);
    await tap(stage, 'south');
    expect(await asked(stage)).toEqual(['group|0|2']);
    await expect.poll(() => marks(page, 'Banded Iron Shield')).toEqual(['I', 'III']);

    await tap(stage, 'west', 'dpadLeft', 'south');
    expect(await asked(stage), 'left of the first group is the eighth').toEqual(['group|0|2', 'group|0|7']);

    await tap(stage, 'west');
    await expect(which(page, 'Banded Iron Shield')).toBeVisible();
    await tap(stage, 'east');
    await expect(which(page, 'Banded Iron Shield')).toHaveCount(0);
    expect(await isUp(stage), 'B leaves the asking').toBe(true);
    await tap(stage, 'west', 'west');
    await expect(which(page, 'Banded Iron Shield'), 'X again calls it off').toHaveCount(0);
    expect(await asked(stage)).toHaveLength(2);

    await tap(stage, 'east');
    expect(await isUp(stage), 'B ends the menu').toBe(false);
  });

  test("under a group's tab: its favorites and hands, using it, taking one out, and how it is used", async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyC', 'KeyC', 'KeyC', 'KeyC');
    await expect(page.locator('.kicker')).toHaveText('Group I');
    await expect(page.locator('.tile')).toHaveCount(5);
    await expect(tile(page, 'Battle Cry')).toHaveCount(0);
    await expect(tile(page, 'Steel Sword')).toContainText('Main hand');
    await expect(tile(page, 'Banded Iron Shield')).toContainText('Off hand');
    expect(await marks(page, 'Steel Sword'), "the group's own mark is not on its own favorites").toEqual([]);
    await expect(option(page, 'Set hands from what you hold')).toContainText('Right: Steel Sword, Left: Banded Iron Shield');
    expect(await isOn(page, 'Take off other armor')).toBe('false');
    expect(await isOn(page, 'Empty both hands first')).toBe('true');
    for (const word of ['Out of group', 'Use group']) await expect(hint(page, word)).toBeVisible();

    await press(page, 'KeyR');
    await expect.poll(() => said(stage)).toEqual(['favorites', 'usegroup|0', 'favorites', 'favorites']);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('Group I used: 5 of its favorites'.replace('Group I', 'Group 1')));

    await press(page, 'KeyF');
    expect((await asked(stage)).at(-1), 'no asking which group here').toBe('group|0|0');
    await expect(tile(page, 'Banded Iron Shield')).toHaveCount(0);
    await expect(option(page, 'Set hands from what you hold')).toContainText('Right: Steel Sword');
    await expect(option(page, 'Set hands from what you hold')).not.toContainText('Left');

    // The settings are a row under the favorites: down from the last row, and up from the first.
    await expect(selected(page)).toHaveText('Steel Armor');
    await press(page, 'KeyS');
    await expect(selected(page)).toHaveText('Unrelenting Force');
    await press(page, 'KeyS');
    await expect(option(page, 'Set hands from what you hold')).toHaveClass(/selected/);
    await expect(hint(page, 'Change')).toBeVisible();
    await expect(hint(page, 'Use')).toHaveCount(0);
    await press(page, 'KeyS');
    await expect(selected(page), 'down from the settings is the first row again').toHaveText('Steel Armor');
    await press(page, 'KeyD', 'KeyD', 'KeyW');
    await expect(option(page, 'Empty both hands first'), 'up from the first row, in the same column').toHaveClass(/selected/);
    await press(page, 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('groupset|0|1');
    await expect.poll(() => isOn(page, 'Empty both hands first')).toBe('false');
    await press(page, 'KeyA', 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('groupset|0|0');
    await expect.poll(() => isOn(page, 'Take off other armor')).toBe('true');
    expect((await lastList(stage)).sets[0]).toEqual({ unequipArmor: true, unequipHands: false, main: 21, off: -1 });
    await press(page, 'KeyW');
    await expect(selected(page), 'up from a setting is the last row').toHaveText('Unrelenting Force');
  });

  test("a group's hands are set from what the player holds", async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyC', 'KeyC', 'KeyC', 'KeyC', 'KeyC');
    await expect(option(page, 'Set hands from what you hold')).toContainText('In the order added');
    await press(page, 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('use|8');
    await expect(tile(page, 'Hunting Bow')).toContainText('Both hands');

    await press(page, 'KeyW', 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('groupset|1|2');
    await expect(option(page, 'Set hands from what you hold')).toContainText('Right: Hunting Bow');
    await expect(tile(page, 'Hunting Bow')).toContainText('Main hand');
    expect((await lastList(stage)).sets[1]).toEqual({ unequipArmor: false, unequipHands: true, main: 8, off: -1 });
  });

  test("the pad under a group's tab: Y uses the group, X takes the favorite out", async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await tap(stage, 'rightShoulder', 'rightShoulder', 'rightShoulder', 'rightShoulder', 'rightShoulder', 'rightShoulder');
    await expect(tile(page, 'Potion of Minor Magicka (4)')).toBeVisible();
    await expect(tile(page, 'Hunting Bow')).toHaveCount(0);
    await tap(stage, 'north');
    expect(await asked(stage)).toEqual(['usegroup|2']);
    await expect(tile(page, 'Flames')).toContainText('Left hand');
    await expect(tile(page, 'Flames')).toContainText('Off hand');
    await expect(tile(page, 'Healing')).toContainText('Right hand');
    await expect(tile(page, 'Battle Cry')).toContainText('In use');
    await expect(tile(page, 'Potion of Minor Magicka (3)'), 'a potion in the group is drunk').toBeVisible();
    expect(await notes(stage)).toContainEqual(expect.stringContaining('Group 3 used: 4 of its favorites'));

    await tap(stage, 'west');
    expect((await asked(stage)).at(-1)).toBe('group|1|2');
    await expect(tile(page, 'Battle Cry')).toHaveCount(0);
  });

  test('the mouse: the pointer selects, a click uses or changes, the hints and the question of which group are buttons', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Elven Dagger')).toBeVisible();
    await page.waitForTimeout(700); // the plate has risen
    await tile(page, 'Elven Dagger').hover();
    const dagger = await tile(page, 'Elven Dagger').boundingBox();
    await page.mouse.move(dagger.x + dagger.width - 40, dagger.y + dagger.height / 2);
    await expect(selected(page)).toHaveText('Elven Dagger');
    await tile(page, 'Dwarven War Axe').click();
    expect(await asked(stage)).toEqual(['use|4']);
    await expect(tile(page, 'Dwarven War Axe')).toContainText('Right hand');

    await page.getByRole('button', { name: /Group$/ }).click();
    await expect(which(page, 'Dwarven War Axe')).toBeVisible();
    await page.locator('.slot').nth(3).click();
    expect((await asked(stage)).at(-1)).toBe('group|4|3');
    await expect.poll(() => marks(page, 'Dwarven War Axe')).toEqual(['IV']);
    await expect(tab(page, 'IV')).toContainText('1');
    await page.getByRole('button', { name: /Group$/ }).click();
    await page.getByRole('dialog').getByRole('button', { name: /Back$/ }).click();
    await expect(which(page, 'Dwarven War Axe')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);

    await tab(page, 'IV').click();
    await option(page, 'Take off other armor').click();
    expect((await asked(stage)).at(-1)).toBe('groupset|3|0');
    await expect.poll(() => isOn(page, 'Take off other armor')).toBe('true');
    await expect(option(page, 'Take off other armor')).toHaveClass(/selected/);
    await page.getByRole('button', { name: /Use group$/ }).click();
    expect((await asked(stage)).at(-1)).toBe('usegroup|3');
    await page.getByRole('button', { name: /Close$/ }).click();
    expect((await said(stage)).at(-1)).toBe('close');
    expect(await isUp(stage)).toBe(false);
  });

  test('a poison: the game asks in a box of its own, and the page comes back', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyC', 'KeyC');
    await expect(tile(page, 'Weak Poison (2)')).toBeVisible();
    await press(page, 'KeyW', 'KeyE');
    expect(await asked(stage)).toEqual(['use|25']);
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({ text: 'Do you wish to poison your Steel Sword?', buttons: ['Yes', 'No'] });
    expect(await stage.harness((h) => h.state())).toBe('aside');

    await stage.harness((h) => h.answer(0));
    await expect.poll(() => isUp(stage)).toBe(true);
    expect(await stage.harness((h) => h.received('show').length)).toBe(2);
    await expect(tile(page, 'Weak Poison'), 'one is used, and the page is on the tab it was on').toBeVisible();
    await expect(tile(page, 'Banded Iron Shield')).toHaveCount(0);
    await expect(selected(page), 'and on the favorite').toHaveText('Weak Poison');
  });

  test("the game's Favorites key and cancel ask the game to close, Escape ends the menu in the host", async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyQ');
    expect(await said(stage)).toEqual(['favorites', 'close']);
    expect(await isUp(stage)).toBe(false);

    await press(page, 'F4');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'Tab');
    expect(await said(stage)).toEqual(['favorites', 'close', 'favorites', 'close']);
    expect(await isUp(stage)).toBe(false);

    await press(page, 'F4');
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage), "Escape is the host's: the page says nothing").toHaveLength(5);
  });

  test('game events: the page is told nothing, and shows the change when it next asks', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'typical');
    await expect(tile(page, 'Steel Sword')).toContainText('Right hand');
    await stage.harness((h) => h.event('handsEmptied'));
    expect(await updates(stage), 'nothing is sent unasked').toHaveLength(1);
    await expect(tile(page, 'Steel Sword'), 'the page shows what it was last told').toContainText('Right hand');
    await press(page, 'Tab', 'F4');
    await expect(tile(page, 'Steel Sword')).toBeVisible();
    await expect(tile(page, 'Steel Sword')).not.toContainText('Right hand');
    await expect(tile(page, 'Banded Iron Shield'), "a shield is the left hand's").not.toContainText('In use');

    // A favorite gone from the pack gives every one after it a new number, which the page has yet to hear.
    await stage.harness((h) => h.event('favoriteGone'));
    await expect(tile(page, 'Banded Iron Shield')).toBeVisible();
    await press(page, 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('use|0');
    await expect(tile(page, 'Banded Iron Shield')).toHaveCount(0);
    await expect(tile(page, 'Battle Cry'), 'the game used what has that number now').toContainText('In use');
    expect((await lastList(stage)).favorites).toHaveLength(26);
  });

  test('what a favorite is: by its tab from the plugin as it is, by its form type from one that sends it', async ({ page }) => {
    const art = (name) => tile(page, name).locator('.art img').first();
    let stage = await openStage(page, 'favorites', 'typical');
    await expect(art('Steel Sword')).toHaveAttribute('src', /\/equipped\.png$/);
    await expect(art('Banded Iron Shield')).toHaveAttribute('src', /\/equipped\.png$/);
    await expect(art('Weak Poison (2)')).toHaveAttribute('src', /\/cat-potions\.png$/);
    await expect(art('Unrelenting Force')).toHaveAttribute('src', /\/cat-magic\.png$/);
    await expect(tile(page, 'Steel Sword')).toContainText('Gear · Right hand');
    expect((await lastList(stage)).favorites[21].type).toBeUndefined();

    stage = await openStage(page, 'favorites', 'told');
    for (const [name, icon, word] of [
      ['Steel Sword', 'cat-weapons', 'Weapon'],
      ['Banded Iron Shield', 'cat-apparel', 'Apparel'],
      ['Steel Arrow (87)', 'arrow', 'Ammunition'],
      ['Torch (3)', 'torch', 'Light'],
      ['Venison Stew (2)', 'cat-potions', 'Potion'],
      ['Flames', 'cat-magic', 'Spell'],
      ['Scroll of Fireball (2)', 'cat-scrolls', 'Scroll'],
      ['Unrelenting Force', 'cat-shouts', 'Shout'],
    ]) {
      await expect(art(name)).toHaveAttribute('src', new RegExp(`/${icon}\\.png$`));
      await expect(tile(page, name)).toContainText(word);
    }
    expect((await lastList(stage)).favorites[21]).toMatchObject({ text: 'Steel Sword', kind: 'gear', type: 41 });
    await expect(page.locator('.keys > button').nth(0).locator('img'), 'the strip of hotkeys has the same icon').toHaveAttribute('src', /\/cat-weapons\.png$/);
  });

  test('empty: no favorites, and no keys from the game', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'empty');
    await expect(page.getByText('No favorites yet.')).toBeVisible();
    expect((await lastShow(stage)).state).toEqual({});
    expect(await lastList(stage)).toMatchObject({ favorites: [] });
    await expect(hint(page, 'Close')).toBeVisible();
    for (const word of ['Use', 'Group', 'Hotkey']) await expect(hint(page, word), 'nothing to press it for').toHaveCount(0);
    await expect(page.locator('.keys > button:disabled'), 'every hotkey is free').toHaveCount(8);
    await press(page, 'KeyE', 'KeyS', 'KeyD', 'KeyF', 'KeyR', 'Digit1', 'KeyQ', 'PageDown');
    await tap(stage, 'south', 'dpadDown', 'west', 'north', 'rightTrigger');
    expect(await said(stage), 'nothing to use, and Q and 1 are not known as the game\'s keys').toEqual(['favorites']);
    expect(await isUp(stage)).toBe(true);

    await press(page, 'KeyC');
    await expect(page.getByText('Nothing of this kind.')).toBeVisible();
    await press(page, 'KeyC', 'KeyC', 'KeyC');
    await expect(page.getByText('Nothing in this group yet.')).toBeVisible();
    await expect(option(page, 'Set hands from what you hold')).toContainText('In the order added');
    await expect(option(page, 'Set hands from what you hold'), 'with no favorite, the first setting is the selected one').toHaveClass(/selected/);
    await press(page, 'KeyR', 'KeyF', 'KeyS', 'KeyW');
    expect(await said(stage), 'an empty group is not used').toEqual(['favorites']);
    await press(page, 'KeyD', 'KeyD', 'KeyD', 'KeyE');
    expect(await asked(stage)).toEqual(['groupset|0|1']);
    await expect.poll(() => isOn(page, 'Empty both hands first')).toBe('true');

    await press(page, 'Tab');
    expect((await said(stage)).at(-1)).toBe('close');
    expect(await isUp(stage)).toBe(false);
  });

  test('stress: hundreds of favorites, and the selected one stays in view under its light', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'stress');
    await expect(tile(page, 'Ancient Nord Greatsword')).toBeVisible();
    expect((await lastList(stage)).favorites).toHaveLength(220);
    // Virtualized grid renders only visible rows + overscan instead of all 220 tiles at once.
    const rendered = await page.locator('.tile').count();
    expect(rendered).toBeGreaterThan(0);
    expect(rendered).toBeLessThan(220);
    await expect(page.locator('.window .thumb')).toHaveCount(1);
    // The light is on the selected favorite, wherever the list is scrolled to.
    const over = async () => {
      const [light, chosen] = await page.evaluate(() => [document.querySelector('.light'), document.querySelector('.tile.selected')].map((part) => part.getBoundingClientRect().toJSON()));
      return Math.abs(light.x - chosen.x) + Math.abs(light.y - chosen.y) + Math.abs(light.width - chosen.width) + Math.abs(light.height - chosen.height);
    };
    const thumb = () => page.locator('.window .thumb').evaluate((part) => part.getBoundingClientRect().y);
    const before = await thumb();

    for (let step = 0; step < 20; step += 1) await page.keyboard.press('KeyS');
    await press(page, 'KeyD');
    await expect(selected(page)).toHaveText('Glass Cuirass');
    await expect(tile(page, 'Glass Cuirass')).toBeInViewport({ ratio: 1 });
    await expect(tile(page, 'Glass Arrow (250)').first(), 'the row after it shows too').toBeInViewport();
    await expect(tile(page, 'Ancient Nord Greatsword')).not.toBeInViewport();
    await expect.poll(over).toBeLessThan(2);
    expect(await thumb()).toBeGreaterThan(before);
    await press(page, 'KeyE');
    expect(await asked(stage)).toEqual(['use|61']);

    for (let pull = 0; pull < 12; pull += 1) await page.keyboard.press('PageDown');
    await expect(selected(page)).toHaveText('Volkihar Soul Gem');
    await expect(tile(page, 'Volkihar Soul Gem')).toBeInViewport({ ratio: 1 });
    await press(page, 'KeyE');
    expect((await asked(stage)).at(-1)).toBe('use|219');
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('"Volkihar Soul Gem" is nothing the game equips or takes'));

    await press(page, 'KeyS');
    await expect(tile(page, 'Ancient Nord Greatsword'), 'down from the last comes round to the first').toBeInViewport();
    await tap(stage, 'dpadUp');
    await expect(tile(page, 'Volkihar Soul Gem')).toBeInViewport();
    for (let pull = 0; pull < 12; pull += 1) await stage.harness((h) => h.input.tap('leftTrigger'));
    await expect(selected(page)).toHaveText('Ancient Nord Greatsword');
    await expect(tile(page, 'Volkihar Soul Gem')).not.toBeInViewport();

    // The wheel moves the window, and selects what comes under the pointer.
    await tile(page, 'Ancient Nord Lantern').hover();
    await page.mouse.wheel(0, 120);
    await expect(tile(page, 'Ancient Nord Greatsword')).not.toBeInViewport();
    await expect(selected(page)).not.toHaveText('Ancient Nord Greatsword');
    await expect.poll(over).toBeLessThan(2);
  });

  test('stress: the plate stays on the screen and no name runs out of its place, at three sizes', async ({ page }) => {
    for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }]) {
      await page.setViewportSize(size);
      await openStage(page, 'favorites', 'stress');
      await expect(tile(page, 'Ancient Nord Greatsword')).toBeVisible();
      await page.evaluate(() => document.fonts.ready);
      await page.waitForTimeout(700); // the plate has risen
      const [plate, strip, foot] = await page.evaluate(() => ['.plate', '.keys', '.foot'].map((part) => document.querySelector(part).getBoundingClientRect().toJSON()));
      expect(plate.x).toBeGreaterThanOrEqual(0);
      expect(plate.y).toBeGreaterThanOrEqual(0);
      expect(plate.x + plate.width).toBeLessThanOrEqual(size.width);
      expect(plate.y + plate.height, 'the plate ends above the hints').toBeLessThanOrEqual(foot.y + 1);
      expect(strip.y + strip.height, 'the hotkeys are inside the plate').toBeLessThanOrEqual(plate.y + plate.height + 1);
      // Each favorite keeps to its third of the list, and each hotkey to its eighth of the strip.
      const wide = await page.evaluate(() => {
        const out = (parts, frame) => [...document.querySelectorAll(parts)].filter((part) => part.getBoundingClientRect().right > part.closest(frame).getBoundingClientRect().right + 1).length;
        return out('.tile .end', '.tile') + out('.keys > button .name', '.keys > button') + (document.querySelector('.list').scrollWidth > document.querySelector('.list').clientWidth + 1 ? 1 : 0);
      });
      expect(wide).toBe(0);
    }
  });

  test('stress: markup and odd names are drawn as the game wrote them, never run', async ({ page }) => {
    await openStage(page, 'favorites', 'stress');
    await expect(tile(page, "<font color='#ff0000'>Crimson</font> Nirnroot &amp; a <b>bold</b> word (6)")).toHaveCount(1);
    await expect(page.locator('.menu font, .menu b')).toHaveCount(0);
    // Scroll/filter to verify off-screen virtualized stress names render verbatim when brought into view.
    await page.keyboard.press('Space');
    await page.keyboard.type('$FAV_ITEM_0451');
    await expect(tile(page, '$FAV_ITEM_0451 (250)')).toHaveCount(1);
    await page.keyboard.press('Escape');
    await page.keyboard.press('Space');
    await page.keyboard.type('spaces before');
    await expect(tile(page, 'spaces before and after')).toHaveCount(1);
    await page.keyboard.press('Escape');
    await page.keyboard.press('Space');
    await page.keyboard.type('Unnamed');
    await expect(tile(page, 'Unnamed'), 'a favorite with no name still has a row').toHaveCount(1);
  });

  test('stress: a game slow to act, a full group, and a group with favorites that are gone', async ({ page }) => {
    const stage = await openStage(page, 'favorites', 'stress');
    await expect(tile(page, 'Ancient Nord Greatsword')).toContainText('Both hands');
    await press(page, 'KeyE');
    await expect.poll(() => said(stage), 'asked again twice, for a game that takes its time').toEqual(['favorites', 'use|0', 'favorites', 'favorites']);
    await expect(tile(page, 'Ancient Nord Greatsword')).not.toContainText('Both hands');

    await press(page, 'KeyW', 'KeyF');
    await expect(which(page, 'Volkihar Soul Gem')).toBeVisible();
    await expect(page.locator('.slot').nth(0)).toContainText('32');
    await press(page, 'Digit1');
    expect((await asked(stage)).at(-1)).toBe('group|219|0');
    await expect(page.getByText('Group I is full.')).toBeVisible();
    expect(await lastList(stage)).toMatchObject({ full: 0 });
    expect((await lastList(stage)).favorites[219].groups, 'it is not in the group').toEqual([7]);
    await press(page, 'KeyS');
    await expect(page.getByText('Group I is full.'), 'the next key clears the notice').toHaveCount(0);

    await press(page, 'KeyC', 'KeyC', 'KeyC', 'KeyC', 'KeyC', 'KeyC', 'KeyR');
    expect((await asked(stage)).at(-1)).toBe('usegroup|2');
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('2 that are favorites no more were taken out'));

    // Playwright has no F13 to press: the key event is made by hand.
    await page.evaluate(() => document.body.dispatchEvent(new KeyboardEvent('keydown', { code: 'F13', key: 'F13', bubbles: true })));
    expect((await said(stage)).at(-1), "the second of the game's Favorites keys").toBe('close');
    expect(await isUp(stage)).toBe(false);
  });
});
