// The main menu on the stage: the entries with the keyboard, the pad and the mouse, the three questions, the
// entries that are menus of the game's own, and the list of saves to load from, each with what the page says
// to the plugin for it. The keys are the game's defaults: W S A D, E to accept, Tab to cancel.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/mainmenu.json', import.meta.url), 'utf8'));

const open = (page, scenario = 'typical') => openStage(page, 'mainmenu', scenario, { backdrop: 'title' });
// The page's messages but 'detail', which it sends once the selection has rested on a save: when is the
// clock's to say.
const steps = async (stage) => (await said(stage)).filter((text) => !text.startsWith('detail|'));
const press = async (page, ...codes) => {
  for (const code of codes) await page.keyboard.press(code);
};
// One press of the pad at a time.
const tap = async (stage, ...controls) => {
  for (const control of controls) await stage.harness((h, c) => h.input.tap(c), control);
};
const times = (count, what) => Array(count).fill(what);
const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const updates = (stage) => stage.harness((h) => h.received('update').map((text) => JSON.parse(text)));
const shows = (stage) => stage.harness((h) => h.received('show').map((text) => JSON.parse(text)));
const word = (page, text) => page.getByText(text, { exact: true });
// The entry the light is on.
const chosen = (page) => page.getByRole('listbox', { name: 'Main menu' }).locator('[aria-selected="true"]');

// The typical game's saves to load: fourteen of Ragna's, newest first.
async function toLoad(page) {
  await press(page, 'KeyS', 'KeyS', 'KeyE');
  await expect(page.getByText('Sleeping Giant Inn')).toBeVisible();
}

test.describe('main menu', () => {
  test('comes up on Continue, with the save it loads and the game version, and says nothing', async ({ page }) => {
    const stage = await open(page);
    for (const name of ['Continue', 'New', 'Load', 'Creations', 'Credits', 'Quit']) await expect(word(page, name)).toBeVisible();
    await expect(chosen(page)).toHaveText('Continue');
    await expect(word(page, 'Last saved game')).toBeVisible();
    await expect(word(page, 'Breezehome')).toBeVisible();
    await expect(word(page, 'Ragna, Nord, Level 27')).toBeVisible();
    await expect(word(page, '61h 12m')).toBeVisible();
    await expect(word(page, '1.6.1170.0')).toBeVisible();
    const [shown] = await shows(stage);
    expect(shown.state).toMatchObject({
      entries: fixture.scenarios.typical.data.entries,
      last: { text: 'Breezehome', file: { name: 'Ragna', level: 27, played: 3672, saved: '2026-11-21 20:13' }, raceName: 'Nord' },
      version: '1.6.1170.0',
      resumed: false,
      mayLoad: -1,
    });
    expect(shown.state.last.shot.src.startsWith('data:image/png;base64,')).toBe(true);
    expect(await said(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('up and down go round the entries, and cancel and Escape leave the menu where it is', async ({ page }) => {
    const stage = await open(page);
    await page.keyboard.press('KeyW');
    await expect(chosen(page)).toHaveText('Quit');
    await page.keyboard.press('KeyS');
    await expect(chosen(page)).toHaveText('Continue');
    await press(page, 'KeyS', 'KeyS');
    await expect(chosen(page)).toHaveText('Load');
    await press(page, 'Tab', 'Escape');
    await expect(chosen(page)).toHaveText('Load');
    expect(await isUp(stage)).toBe(true);
    expect(await said(stage)).toEqual([]);
  });

  test('Continue asks first: no leaves it, yes loads the last save', async ({ page }) => {
    const stage = await open(page);
    await page.keyboard.press('KeyE');
    const question = page.getByText('Continue from your last saved game?');
    await expect(question).toBeVisible();
    await page.keyboard.press('Tab');
    await expect(question).toHaveCount(0);
    expect(await said(stage)).toEqual([]);
    // Right to No, and accept: no again.
    await press(page, 'KeyE', 'KeyD', 'KeyE');
    await expect(question).toHaveCount(0);
    expect(await said(stage)).toEqual([]);
    await press(page, 'KeyE');
    await expect(question).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['continue']);
    expect((await notes(stage)).some((note) => note.startsWith("the game loads 'Autosave1_5A3C1F0E_"))).toBe(true);
  });

  test('New and Quit ask first, each with its own question', async ({ page }) => {
    const stage = await open(page);
    await press(page, 'KeyS', 'KeyE');
    await expect(page.getByText('Start a new game?')).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(page.getByText('Start a new game?')).toHaveCount(0);
    await press(page, 'KeyW', 'KeyW', 'KeyE');
    await expect(page.getByText('Quit to desktop?')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['quit']);
    // The menu opens again as new: on Continue, with no question up.
    await stage.harness((h) => h.open());
    await expect(chosen(page)).toHaveText('Continue');
    await expect(page.getByText('Quit to desktop?')).toHaveCount(0);
    await press(page, 'KeyS', 'KeyE', 'KeyE');
    expect(await said(stage)).toEqual(['quit', 'new']);
    expect((await notes(stage)).some((note) => note.startsWith('the game starts a new game'))).toBe(true);
  });

  test("with the pad: the d-pad moves, A accepts, B answers no, and the hints name the pad's buttons", async ({ page }) => {
    const stage = await open(page);
    await tap(stage, 'dpadDown', 'dpadDown', 'dpadUp');
    await expect(chosen(page)).toHaveText('New');
    await tap(stage, 'south');
    await expect(page.getByText('Start a new game?')).toBeVisible();
    await tap(stage, 'east');
    await expect(page.getByText('Start a new game?')).toHaveCount(0);
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(true);
    await tap(stage, 'south', 'south');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['new']);
  });

  test('the mouse: a click on an entry chooses it, and a click on a button answers', async ({ page }) => {
    const stage = await open(page);
    await word(page, 'Quit').click();
    await expect(page.getByText('Quit to desktop?')).toBeVisible();
    await page.getByRole('button', { name: 'No', exact: true }).click();
    await expect(page.getByText('Quit to desktop?')).toHaveCount(0);
    expect(await said(stage)).toEqual([]);
    await word(page, 'Quit').click();
    await page.getByRole('button', { name: 'Yes', exact: true }).click();
    expect(await said(stage)).toEqual(['quit']);
  });

  test("an entry of the game's own: the page asks for it, steps aside, and comes back where it was", async ({ page }) => {
    const stage = await open(page);
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({ text: 'The game\'s own menu for "creations" is up, over the main menu.', buttons: ['Close it'] });
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['game|creations']);
    await stage.harness((h) => h.answer(0));
    await expect(chosen(page)).toHaveText('Creations');
    expect(await isUp(stage)).toBe(true);
    expect((await shows(stage)).at(-1).state).toMatchObject({ resumed: true, mayLoad: -1 });
    expect(await said(stage)).toEqual(['game|creations']);
  });

  test('a message of the game opens above the menu: the page steps aside and is back on the same entry', async ({ page }) => {
    const stage = await open(page);
    await press(page, 'KeyS', 'KeyS');
    await stage.harness((h) => h.event('notice'));
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.answer(0));
    await expect(chosen(page)).toHaveText('Load');
    expect(await said(stage)).toEqual([]);
  });

  test('Load lists the saves of the character played last, asks about the one the light rests on, and cancel leaves the list', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    await expect(word(page, 'Last saved game')).toHaveCount(0);
    await expect.poll(() => said(stage)).toContain('detail|0');
    await expect(word(page, '061.12.07')).toBeVisible();
    const first = (await updates(stage)).find((message) => message.saves);
    expect(first).toMatchObject({ saves: { saving: false, characters: false, from: 0, processed: 14, total: 14 } });
    expect(first.saves.rows[0]).toEqual({ text: 'Breezehome', fileNum: 'AUTO', file: { name: 'Ragna', level: 27, played: 3672, saved: '2026-11-21 20:13' } });
    expect((await updates(stage)).find((message) => message.detail)).toMatchObject({
      detail: { row: 0, text: 'Breezehome', name: 'Ragna', raceName: 'Nord', level: 27, playTime: '061.12.07' },
      shot: { row: 0, width: 320, height: 192 },
      fileless: false,
    });
    await page.keyboard.press('Tab');
    await expect(word(page, 'Last saved game')).toBeVisible();
    await expect(chosen(page)).toHaveText('Load');
    expect(await isUp(stage)).toBe(true);
    expect(await steps(stage)).toEqual(['saves|load', 'stop']);
  });

  test('loading asks the game first, then the player: no forgets it, yes loads', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    await page.keyboard.press('KeyE');
    const question = page.getByText('Load this game?');
    await expect(question).toBeVisible();
    expect((await updates(stage)).findLast((message) => 'mayLoad' in message)).toEqual({ mayLoad: 0 });
    await press(page, 'KeyD', 'KeyE');
    await expect(question).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await expect(question).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await steps(stage)).toEqual(['saves|load', 'ask|0', 'noload', 'ask|0', 'load|0']);
    expect((await notes(stage)).some((note) => note.startsWith("the game loads 'Autosave1_5A3C1F0E_"))).toBe(true);
  });

  test("a save that needs the game's own message: the page steps aside, and finds the answer when it is back", async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    await press(page, ...times(9, 'KeyS'), 'KeyE');
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({
      text: 'This save relies on content that is no longer present. Some objects may no longer be available. Continue Loading?',
      buttons: ['Yes', 'No'],
    });
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.answer(0));
    await expect(page.getByText('Load this game?')).toBeVisible();
    await expect(word(page, 'Goldenglow Estate').first()).toBeVisible();
    expect((await shows(stage)).at(-1).state).toMatchObject({ resumed: true, mayLoad: 9 });
    expect((await steps(stage)).slice(1)).toEqual(['ask|9', 'list']);
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect((await steps(stage)).at(-1)).toBe('load|9');
  });

  test('a corrupt save is marked once the game has read it, and the game refuses it with a message of its own', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    await press(page, ...times(12, 'KeyS'));
    await expect(word(page, 'Corrupt')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({ text: 'This save appears to be corrupt and cannot be loaded.', buttons: ['OK'] });
    await stage.harness((h) => h.answer(0));
    await expect(word(page, 'Helgen Keep')).toBeVisible();
    await expect(page.getByText('Load this game?')).toHaveCount(0);
    await expect(page.getByText('Asking the game...')).toHaveCount(0);
    expect((await steps(stage)).slice(1)).toEqual(['ask|12', 'list']);
    expect((await shows(stage)).at(-1).state).toMatchObject({ resumed: true, mayLoad: -1 });
  });

  test('the characters sidebar: All Characters at top, last-used selected, clicking and keys switch characters', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    const chars = page.getByRole('listbox', { name: 'Characters' });
    await expect(chars).toBeVisible();
    await expect(chars.getByRole('option')).toHaveCount(4);
    await expect(chars.getByRole('option').nth(0)).toContainText('All Characters');
    await expect(chars.getByRole('option').nth(0)).toContainText('19');
    await expect(chars.getByRole('option').nth(1)).toContainText('Ragna');
    await expect(chars.getByRole('option').nth(1)).toContainText('14');
    await expect(chars.getByRole('option').nth(1)).toHaveAttribute('aria-selected', 'true');
    await expect(word(page, "Ragna's Saves")).toBeVisible();

    // Click Dar'Zhan in the left sidebar directly.
    await chars.getByRole('option', { name: /Dar'Zhan/ }).click();
    await expect(word(page, "Dar'Zhan's Saves")).toBeVisible();
    await expect(word(page, 'The Ragged Flagon')).toBeVisible();
    await expect(word(page, 'Breezehome')).toHaveCount(0);

    // With the pad: Y focuses Characters, up/down moves cursor to All Characters, A selects it.
    await tap(stage, 'north');
    await tap(stage, 'dpadUp', 'dpadUp');
    await tap(stage, 'south');
    await expect(word(page, 'All Saves')).toBeVisible();
    await expect(word(page, 'Breezehome')).toBeVisible();

    const darId = parseInt('1B7E44A2', 16);
    expect(await steps(stage)).toEqual(['saves|load', `character|id|${darId}`, 'character|all']);
    const lastCharList = (await updates(stage)).findLast((message) => message.characterList);
    expect(lastCharList.characterList.selected).toBe('all');
    expect(lastCharList.characterList.total).toBe(19);
    expect(lastCharList.characterList.items.map((item) => item.text)).toEqual(['Ragna', "Dar'Zhan", 'Elsinire']);
    expect((await updates(stage)).findLast((message) => message.saves)).toMatchObject({ saves: { characters: false, total: 19 } });
  });

  test('deleting a save asks first, and the list and sidebar counts come again without it', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    const chars = page.getByRole('listbox', { name: 'Characters' });
    await expect(chars.getByRole('option').nth(0)).toContainText('19');
    await expect(chars.getByRole('option').nth(1)).toContainText('14');
    await page.keyboard.press('KeyX');
    const question = page.getByText('Delete this save?');
    await expect(question).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(question).toHaveCount(0);
    await expect(word(page, 'Breezehome')).toHaveCount(1);
    // With the pad: X, then A on Yes.
    await tap(stage, 'west');
    await expect(question).toBeVisible();
    await tap(stage, 'south');
    await expect(word(page, 'Breezehome')).toHaveCount(0);
    await expect(word(page, 'Dragonsreach')).toBeVisible();
    await expect(chars.getByRole('option').nth(0)).toContainText('18');
    await expect(chars.getByRole('option').nth(1)).toContainText('13');
    expect(await steps(stage)).toEqual(['saves|load', 'delete|0']);
    expect((await updates(stage)).findLast((message) => message.saves).saves.rows).toHaveLength(13);
    expect((await notes(stage)).some((note) => note.startsWith("the game deletes 'Autosave1_5A3C1F0E_"))).toBe(true);
    // The deleted save was the one Continue loads: the game tells of the next, and the page shows it.
    const told = (await updates(stage)).findLast((message) => message.entries);
    const next = fixture.scenarios.typical.data.saves[1].text;
    expect(told.last).toMatchObject({ text: next });
    expect(told.entries).toEqual(fixture.scenarios.typical.data.entries);
    await page.keyboard.press('Tab');
    await expect(word(page, 'Last saved game')).toBeVisible();
    await expect(word(page, next)).toBeVisible();
  });

  test('the game sets its menu up anew with no save left: Continue and Load are shut, and the light moves on', async ({ page }) => {
    const stage = await open(page);
    await expect(chosen(page)).toHaveText('Continue');
    await stage.harness((h) => h.event('setup'));
    await expect(word(page, 'Last saved game')).toHaveCount(0);
    await expect(chosen(page)).toHaveText('New');
    const list = page.getByRole('listbox', { name: 'Main menu' });
    await expect(list.getByRole('option').filter({ hasText: 'Continue' })).toContainText('Off');
    await expect(list.getByRole('option').filter({ hasText: 'Load' })).toContainText('Off');
    // A shut entry cannot be chosen.
    await press(page, 'KeyW', 'KeyE');
    await expect(chosen(page)).toContainText('Continue');
    expect(await said(stage)).toEqual([]);
    // The light stays on an entry that can still be chosen.
    await press(page, 'KeyW');
    await expect(chosen(page)).toHaveText('Quit');
    await stage.harness((h) => h.event('setup'));
    await expect(chosen(page)).toHaveText('Quit');
    expect(stage.errors).toEqual([]);
  });

  test('a message of the game over the list of saves: the page is back in the list and asks for it again', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    await press(page, 'KeyS', 'KeyS');
    await stage.harness((h) => h.event('notice'));
    await stage.harness((h) => h.answer(0));
    await expect(word(page, 'Sleeping Giant Inn')).toBeVisible();
    await expect(page.getByRole('listbox', { name: 'Saved games' }).locator('[aria-selected="true"]')).toContainText('Dragonsreach');
    expect(await steps(stage)).toEqual(['saves|load', 'list']);
  });

  test('secondary menu navigation: clicking another main menu entry from Load leaves Load and opens it directly', async ({ page }) => {
    const stage = await open(page);
    await toLoad(page);
    const rail = page.getByRole('listbox', { name: 'Main menu' });
    const entry = (name) => rail.getByRole('option', { name, exact: true });

    // Hovering another entry while Load is open keeps Load highlighted until clicked.
    await entry('New').hover();
    await expect(chosen(page)).toHaveText('Load');

    // Clicking New directly stops the save list and asks to start a new game.
    await entry('New').click();
    await expect(page.getByText('Start a new game?')).toBeVisible();
    await expect(chosen(page)).toHaveText('New');
    await page.keyboard.press('Escape');
    await expect(page.getByText('Start a new game?')).toHaveCount(0);
    expect(await steps(stage)).toEqual(['saves|load', 'stop']);
  });

  test('ten entries, long and odd names: every one can be reached, and one the game has shut cannot be chosen', async ({ page }) => {
    const stage = await open(page, 'stress');
    await expect(page.getByText('Mod Manager and Downloadable Content from the Old Kingdom of the Reach')).toBeVisible();
    await expect(page.getByText('Hjælp & Ünterstützung – помощь')).toBeVisible();
    // An entry with no words of the game's shows its id.
    await expect(word(page, 'news')).toBeVisible();
    await press(page, ...times(5, 'KeyS'));
    await expect(chosen(page)).toContainText('Anniversary Upgrade');
    await expect(chosen(page)).toContainText('Off');
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(true);
    expect(await said(stage)).toEqual([]);
    await press(page, 'KeyW', 'KeyE');
    await expect.poll(() => said(stage)).toEqual(['game|mods']);
    expect(stage.errors).toEqual([]);
  });

  test('the triggers page through 195 saves, which came a batch at a time', async ({ page }) => {
    const stage = await open(page, 'stress');
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect.poll(() => said(stage)).toContain('detail|0');
    await tap(stage, 'rightTrigger', 'rightTrigger');
    const rested = async () => Number((await said(stage)).filter((text) => text.startsWith('detail|')).at(-1).split('|')[1]);
    await expect.poll(rested).toBeGreaterThan(10);
    const far = await rested();
    await page.keyboard.press('PageUp');
    await expect.poll(rested).toBeLessThan(far);
    const batches = (await updates(stage)).filter((message) => message.saves).map((message) => message.saves.from);
    expect(batches.slice(0, 3)).toEqual([0, 30, 60]);
    expect((await updates(stage)).findLast((message) => message.saves)).toMatchObject({ saves: { processed: 195, total: 195 } });
    expect(stage.errors).toEqual([]);
  });

  test('no saves: nothing to continue or load, and no last save', async ({ page }) => {
    const stage = await open(page, 'firstRun');
    await expect(chosen(page)).toHaveText('New');
    for (const name of ['Continue', 'Load', 'Last saved game']) await expect(word(page, name)).toHaveCount(0);
    expect((await shows(stage))[0].state).toMatchObject({ last: null });
    await press(page, 'KeyE', 'KeyE');
    expect(await said(stage)).toEqual(['new']);
  });

  test("what the game holds back: a last save with no picture or place, Load as the game's own, Creations shut", async ({ page }) => {
    const stage = await open(page, 'plain');
    await expect(word(page, 'Unnamed')).toBeVisible();
    await expect(word(page, 'Ragna, Nord, Level 27')).toBeVisible();
    expect((await shows(stage))[0].state).toMatchObject({ last: { text: '', shot: null }, version: '' });
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    await expect(chosen(page)).toContainText('Creations');
    expect(await said(stage)).toEqual([]);
    await press(page, 'KeyW', 'KeyE');
    await expect.poll(() => said(stage)).toEqual(['game|load']);
    expect(await isUp(stage)).toBe(false);
  });

  test('a slow disk: the list says how far the game has read, and a save shows what its name tells until it is read', async ({ page }) => {
    const stage = await open(page, 'slow');
    await press(page, 'KeyS', 'KeyS', 'KeyE');
    await expect(page.getByText('Reading 5 of 14')).toBeVisible();
    await expect(word(page, '61h 12m')).toBeVisible();
    await expect(page.getByText('Reading 10 of 14')).toBeVisible({ timeout: 4000 });
    await expect(word(page, '061.12.07')).toBeVisible();
    // Leaving stops the list: no batch comes after.
    await page.keyboard.press('Tab');
    const came = (await updates(stage)).filter((message) => message.saves).length;
    await page.waitForTimeout(1800);
    expect((await updates(stage)).filter((message) => message.saves).length).toBe(came);
    expect(await steps(stage)).toEqual(['saves|load', 'stop']);
  });

  test("the UI scale makes what is in the plates smaller, not the entries' column or the last save's card", async ({ page }) => {
    // At 1920 by 1080, where the frame's lengths are whole pixels: a unit of the frame is a pixel.
    const box = (selector) => page.locator(selector).evaluate((el) => ['left', 'width'].map((side) => Math.round(el.getBoundingClientRect()[side] * 10) / 10));
    for (const scale of [1, 0.8]) {
      await openStage(page, 'mainmenu', 'typical', { backdrop: 'title', scale });
      await expect(word(page, 'Last saved game')).toBeVisible();
      await expect.poll(() => box('.entries'), `the entries at a scale of ${scale}`).toEqual([1364, 460]);
      await expect.poll(() => box('.last')).toEqual([96, 488]);
      // The picture fills the card's plate, inside the plate's padding of 24 units of the scale.
      expect((await box('.last .shot'))[1]).toBeCloseTo(488 - 48 * scale, 0);
      // An entry's row is 68 units of the scale.
      const row = await chosen(page).evaluate((el) => el.getBoundingClientRect().height);
      expect(row).toBeCloseTo(68 * scale, 0);
    }
  });

  test('startup compatibility warnings show in the left column and can be dismissed without blocking entries', async ({ page }) => {
    const stage = await open(page);
    await expect(page.getByRole('alert', { name: 'Compatibility warnings' })).toHaveCount(0);
    await stage.harness((h) => h.event('compatWarnings'));
    const alert = page.getByRole('alert', { name: 'Compatibility warnings' });
    await expect(alert).toBeVisible();
    await expect(alert).toContainText('2 conflicting mods detected');
    await expect(alert).toContainText('SkyUI is still enabled');
    await expect(alert).toContainText('MCM Recorder is still enabled');
    // Entries remain usable while the warning is visible.
    await press(page, 'KeyS');
    await expect(chosen(page)).toHaveText('New');
    // Dismissing hides the notice cleanly.
    await alert.getByRole('button', { name: 'Dismiss' }).click();
    await expect(alert).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('mod overlays: End or the Mod overlays hint sends yield, hides the plates, and show restores the menu', async ({ page }) => {
    const stage = await open(page);
    await expect(page.locator('.foot .hints .label').filter({ hasText: /^Mod overlays$/ })).toBeVisible();

    await page.keyboard.press('End');
    await expect.poll(() => said(stage)).toEqual(['yield']);

    // Simulate plugin entering yielded state: plates hide and the unobtrusive return pill appears.
    await stage.harness((h) => h.deliver('update', { yielded: true }));
    await expect(page.getByRole('status')).toContainText('Mod overlays active');
    await expect(page.getByRole('listbox', { name: 'Main menu' })).toHaveCount(0);

    // Resuming (show with resumed: true) clears the yielded state and restores the entries.
    const firstShow = (await shows(stage))[0];
    await stage.harness((h, s) => h.deliver('show', s), { ...firstShow, open: firstShow.open + 1, state: { ...firstShow.state, resumed: true, yielded: false } });
    await expect(page.getByRole('status')).toHaveCount(0);
    await expect(page.getByRole('listbox', { name: 'Main menu' })).toBeVisible();

    // Clicking the Mod overlays hint also sends yield.
    await page.locator('.foot .hint').filter({ hasText: 'Mod overlays' }).click();
    await expect.poll(() => said(stage)).toEqual(['yield', 'yield']);
    expect(stage.errors).toEqual([]);
  });
});
