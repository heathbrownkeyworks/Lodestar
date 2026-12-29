// The Dragonborn's Bestiary on its stand-in: what the plugin makes of the DLL's calls and the creatures' files, and
// what the page does with it: the entry it opens on, the variants, the categories, the filter, the pictures it asks
// for, the unread entries of version 1.6, and the way it closes through the Bestiary.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const shown = async (stage) => JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state;
// The book comes in an update just after the show, once the DLL's calls on the movie have been caught.
async function bookOf(stage) {
  await expect.poll(() => stage.harness((h) => h.received('update').some((text) => text.includes('"book"')))).toBe(true);
  return JSON.parse((await stage.harness((h) => h.received('update'))).find((text) => text.includes('"book"'))).book;
}
const chosenRow = (page) => page.locator('[role="option"][aria-selected="true"]');
const heading = (page) => page.locator('.page h2');
const variantOf = (state, id) => state.creatures.flatMap((c) => c.variants).find((v) => v.id === id);

test.describe('bestiary', () => {
  test('the plugin reads the files as the Bestiary does, and sends categories in their file’s order', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'stress');
    // The page comes up before the DLL has handed the movie the creatures: shown with nothing.
    expect(await shown(stage)).toEqual({});
    const state = await bookOf(stage);
    expect(state.categories.slice(0, 3).map((c) => c.id)).toEqual(['animals', 'aquatic', 'automatons']);
    expect(state.hotkey).toBe('KeyK');
    expect(state.marks).toBe(true);
    // Files with a comma before a closing bracket read, as Flash reads them; a file broken past that is not there.
    expect(variantOf(state, 'AHZIDAL').resist).not.toBeNull();
    expect(variantOf(state, 'HOLGEIR').resist).toBeNull();
    // A creature's own variant comes first.
    const priest = state.creatures.find((c) => c.id === 'dragon priest');
    expect(priest.variants[0].id).toBe('DRAGON PRIEST');
    expect(stage.errors).toEqual([]);
  });

  test('opens on the entry the Bestiary kept, and asks for its picture', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'typical');
    await expect(chosenRow(page)).toContainText('Bear');
    await expect(heading(page)).toHaveText('Cave Bear');
    await expect(page.getByText('Beasts · Bear')).toBeVisible();
    expect(await said(stage)).toContain('picture|beasts/bear/cave bear');
    await expect(page.locator('.figure img')).toHaveAttribute('src', /cave%20bear\.png$/);
    // Version 1.5 keeps no unread entries: nothing is marked read.
    expect((await said(stage)).filter((text) => text.startsWith('read|'))).toEqual([]);
  });

  test('Q and R, and the pad’s shoulders, step through the variants', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'typical');
    await page.keyboard.press('KeyR');
    await expect(heading(page)).toHaveText('Snow Bear');
    await page.keyboard.press('KeyR');
    await expect(heading(page)).toHaveText('Bear');
    await page.keyboard.press('KeyQ');
    await expect(heading(page)).toHaveText('Snow Bear');
    await stage.harness((h) => h.input.tap('leftShoulder'));
    await expect(heading(page)).toHaveText('Cave Bear');
  });

  test('closes through the Bestiary with the entry to open on next time, by Escape, Tab, its own key and the pad', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'KeyK', 'pad:east']) {
      const stage = await openStage(page, 'bestiary', 'typical');
      if (how === 'Tab') await page.keyboard.press('KeyR'); // on to the snow bear first
      if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      const closing = (await said(stage)).filter((text) => text.startsWith('close|'));
      expect(closing, how).toEqual([how === 'Tab' ? 'close|BEASTS,BEAR,BEAR,2' : 'close|BEASTS,BEAR,BEAR,1']);
      expect(await isUp(stage), how).toBe(false);
      // Version 1.5 has no CloseMenu: the menu is hidden as its DLL hides it.
      expect((await notes(stage)).some((note) => note.startsWith('no CloseMenu (version 1.5)')), how).toBe(true);
    }
  });

  test('version 1.5 keeps no entry when Lodestar closes it: the page opens on the one it was closed on', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'typical');
    await page.keyboard.press('KeyR');
    await expect(heading(page)).toHaveText('Snow Bear');
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.open());
    await expect(heading(page)).toHaveText('Snow Bear');
  });

  test('a close that does not take the menu away can be tried again a second later, and not before', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'new');
    await expect(heading(page)).toBeVisible();
    await stage.harness((h) => h.event('closeLost'));
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Escape');
    expect((await said(stage)).filter((text) => text.startsWith('close|'))).toHaveLength(1);
    await page.waitForTimeout(1100);
    await page.keyboard.press('Escape');
    expect((await said(stage)).filter((text) => text.startsWith('close|'))).toHaveLength(2);
    expect(await isUp(stage)).toBe(false);
    expect(await notes(stage)).toEqual(expect.arrayContaining([expect.stringMatching(/^the Bestiary's CloseMenu/)]));
  });

  test('up and down move through the creatures over the headings; left and right jump by category', async ({ page }) => {
    await openStage(page, 'bestiary', 'typical');
    await page.keyboard.press('KeyD');
    const next = await chosenRow(page).innerText();
    await expect(page.locator('.page .kicker')).not.toContainText('Beasts');
    await page.keyboard.press('KeyA');
    await expect(page.locator('.page .kicker')).toContainText('Beasts');
    await page.keyboard.press('KeyW');
    await expect(chosenRow(page)).not.toHaveText(next);
    // Above the bear, over the Beasts heading, is the last automaton.
    await expect(page.locator('.page .kicker')).toContainText('Automatons');
  });

  test('typing filters the creatures by their names and their variants’ names', async ({ page }) => {
    await openStage(page, 'bestiary', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('snow');
    const names = await page.locator('[role="option"] .label').allInnerTexts();
    expect(names).toEqual(expect.arrayContaining(['Bear', 'Sabre Cat']));
    expect(names).not.toContain('Wolf');
    // The chosen creature is still shown while it matches.
    await expect(heading(page)).toHaveText('Cave Bear');
    await page.keyboard.press('Escape');
    expect((await page.locator('[role="option"] .label').allInnerTexts())).toContain('Wolf');
  });

  test('version 1.6: an unread variant is marked read once, when it is shown', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'new');
    const state = await bookOf(stage);
    expect(variantOf(state, 'TROLL').unread).toBe(true);
    await expect(page.getByText('6 new')).toBeVisible();
    await page.keyboard.press('Space');
    await page.keyboard.type('troll');
    await page.keyboard.press('Enter');
    await expect(heading(page)).toHaveText('Troll');
    await page.keyboard.press('KeyR');
    await expect(heading(page)).toHaveText('Frost Troll');
    await page.keyboard.press('KeyR');
    await expect(heading(page)).toHaveText('Troll');
    const reads = (await said(stage)).filter((text) => text.startsWith('read|'));
    expect(reads).toEqual(['read|TROLL', 'read|FROST TROLL']);
    expect(await notes(stage)).toContain('MarkEntryRead ("TROLL") on the movie\'s delegate');
  });

  test('a creature with many variants counts them instead of drawing a pip for each', async ({ page }) => {
    await openStage(page, 'bestiary', 'stress');
    await expect(heading(page)).toHaveText('Dragon Priest');
    await expect(page.getByText('1 of 22')).toBeVisible();
  });

  test('nothing unlocked: says so, and still closes', async ({ page }) => {
    const stage = await openStage(page, 'bestiary', 'empty');
    await expect(page.getByText('No creature recorded yet.')).toBeVisible();
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['close|']);
  });
});
