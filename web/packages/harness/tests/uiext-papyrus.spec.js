// The Papyrus mods' CustomMenu screens on their stand-in (docs/design/13-custom-menus.md): the follower commands, the
// quick item list, the trait pick, the homeowner screens, and UILib's list and text prompt on the UIExtensions pages.
// What each answers with, the mod events the plugin sends for it, and the keys.
import { expect, test } from '@playwright/test';
import { openStage, said as sentOnMenu } from './stage.js';

// What the page answered: its asks for pictures are not answers.
const said = async (stage) => (await sentOnMenu(stage)).filter((text) => !text.startsWith('picture|'));
const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const shown = async (stage) => JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state;
const chosenRow = (page) => page.locator('[role="option"][aria-selected="true"]');
const rowTexts = (page) => page.locator('.rows [role="option"] .label').allInnerTexts();

test.describe('uiext squad (Swiftly Order Squad)', () => {
  test('shows the followers the mod sent, the switched off one dimmed, and four commands', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad');
    const state = await shown(stage);
    expect(state).toEqual({ kind: 'squad', serial: 1, followers: [{ name: 'Lydia', enabled: true }, { name: 'Serana', enabled: false }, { name: 'Inigo', enabled: true }] });
    expect(await rowTexts(page)).toEqual(['Lydia', 'Serana', 'Inigo']);
    for (const name of ['Stop waiting', 'Start waiting', 'Teleport', 'Inventory']) await expect(page.getByRole('button', { name: new RegExp(name) })).toBeVisible();
    await expect(page.getByText('Applies to 2 followers')).toBeVisible();
  });

  test('accept switches a follower, with the follower as the mod event’s sender, and the menu stays', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['squad|1|toggle|0|0', 'squad|1|toggle|1|1']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['QuickFollowerMenu_Toggle ("true to false", 0, sender 100663300)', 'QuickFollowerMenu_Toggle ("false to true", 1, sender 2341234)']));
    expect(await isUp(stage)).toBe(true);
    await expect(page.getByText('Applies to 2 followers')).toBeVisible();
  });

  test('Delete hides a follower, as holding accept for two seconds does; the menu stays', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('Delete');
    expect(await said(stage)).toEqual(['squad|1|hide|1']);
    expect(await notes(stage)).toContain('QuickFollowerMenu_Delete ("follower to remove", 1, sender 2341234)');
    expect(await rowTexts(page)).toEqual(['Lydia', 'Inigo']);
    expect(await isUp(stage)).toBe(true);

    // Held: the first press switches, a repeat two seconds on hides.
    await page.keyboard.down('KeyE');
    await page.waitForTimeout(2100);
    await page.keyboard.down('KeyE');
    await page.keyboard.up('KeyE');
    expect((await said(stage)).slice(1)).toEqual(['squad|1|toggle|1|0', 'squad|1|hide|1']);
    expect(await rowTexts(page)).toEqual(['Lydia']);
  });

  test('a command goes to the followers that are on: the command, then CloseMenuNoChoice, and the menu closes', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad');
    await page.keyboard.press('KeyD'); // to the commands
    await page.keyboard.press('KeyD'); // Start waiting
    await page.keyboard.press('KeyS'); // Inventory
    await page.keyboard.press('KeyA'); // Teleport
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['squad|1|command|Teleport']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['QuickFollowerMenu ("Teleport", 0)', 'QuickFollowerMenu ("CloseMenuNoChoice", 0)', 'CustomMenu closes']));
    expect(await isUp(stage)).toBe(false);
  });

  test('left from the commands comes back to the followers; the pad does the same with the d-pad', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad');
    await stage.harness((h) => {
      h.input.tap('dpadRight');
      h.input.tap('dpadLeft');
      h.input.tap('dpadLeft');
      h.input.tap('dpadDown');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['squad|1|toggle|1|1']);
  });

  test('Escape, Tab and the pad’s B close with only CloseMenuNoChoice', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'pad:east']) {
      const stage = await openStage(page, 'uiext', 'squad');
      expect(await stage.harness((h) => h.sent('__escapecapture'))).toContain('1');
      if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['squad|1|close']);
      expect(await notes(stage)).toContain('QuickFollowerMenu ("CloseMenuNoChoice", 0)');
    }
  });

  test('no follower: the commands still stand, with the keys on them', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad-empty');
    await expect(page.getByText('No followers.')).toBeVisible();
    await expect(page.getByText('Nobody is switched on')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['squad|1|command|StopWaiting']);
  });

  test('stress: a name cut at its comma is two as the movie had it, markup is text, and every name stays on screen', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'squad-stress');
    const state = await shown(stage);
    // "Lydia, the Housecarl of Whiterun,1003" splits at the comma: an id of " the Housecarl of Whiterun", then "1003" is a name.
    expect(state.followers.some((follower) => follower.name === 'Lydia')).toBe(false);
    expect(state.followers.length).toBeGreaterThan(10);
    await expect(page.locator('.people .rows').first()).toBeVisible();
    const box = await page.locator('.dialog').boundingBox();
    const view = page.viewportSize();
    expect(box.x).toBeGreaterThanOrEqual(0);
    expect(box.x + box.width).toBeLessThanOrEqual(view.width);
    expect(box.y + box.height).toBeLessThanOrEqual(view.height);
    for (let i = 0; i < 12; i += 1) await page.keyboard.press('KeyS');
    await expect(chosenRow(page)).toBeInViewport();
  });
});

test.describe('uiext items (Streamlined Fishing)', () => {
  test('is sorted by name, shows what is worn, and answers with the place the mod sent it at, its mod name, local id and sender', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'fishing');
    expect(await rowTexts(page)).toEqual(['Angler’s Rod of the Rift', 'Apprentice Fishing Rod', 'Fishing Rod', 'Master Fishing Rod', 'Telescopic Rod']);
    await expect(page.getByText('Worn')).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['items|1|1']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['QuickItemMenu_SelectItem ("ccBGSSSE001-Fish.esm", 10769, sender 184551442)', 'QuickItemMenu_CloseMenu ("", 0)']));
    expect(await isUp(stage)).toBe(false);
  });

  test('backing out sends CloseMenu alone', async ({ page }) => {
    for (const how of ['Escape', 'Tab']) {
      const stage = await openStage(page, 'uiext', 'fishing');
      await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['items|1|-1']);
      expect((await notes(stage)).filter((note) => note.startsWith('QuickItemMenu'))).toEqual(['QuickItemMenu_CloseMenu ("", 0)']);
    }
  });

  test('every equip state has its word', async ({ page }) => {
    await openStage(page, 'uiext', 'fishing-hands');
    for (const word of ['Left hand', 'Right hand', 'Both hands', 'Worn']) await expect(page.getByText(word, { exact: true })).toBeVisible();
  });

  test('filter narrows the list, and a mod that sent nothing is told so', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'fishing-stress');
    await page.keyboard.press('Space');
    await page.keyboard.type('thousand');
    expect(await rowTexts(page)).toHaveLength(1);
    await page.keyboard.press('Enter');
    await page.keyboard.press('KeyE');
    expect((await said(stage))[0]).toBe('items|1|1');

    await openStage(page, 'uiext', 'fishing-empty');
    await expect(page.getByText('Nothing to choose.')).toBeVisible();
  });

  test('stress: markup is text, equal names are two rows, and the plate stays on screen', async ({ page }) => {
    await openStage(page, 'uiext', 'fishing-stress');
    await expect(page.getByText("<font color='#ff0000'>Red</font> rod written as markup")).toBeVisible();
    const box = await page.locator('.dialog').boundingBox();
    expect(box.y + box.height).toBeLessThanOrEqual(page.viewportSize().height);
  });
});

test.describe('uiext traits (B612, Biggie Traits)', () => {
  test('Confirm waits for the minimum; choosing keeps the order; at the limit the last chosen is dropped', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'traits');
    expect((await shown(stage)).min).toBe(1);
    const confirm = page.getByRole('button', { name: 'Confirm', exact: true });
    await expect(confirm).toBeDisabled();
    await page.keyboard.press('KeyS'); // Adrenaline Rush
    await page.keyboard.press('KeyS'); // Angler
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyW');
    await page.keyboard.press('KeyE'); // 2, 1 in the order chosen
    await expect(page.getByText('2 of 2 chosen, at least 1')).toBeVisible();
    await expect(confirm).toBeEnabled();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE'); // Au Naturel (3): the last chosen (1) goes
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE'); // Confirm
    expect(await said(stage)).toEqual(['traits|1|2,3']);
    expect(await notes(stage)).toContain('b612_TraitsMenu_Close ("2,3", 0)');
    expect(await isUp(stage)).toBe(false);
  });

  test('back does nothing while the minimum is above 0, and answers none when it is not', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'traits');
    await page.keyboard.press('Escape');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(true);

    const free = await openStage(page, 'uiext', 'traits-none');
    await page.keyboard.press('Escape');
    expect(await said(free)).toEqual(['traits|1|']);
    expect(await notes(free)).toContain('b612_TraitsMenu_Close ("", 0)');
  });

  test('the picture of the trait in focus is asked for once, and drawn when it comes', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'traits');
    await page.waitForTimeout(400);
    expect(await stage.harness((h) => h.sent('menu'))).toContain('picture|TraitPics/Traits_AddictAb.dds');
    await expect(page.locator('.picture')).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyW');
    await page.waitForTimeout(300);
    const asked = (await stage.harness((h) => h.sent('menu'))).filter((text) => text.startsWith('picture|'));
    expect(asked).toEqual(['picture|TraitPics/Traits_AddictAb.dds', 'picture|TraitPics/Traits_AdrenalineRushAb.dds']);
  });

  test('a picture that will not load leaves the placeholder, and no trait text is lost', async ({ page }) => {
    await openStage(page, 'uiext', 'traits-stress');
    await page.waitForTimeout(500);
    await expect(page.locator('.picture')).toHaveCount(0);
    await expect(page.locator('h3').first()).toContainText('The Hero Who Walks Out of the Cold');
  });

  test('Random answers within the limits, without a trait twice', async ({ page }) => {
    for (let i = 0; i < 6; i += 1) {
      const stage = await openStage(page, 'uiext', 'traits');
      await page.getByRole('button', { name: 'Random', exact: true }).click();
      const [answer] = await said(stage);
      const picked = answer.split('|')[2].split(',').map(Number);
      expect(picked.length).toBeGreaterThanOrEqual(1);
      expect(picked.length).toBeLessThanOrEqual(2);
      expect(new Set(picked).size).toBe(picked.length);
    }
  });

  test('filter narrows the list; the chosen stay chosen; bold is drawn bold and no other markup runs', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'traits');
    await expect(page.locator('.detail .text b').first()).toHaveText('twice as long');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('Space');
    await page.keyboard.type('drui');
    expect(await rowTexts(page)).toEqual(['Druid']);
    await page.keyboard.press('Enter');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('Escape'); // clears the filter
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['traits|1|0,11']);

    await openStage(page, 'uiext', 'traits-stress');
    await expect(page.locator('.detail .text')).not.toContainText('<font');
    await page.keyboard.press('KeyS');
    await expect(page.locator('.detail .text')).toContainText('<font color=red>odd</font>');
  });

  test('no traits: told so, and Confirm answers none when none is needed', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'traits-empty');
    await expect(page.getByText('No traits.')).toBeVisible();
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['traits|1|']);
  });

  test('stress: the plate stays on the screen at every size, with 60 traits and long texts', async ({ page }) => {
    await openStage(page, 'uiext', 'traits-stress');
    const box = await page.locator('.dialog').boundingBox();
    const view = page.viewportSize();
    expect(box.x).toBeGreaterThanOrEqual(0);
    expect(box.x + box.width).toBeLessThanOrEqual(view.width);
    expect(box.y + box.height).toBeLessThanOrEqual(view.height);
    for (let i = 0; i < 40; i += 1) await page.keyboard.press('KeyS');
    await expect(chosenRow(page)).toBeInViewport();
  });
});

test.describe('uiext homeowner and mortgage (Biggie Traits)', () => {
  test('four houses with their prices; accept moves to the buttons and Visit answers with the house number', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'homeowner');
    const state = await shown(stage);
    expect(state.houses).toHaveLength(4);
    expect(state.houses[0]).toEqual({ title: 'Breezehome, Whiterun', text: expect.stringContaining('Dragonsreach'), price: 5000, weekly: 250 });
    await expect(page.getByText('Breezehome, Whiterun').first()).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE'); // to the buttons, on Purchase
    await page.keyboard.press('KeyA'); // Visit
    expect(await said(stage)).toEqual([]);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['homeowner|1|visit|3']);
    expect(await notes(stage)).toEqual(expect.arrayContaining(['Traits_VisitHouse ("3", 0)', 'CustomMenu closes']));
  });

  test('Purchase is the other button; the menu cannot be backed out of', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'homeowner');
    await page.keyboard.press('Escape');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(true);
    await page.getByRole('button', { name: 'Purchase', exact: true }).click();
    expect(await said(stage)).toEqual(['homeowner|1|purchase|1']);
    expect(await notes(stage)).toContain('Traits_PurchaseHouse ("1", 0)');
  });

  test('stress: the largest prices a game can write stay inside the plate', async ({ page }) => {
    await openStage(page, 'uiext', 'homeowner-stress');
    await expect(page.getByText('2,147,483,647').first()).toBeVisible();
    const box = await page.locator('.dialog').boundingBox();
    expect(box.x + box.width).toBeLessThanOrEqual(page.viewportSize().width);
  });

  test('the mortgage papers: Pay stays and shows the figures the script sends again; Close ends them', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'mortgage');
    await expect(page.getByText('3,500 gold')).toBeVisible();
    await page.keyboard.press('KeyE'); // Pay is first
    expect(await said(stage)).toEqual(['mortgage|1|pay']);
    expect(await notes(stage)).toContain('Traits_MortgagePapersPay ("", 0)');
    expect(await isUp(stage)).toBe(true);
    await expect(page.getByText('3,000 gold')).toBeVisible();
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['mortgage|1|pay', 'mortgage|2|close']);
    expect(await notes(stage)).toContain('Traits_MortgagePapersClose ("", 0)');
    expect(await isUp(stage)).toBe(false);
  });

  test('paid off: no Pay, and back closes', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'mortgage-paid');
    await expect(page.getByRole('button', { name: 'Pay', exact: true })).toHaveCount(0);
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['mortgage|1|close']);
  });

  test('stress: figures as large as an int stay inside the plate', async ({ page }) => {
    await openStage(page, 'uiext', 'mortgage-stress');
    const box = await page.locator('.dialog').boundingBox();
    expect(box.x + box.width).toBeLessThanOrEqual(page.viewportSize().width);
    await expect(page.getByText('2,147,483,647 gold').first()).toBeVisible();
  });
});

test.describe('uiext UILib 1 on the list and text pages', () => {
  test('the list starts on the active entry, marks it and the default, and answers with the place', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'uilib-list');
    const state = await shown(stage);
    expect(state).toMatchObject({ kind: 'list', title: 'Kill move chance', start: 1, default: 0 });
    expect(state.entries).toHaveLength(5);
    await expect(page.getByRole('heading', { name: 'Kill move chance' })).toBeVisible();
    await expect(chosenRow(page)).toContainText('Often (75%)');
    await expect(page.getByText('default', { exact: true })).toBeVisible();
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['list|1|2']);
    expect(await notes(stage)).toContain('UILIB_1_listMenuClose ("", 2)');
  });

  test('backing out answers with the entry that was active, not -1', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'uilib-list');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['list|1|-1']);
    expect(await notes(stage)).toContain('UILIB_1_listMenuClose ("", 1)');

    const none = await openStage(page, 'uiext', 'uilib-nostart');
    await page.keyboard.press('Tab');
    expect(await notes(none)).toContain('UILIB_1_listMenuClose ("", -1)');
  });

  test('empty: no entry; stress: a long list starts far down, the title and long entries stay on the screen', async ({ page }) => {
    await openStage(page, 'uiext', 'uilib-empty');
    await expect(page.getByText('Nothing to choose.')).toBeVisible();

    await openStage(page, 'uiext', 'uilib-stress');
    await expect(chosenRow(page)).toContainText('Option 90');
    await expect(chosenRow(page)).toBeInViewport();
    const box = await page.locator('.dialog').boundingBox();
    expect(box.y + box.height).toBeLessThanOrEqual(page.viewportSize().height);
  });

  test('the text prompt has the mod’s title and its start text, and Accept takes an empty text', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'uilib-text');
    await expect(page.getByRole('heading', { name: 'Name this preset' })).toBeVisible();
    await expect(page.getByRole('textbox')).toHaveValue('My preset');
    await page.keyboard.press('Enter');
    expect(await said(stage)).toEqual(['text|1|1|My preset']);
    expect(await notes(stage)).toContain('UILIB_1_textInputClose ("My preset", 0)');

    const empty = await openStage(page, 'uiext', 'uilib-text-empty');
    await expect(page.getByRole('button', { name: 'Accept', exact: true })).toBeEnabled();
    await page.keyboard.press('Enter');
    expect(await said(empty)).toEqual(['text|1|1|']);
    expect(await notes(empty)).toContain('UILIB_1_textInputClose ("", 0)');
  });

  test('cancelling sends the text typed, with the number 1', async ({ page }) => {
    const stage = await openStage(page, 'uiext', 'uilib-text');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['text|1|0|']);
    expect(await notes(stage)).toContain('UILIB_1_textInputClose ("", 1)');
  });
});
