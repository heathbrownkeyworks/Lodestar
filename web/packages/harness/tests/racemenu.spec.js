// The character menu (RaceMenu's, drawn by Lodestar) on its stand-in: every tab and control the film has, what
// a key or a click on a control tells the game, the pickers, the page's own history, the race, and Finish.
// Presets and Sculpt have their own files.
import { expect, test } from '@playwright/test';
import { readFileSync } from 'node:fs';
import { openStage, said } from './stage.js';

const fixture = async (page, scenario) => {
  const shown = await page.evaluate(() => window.__harness.received('show'));
  return JSON.parse(shown[0]).state;
};
const groups = (page) => page.locator('.topnav .group');
const subtabs = (page) => page.getByRole('tab');
const openGroup = (page, name) => groups(page).filter({ hasText: new RegExp(`^\\s*${name}\\s*$`, 'i') }).click();
const openSubtab = (page, name) => subtabs(page).filter({ hasText: new RegExp(`^\\s*${name}\\s*$`, 'i') }).first().click();
const sent = async (stage) => (await said(stage)).filter((text) => !text.startsWith('frame|'));
// What a control or a picker said, without the camera's moves: a face tab brings the camera to the face.
const edits = async (stage) => (await sent(stage)).filter((text) => !text.startsWith('zoom|'));

test.describe('racemenu', () => {
  test('the top nav groups every tab of the model, in order, then Presets and Sculpt', async ({ page }) => {
    await openStage(page, 'racemenu', 'typical');
    const model = await fixture(page);
    const groupLabels = (await groups(page).allTextContents()).map((text) => text.trim().toUpperCase());
    expect(groupLabels).toEqual(['CHARACTER', 'COLOR AND PAINT', 'ADDED BY MODS', 'WORKSHOP']);

    // All is every control, mod sliders that are only in a mod's tab too.
    await expect(subtabs(page).first()).toHaveAttribute('data-count', String(model.controls.length));

    const seen = [];
    for (const g of groupLabels) {
      await openGroup(page, g);
      const labels = (await subtabs(page).locator('.label').allTextContents()).map((text) => text.trim().toUpperCase());
      seen.push(...labels);
    }
    const expected = [...model.tabs.map((tab) => tab.label.toUpperCase()), 'PRESETS', 'SCULPT'];
    expect(new Set(seen)).toEqual(new Set(expected));
    expect(seen).toHaveLength(expected.length);

    // Shift+PageDown jumps straight to the next group; PageDown steps across sub-tabs & group boundaries.
    await openGroup(page, 'CHARACTER');
    await openSubtab(page, 'ALL');
    await page.keyboard.press('Shift+PageDown');
    await expect(groups(page).filter({ hasText: /COLOR AND PAINT/i })).toHaveAttribute('aria-pressed', 'true');
    await page.keyboard.press('Shift+PageUp');
    await expect(groups(page).filter({ hasText: /CHARACTER/i })).toHaveAttribute('aria-pressed', 'true');
    await openSubtab(page, 'EXPRESSIONS');
    await page.keyboard.press('PageDown');
    await expect(groups(page).filter({ hasText: /COLOR AND PAINT/i })).toHaveAttribute('aria-pressed', 'true');
  });

  test('tells the plugin how much of the screen is free for the character', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    const frames = (await said(stage)).filter((text) => text.startsWith('frame|'));
    expect(frames.length).toBeGreaterThan(0);
    const [, left, right] = frames.at(-1).split('|').map(Number);
    expect(left).toBeGreaterThan(0.3);
    expect(left).toBeLessThan(0.6);
    expect(right).toBe(1);
  });

  test('a step on a control is sent as final, and undo, redo and "as it was" send it back', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    // All starts on Sex; the next row is the head presets (id 0, at 0).
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('Control+KeyZ');
    await page.keyboard.press('Control+KeyY');
    await page.keyboard.press('KeyR');
    expect(await sent(stage)).toEqual(['set|0|1|1', 'set|0|2|1', 'set|0|1|1', 'set|0|2|1', 'set|0|0|1']);
    await expect(page.getByRole('button', { name: /Undo/ })).toBeEnabled();
  });

  test('accept on Sex switches it', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await page.keyboard.press('KeyE');
    expect(await sent(stage)).toEqual(['set|-1|1|1']);
    await expect(page.getByRole('radio', { name: 'Female' })).toHaveAttribute('aria-checked', 'true');
  });

  test('PageDown goes to the next tab; on Race accept becomes the race, and the sliders come again', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await page.keyboard.press('PageDown');
    await expect(page.getByRole('heading', { name: 'RACE' })).toBeVisible();
    await expect(page.getByRole('heading', { name: 'Nord' })).toBeVisible(); // the card opens on the player's race
    await page.keyboard.press('KeyS'); // Orc
    await expect(page.getByRole('heading', { name: 'Orc' })).toBeVisible();
    await page.keyboard.press('KeyE');
    const model = await fixture(page);
    const orc = model.races.find((race) => race.name === 'Orc');
    expect(await sent(stage)).toEqual([`race|${orc.id}`]);
    await expect(page.getByText('The race changes')).toBeVisible();
    await expect(page.getByText('The race changes')).toBeHidden({ timeout: 4000 });
    await expect(page.locator('.plate .what')).toHaveText(/ORC/i);
  });

  test('the camera follows the tab: the face tabs bring it to the face, the others take it back, Sculpt keeps its own', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    const zooms = async () => (await sent(stage)).filter((text) => text.startsWith('zoom|'));
    expect(await zooms(), 'All, as it opens: the body').toEqual([]);
    await openSubtab(page, 'head');
    expect(await zooms()).toEqual(['zoom|1']);
    for (const name of ['face', 'eyes', 'brow', 'mouth', 'hair']) await openSubtab(page, name);
    expect(await zooms(), 'already at the face: nothing more').toEqual(['zoom|1']);
    await openGroup(page, 'Workshop'); // activates Presets (body view) first
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0']);
    await openSubtab(page, 'sculpt'); // Sculpt brings the camera to the face
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0', 'zoom|1']);
    await openGroup(page, 'Character'); // returns to remembered Hair (already at face)
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0', 'zoom|1']);
    await openSubtab(page, 'body');
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0', 'zoom|1', 'zoom|0']);
    await openGroup(page, 'Color and paint'); // colors is in FACE_TABS
    await openSubtab(page, 'colors');
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0', 'zoom|1', 'zoom|0', 'zoom|1']);
    await openGroup(page, 'Character');
    await openSubtab(page, 'all');
    expect(await zooms()).toEqual(['zoom|1', 'zoom|0', 'zoom|1', 'zoom|0', 'zoom|1', 'zoom|0']);
  });

  test('a head part opens its list, asked of the game, and a pick wears it', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await openSubtab(page, 'hair');
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Choose a part')).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    const said1 = await edits(stage);
    expect(said1[0]).toMatch(/^parts\|\d+$/);
    const id = said1[0].split('|')[1];
    expect(said1[1]).toMatch(new RegExp(`^set\\|${id}\\|\\d+\\|1$`));
    await page.keyboard.press('Escape');
    await expect(page.getByText('Choose a part')).toBeHidden();
  });

  test("a part list narrows to one mod, and the row then steps through that mod's parts alone", async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    const model = await fixture(page);
    await openSubtab(page, 'hair');
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Choose a part')).toBeVisible();
    await page.keyboard.press('KeyR');
    await expect(page.getByText('Show the parts of')).toBeVisible();
    await page.getByRole('option', { name: /KS Hairdo's\.esp/ }).click();
    await expect(page.getByRole('button', { name: "KS Hairdo's.esp", exact: true })).toBeVisible();
    for (const sub of await page.locator('.picker .rows [role=option]').allTextContents()) expect(sub).toContain("KS Hairdo's.esp");
    await page.keyboard.press('Escape');
    await expect(page.getByText('Choose a part')).toBeHidden();
    // Worn now is a part of another mod (Apachii's), above every KS part: two steps down.
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    const said1 = await edits(stage);
    const id = said1[0].split('|')[1];
    const parts = JSON.parse(readFileSync(new URL('../fixtures/racemenu.json', import.meta.url), 'utf8')).scenarios.typical.data.parts[id];
    const steps = said1.filter((text) => text.startsWith(`set|${id}|`)).map((text) => Number(text.split('|')[2]));
    expect(steps.length).toBe(2);
    for (const value of steps) expect(parts[value].plugin).toBe("KS Hairdo's.esp");
    expect(steps[1]).toBeLessThan(steps[0]);
    void model;
  });

  test("a tint's color is the player's own: a step on it sends the color and hex copy/paste works", async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await openGroup(page, 'Color and paint');
    await openSubtab(page, 'colors');
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Preset color')).toBeVisible();
    await page.keyboard.press('KeyD'); // the hue, one step
    const said1 = await sent(stage);
    expect(said1.at(-1)).toMatch(/^color\|\d+\|#[0-9A-F]{8}\|1$/);

    const hexInput = page.getByRole('textbox', { name: 'Hex color' });
    await hexInput.fill('#FF336699');
    await hexInput.press('Enter');
    const said2 = await sent(stage);
    expect(said2.at(-1)).toMatch(/^color\|\d+\|#FF336699\|1$/);
    await page.getByRole('button', { name: 'Copy' }).click();
    await expect(page.getByRole('button', { name: 'Copied' })).toBeVisible();
    const said3 = await sent(stage);
    expect(said3.at(-1)).toBe('copy|#FF336699');
  });

  test('a paint layer asks for its catalog and takes a texture from it', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await openGroup(page, 'Color and paint');
    await openSubtab(page, 'makeup');
    await page.keyboard.press('KeyS'); // layer 2
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Paint layer')).toBeVisible();
    await expect(page.getByText('Beauty Mark 01').first()).toBeVisible();
    // The layer's own texture, which the catalog lacks, stands first, then None, then the catalog.
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    const said1 = await edits(stage);
    expect(said1[0]).toBe('catalog|warpaint');
    expect(said1[1]).toBe('texture|warpaint:1|0|1');
  });

  test('typing narrows the tab', async ({ page }) => {
    await openStage(page, 'racemenu', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('nose');
    const labels = await page.locator('.control .label').allTextContents();
    expect(labels.length).toBeGreaterThan(0);
    for (const label of labels) expect(label.toLowerCase()).toContain('nose');
  });

  test('a drag over the free part of the screen turns the character', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await page.mouse.move(1500, 500);
    await page.mouse.down({ button: 'right' });
    await page.mouse.move(1560, 500, { steps: 6 });
    await page.mouse.up({ button: 'right' });
    const turns = (await sent(stage)).filter((text) => text.startsWith('turn|'));
    expect(turns.length).toBeGreaterThan(0);
    expect(turns.reduce((sum, text) => sum + Number(text.split('|')[1]), 0)).toBeGreaterThan(20);
  });

  test('Finish asks for a name, and sends it', async ({ page }) => {
    const stage = await openStage(page, 'racemenu', 'typical');
    await page.keyboard.press('KeyF');
    const name = page.getByRole('textbox', { name: 'Name' });
    await expect(name).toBeFocused();
    await name.fill('');
    await page.keyboard.press('Enter');
    await expect(page.getByText('A name is needed')).toBeVisible();
    await name.fill('Ysolda');
    await page.keyboard.press('Enter');
    expect(await sent(stage)).toEqual(['finish|Ysolda']);
  });

  test('empty: says the mods are still adding sliders, until they have', async ({ page }) => {
    await openStage(page, 'racemenu', 'empty');
    await expect(page.getByText('Mods are still adding their sliders')).toBeVisible();
    await expect(page.getByText('Mods are still adding their sliders')).toBeHidden({ timeout: 4000 });
    await openGroup(page, 'Added by mods');
    await expect(subtabs(page).filter({ hasText: /himbo/i })).toHaveCount(1);
  });

  test('limited: no race tab', async ({ page }) => {
    await openStage(page, 'racemenu', 'limited');
    await expect(subtabs(page).filter({ hasText: /^\s*race\s*$/i })).toHaveCount(0);
  });
});
