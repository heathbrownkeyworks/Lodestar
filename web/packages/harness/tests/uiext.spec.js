// UIExtensions' three menus on their stand-in: the list (its tree, its filter, the place it remembers), the text
// entry and the wheel; what the page answers with, and the mod events the plugin sends for it.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const shown = async (stage) => JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state;
const chosenRow = (page) => page.locator('[role="option"][aria-selected="true"]');
const rowTexts = (page) => page.locator('.rows [role="option"] .label').allInnerTexts();

test.describe('uiext list', () => {
  test('is shown every entry the mod sent, and answers with the chosen one’s place', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'typical');
    const state = await shown(stage);
    expect(state).toMatchObject({ kind: 'list', serial: 1, sort: false });
    expect(state.entries).toHaveLength(24);
    expect(state.entries[0]).toEqual({ id: 0, parent: -1, callback: -1, text: ' Clear' });
    await expect(page.getByRole('heading', { name: 'Choose one' })).toBeVisible();
    // The space the mod put before each weather is not drawn.
    await expect(chosenRow(page)).toHaveText('Clear');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['list|1|2']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['UIListMenu_SelectItemText (" Clear Variant 2", -1)', 'UIListMenu_SelectItem ("2", -1)', 'UIListMenu_CloseMenu']));
    expect(await isUp(stage)).toBe(false);
  });

  test('Escape, Tab and the pad’s B back out from the top; the host never ends the menu', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'pad:east']) {
      const stage = await openStage(page, 'uiext', 'typical');
      expect(await stage.harness((h) => h.sent('__escapecapture'))).toContain('1');
      if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['list|1|-1']);
      expect(await notes(stage)).toContain('UIListMenu_SelectItem ("-1", -1)');
      expect((await notes(stage)).filter((note) => note.includes('in the host'))).toEqual([]);
    }
  });

  test('the pad: the d-pad moves and A chooses', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'typical');
    await stage.harness((h) => {
      h.input.tap('dpadDown');
      h.input.tap('dpadDown');
      h.input.tap('dpadDown');
      h.input.tap('dpadUp');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['list|1|2']);
  });

  test('The New Gentleman’s $ keys come translated, and are ordinary entries', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'tng');
    expect(await rowTexts(page)).toEqual(['Choose a size for', 'Ulfric Stormcloak', 'Use a random size', 'Use the default size', 'Extra Small', 'Small', 'Average', 'Large', 'Extra Large']);
    await page.getByRole('option', { name: 'Average' }).click();
    expect(await said(stage)).toEqual(['list|1|6']);
  });

  test('filter as you type: the rows narrow at once, the letters light, and Escape clears before it backs out', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('fog');
    expect(await rowTexts(page)).toEqual(['Fog', 'Fog Variant 1', 'Fog Variant 2', 'Sovngarde Fog']);
    await expect(page.locator('.rows .lit').first()).toHaveText('Fog');
    await expect(page.locator('.rows .lit').last()).toHaveText('Fog');
    await expect(page.getByText('4 of 24')).toBeVisible();
    // E is a letter while typing; Enter ends the typing and the keys are the menu's again.
    await page.keyboard.press('Enter');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['list|1|9']);

    const again = await openStage(page, 'uiext', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('storm');
    await page.keyboard.press('Escape');
    expect((await rowTexts(page))[0]).toBe('Clear');
    await expect(page.getByText(/of 24/)).toHaveCount(0);
    expect(await said(again)).toEqual([]);
    await page.keyboard.press('Escape');
    expect(await said(again)).toEqual(['list|1|-1']);
  });

  test('a filter that matches nothing says so', async ({ page }) => {
    await openStage(page, 'uiext', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('qqq');
    await expect(page.getByText('Nothing here is called that.')).toBeVisible();
  });

  test('a tree: an entry with children opens them in its place, and back goes up a level', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'tree');
    expect(await rowTexts(page)).toEqual(['Skyrim.esm', 'Dawnguard.esm', 'Dragonborn.esm', 'CS_Visions.esp']);
    await page.keyboard.press('KeyE');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm' })).toBeVisible();
    expect(await rowTexts(page)).toEqual(['Weapons', 'Armor', 'Potions', 'Books']);
    // Right opens, as accept does.
    await page.keyboard.press('KeyD');
    await expect(page.getByRole('heading', { name: 'Weapons' })).toBeVisible();
    await expect(page.getByText('Choose one  ›  Skyrim.esm')).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await expect(chosenRow(page)).toHaveText('Daedric Dagger');
    // Back up a level lands on the entry that was opened; left does the same.
    await page.keyboard.press('Escape');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm' })).toBeVisible();
    await expect(chosenRow(page)).toContainText('Weapons');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    await expect(page.getByRole('heading', { name: 'Armor' })).toBeVisible();
    await page.keyboard.press('KeyA');
    await expect(chosenRow(page)).toContainText('Armor');
    expect(await said(stage)).toEqual([]);

    // Weapons again: the row it was left on is found as it was.
    await page.keyboard.press('KeyW');
    await page.keyboard.press('KeyE');
    await expect(chosenRow(page)).toHaveText('Daedric Dagger');
    await page.keyboard.press('KeyE');
    const state = await shown(stage);
    const dagger = state.entries.findIndex((entry) => entry.text === 'Daedric Dagger');
    expect(await said(stage)).toEqual([`list|1|${dagger}`]);
    expect(await notes(stage)).toContain(`UIListMenu_SelectItem ("${state.entries[dagger].id}", -1)`);
  });

  test('a sorted list is in the order of its text, and still answers with the place in entries', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'long-sorted');
    const state = await shown(stage);
    const texts = state.entries.map((entry) => entry.text.trim());
    const sorted = [...texts].sort((a, b) => (a.toLowerCase() < b.toLowerCase() ? -1 : a.toLowerCase() > b.toLowerCase() ? 1 : 0));
    await expect(chosenRow(page)).toHaveText(sorted[0]);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual([`list|1|${texts.indexOf(sorted[0])}`]);

    await openStage(page, 'uiext', 'long');
    await expect(chosenRow(page)).toHaveText(texts[0]);
  });

  test('a long list keeps the chosen row in view, and its place is remembered when the mod opens it again', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'long');
    for (let i = 0; i < 30; i += 1) await page.keyboard.press('KeyS');
    await expect(chosenRow(page)).toBeInViewport();
    const row = await chosenRow(page).innerText();
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['list|1|-1']);
    await page.keyboard.press('F4');
    await expect(chosenRow(page)).toHaveText(row);
    await expect(chosenRow(page)).toBeInViewport();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['list|1|-1', 'list|2|30']);
  });

  test('Poser Hotkeys’ own entries lead on: next page, then search, then the results', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'poser');
    // Up from the first row goes round to the last: Back, then Search, then Next page.
    for (const key of ['KeyW', 'KeyW', 'KeyW']) await page.keyboard.press(key);
    await expect(chosenRow(page)).toHaveText('Next page >>');
    await page.keyboard.press('KeyE');
    await expect(page.getByRole('option', { name: 'Thinking (PWR:40)' })).toBeVisible();
    for (const key of ['KeyW', 'KeyW']) await page.keyboard.press(key);
    await expect(chosenRow(page)).toHaveText('Search for a face...');
    await page.keyboard.press('KeyE');
    await expect(page.getByRole('textbox')).toBeVisible();
    await page.keyboard.type('smile');
    await page.keyboard.press('Enter');
    await expect(page.getByRole('option', { name: /Shy Smile/ })).toBeVisible();
    expect(await said(stage)).toEqual(['list|1|13', 'list|2|12', 'text|3|1|smile']);
    expect(await notes(stage)).toContain('UITextEntryMenu_TextChanged ("smile")');
  });

  test('more entries while it is up: the open level and the chosen entry stay', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'tree');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await expect(chosenRow(page)).toContainText('Dragonborn.esm');
    await stage.harness((h) => h.event('more'));
    expect(await rowTexts(page)).toEqual(['Skyrim.esm', 'Dawnguard.esm', 'Dragonborn.esm', 'CS_Visions.esp', 'Update.esm']);
    await expect(chosenRow(page)).toContainText('Dragonborn.esm');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    const state = JSON.parse((await stage.harness((h) => h.received('update'))).at(-1));
    expect(await said(stage)).toEqual([`list|2|${state.entries.findIndex((entry) => entry.text === 'Dwemer Cog')}`]);
  });

  test('the mod closes the menu itself: the page goes and nothing is answered', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'typical');
    await stage.harness((h) => h.event('modCloses'));
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual([]);
  });

  test('empty: no entry to choose, and Escape backs out', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'empty');
    expect((await shown(stage)).entries).toEqual([]);
    await expect(page.getByText('Nothing to choose.')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['list|1|-1']);
  });

  test('no menu waits: the page draws nothing', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'none');
    expect(await shown(stage)).toEqual({ serial: 1 });
    await expect(page.getByRole('dialog')).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual([]);
  });

  test('stress: markup and tokens as written, the whole of a long text, and a tree three deep', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'stress');
    await expect(chosenRow(page)).toHaveText("<font color='#ff0000' size='28'>Red text</font> written as markup");
    await expect(page.locator('.dialog font')).toHaveCount(0);
    await expect(page.getByRole('option', { name: '$Untranslated_Key_That_The_Game_Does_Not_Know' })).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await expect(page.locator('.whole')).toHaveText(/as the Nords tell it$/);
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['list|1|8']);
  });

  test('stress: the plate and the chosen row stay on the screen at every size', async ({ page }) => {
    for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }]) {
      await page.setViewportSize(size);
      await openStage(page, 'uiext', 'stress');
      for (let i = 0; i < 39; i += 1) await page.keyboard.press('KeyS');
      await expect(chosenRow(page)).toBeInViewport();
      const plate = await page.locator('.dialog').boundingBox();
      expect(plate.y).toBeGreaterThanOrEqual(0);
      expect(plate.y + plate.height).toBeLessThanOrEqual(size.height);
    }
  });
});

test.describe('uiext text entry', () => {
  test('Accept needs some text; Enter accepts with it', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'text');
    expect(await shown(stage)).toEqual({ kind: 'text', text: '', serial: 1 });
    await expect(page.getByRole('button', { name: 'Accept', exact: true })).toBeDisabled();
    await page.keyboard.press('Enter');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.type('Nord | Athletic');
    await expect(page.getByRole('button', { name: 'Accept', exact: true })).toBeEnabled();
    await page.keyboard.press('Enter');
    expect(await said(stage)).toEqual(['text|1|1|Nord | Athletic']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['UITextEntryMenu_TextChanged ("Nord | Athletic")', 'UITextEntryMenu_CloseMenu']));
  });

  test('Escape, Tab, the Cancel button and the pad’s B cancel', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'click', 'pad:east']) {
      const stage = await openStage(page, 'uiext', 'search');
      if (how === 'click') await page.getByRole('button', { name: 'Cancel', exact: true }).click();
      else if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['text|1|0|']);
      expect(await notes(stage)).toContain('UITextEntryMenu_TextChanged ("")');
    }
  });

  test('the start text is in the field, selected: typing replaces it, and the menu keys type', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'search');
    await expect(page.getByRole('textbox')).toHaveValue('Daedric');
    await page.keyboard.type('Ebony WASD');
    await expect(page.getByRole('textbox')).toHaveValue('Ebony WASD');
    await page.getByRole('button', { name: 'Accept', exact: true }).click();
    expect(await said(stage)).toEqual(['text|1|1|Ebony WASD']);
  });

  test('the mod sets the text again while it is up: the field takes it', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'text');
    await stage.harness((h) => h.event('more'));
    await expect(page.getByRole('textbox')).toHaveValue('Visions Athletic');
    await page.keyboard.press('Enter');
    expect(await said(stage)).toEqual(['text|2|1|Visions Athletic']);
  });

  test('stress: a long start text with markup is the field’s, as written', async ({ page }) => {
    await openStage(page, 'uiext', 'stress-text');
    await expect(page.getByRole('textbox')).toHaveValue(/^<font color='#ff0000'>Visions<\/font> Athletic/);
  });
});

test.describe('uiext wheel', () => {
  test('is shown the eight places; the highlight starts on the first enabled place from the mod’s', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel');
    const state = await shown(stage);
    expect(state.options).toHaveLength(8);
    // "Pet " lost its last space, as the movie took it off.
    expect(state.options[3]).toEqual({ text: 'Pet', label: 'Pet', icon: '', iconColor: 0xffffff, textColor: 0xffffff, enabled: true });
    expect(state.options[0]).toMatchObject({ text: 'Follow', enabled: false, textColor: 5855577 });
    expect(state.selected).toBe(0);
    await expect(chosenRow(page)).toHaveAttribute('aria-label', 'Wait');
    await expect(page.locator('.hub .title')).toHaveText('Wait');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['wheel|1|1']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['UIWheelMenu_CloseMenu', 'UIWheelMenu_ChooseOption (1)']));
  });

  test('up and down go along an arc, left and right across; each move is told, and disabled places are passed by', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel');
    // From Wait (1): down to Trade (2), right to Send Home (6), up to Stats (5); up again finds Feed (4) disabled
    // and stays; left crosses to Wait (1); up finds Follow (0) disabled and stays.
    for (const key of ['KeyS', 'KeyD', 'KeyW', 'KeyW', 'KeyA', 'KeyW']) await page.keyboard.press(key);
    expect(await said(stage)).toEqual(['wheelfocus|1|2', 'wheelfocus|1|6', 'wheelfocus|1|5', 'wheelfocus|1|1']);
    expect(await notes(stage)).toContain('UIWheelMenu_SetOption (6)');
    // Down to the foot of the left arc, and right to the foot of the right.
    for (const key of ['KeyS', 'KeyS', 'KeyS', 'KeyD']) await page.keyboard.press(key);
    await page.keyboard.press('KeyE');
    expect((await said(stage)).slice(-2)).toEqual(['wheelfocus|1|7', 'wheel|1|7']);
  });

  test('the pad: a stick pushed on a diagonal moves a step each way', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel-commands');
    await stage.harness((h) => {
      h.input.tap('dpadDown');
      h.input.tap('dpadRight');
      h.input.tap('south');
    });
    // Down from Follow (0) to Wait (1); right finds nothing enabled on the right arc and stays.
    expect(await said(stage)).toEqual(['wheelfocus|1|1', 'wheel|1|1']);
  });

  test('Escape, Tab and B back out', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'pad:east']) {
      const stage = await openStage(page, 'uiext', 'wheel');
      if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['wheel|1|-1']);
      expect(await notes(stage)).toContain('UIWheelMenu_ChooseOption (-1)');
    }
  });

  test('the mouse points at a place and a click chooses it; a disabled place takes neither', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel');
    // Feed cannot be chosen now.
    await page.locator('.socket').nth(4).hover({ force: true });
    await page.locator('.socket').nth(4).click({ force: true });
    await expect(page.locator('.hub .title')).toHaveText('Wait');
    expect(await said(stage)).toEqual([]);
    const name = page.locator('.name', { hasText: 'Send Home' });
    await name.hover();
    await expect(page.locator('.hub .title')).toHaveText('Send Home');
    await name.click();
    expect(await said(stage)).toEqual(['wheelfocus|1|6', 'wheel|1|6']);
  });

  test('the mouse over the ring itself points at the slice it is in', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel');
    const ring = await page.locator('.ring').boundingBox();
    const middle = { x: ring.x + ring.width / 2, y: ring.y + ring.height / 2 };
    // Between the hub and the rim, a little below the right: Send Home's slice (107 degrees).
    const r = ring.width * (230 / 700);
    const turn = (100 * Math.PI) / 180;
    await page.mouse.move(middle.x + Math.sin(turn) * r, middle.y - Math.cos(turn) * r);
    await expect(page.locator('.hub .title')).toHaveText('Send Home');
    expect(await said(stage)).toEqual(['wheelfocus|1|6']);
  });

  test('a form: the actor’s name and bars, or the group with each of its actors', async ({ page }) => {
    let stage = await openStage(page, 'uiext', 'wheel-actor');
    expect((await shown(stage)).form).toEqual({ name: 'Lydia', actors: [{ name: 'Lydia', health: 0.82, magicka: 0.35, stamina: 0.64 }] });
    await expect(page.getByRole('heading', { name: 'Lydia' })).toBeVisible();
    await expect(page.getByText('82%')).toBeVisible();
    await expect(page.locator('.hub .more')).toHaveText('Lydia waits here until you come back');

    stage = await openStage(page, 'uiext', 'wheel-group');
    const state = await shown(stage);
    expect(state.form.name).toBe('Group');
    expect(state.selected).toBe(-1);
    await expect(page.getByRole('heading', { name: 'Group' })).toBeVisible();
    for (const name of ['Lydia', 'Serana', 'Inigo', 'Meeko']) await expect(page.locator('.form').getByText(name, { exact: true })).toBeVisible();
    // No place asked for: the first enabled one.
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['wheel|1|0']);
  });

  test('more while it is up: a place enabled since can be chosen, and the highlight stays', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'wheel');
    await stage.harness((h) => h.event('more'));
    await expect(page.locator('.hub .title')).toHaveText('Wait');
    await page.keyboard.press('KeyW');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['wheelfocus|2|0', 'wheel|2|0']);
  });

  test('stress: long names and markup stay on the screen at every size, drawn as written', async ({ page }) => {
    for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }]) {
      await page.setViewportSize(size);
      await openStage(page, 'uiext', 'stress-wheel');
      await expect(page.locator('.wheel font')).toHaveCount(0);
      await expect(page.getByText("<font color='#ff0000'>Red</font> written as markup")).toBeVisible();
      for (const box of [...(await page.locator('.name').all()), page.locator('.form')]) {
        const at = await box.boundingBox();
        expect(at.x).toBeGreaterThanOrEqual(0);
        expect(at.x + at.width).toBeLessThanOrEqual(size.width);
        expect(at.y).toBeGreaterThanOrEqual(0);
        expect(at.y + at.height).toBeLessThanOrEqual(size.height);
      }
    }
  });
});
