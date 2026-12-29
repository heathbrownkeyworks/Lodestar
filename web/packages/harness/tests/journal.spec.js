// The Journal on the stage: the three tabs with the keyboard and with the pad, the quests and their tracking,
// the stats, and the system tab's saves, settings, controls, help and ways out, each with what the page says
// to the plugin for it. The keys are the game's defaults: W S A D, E to accept, Tab to cancel.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/journal.json', import.meta.url), 'utf8'));
const stressQuests = fixture.scenarios.stress.data.quests.list;

// The page's messages but 'detail', which it sends once the selection has rested on a save: when is the
// clock's to say.
const steps = async (stage) => (await said(stage)).filter((text) => !text.startsWith('system|detail|'));
// The same, from the system tab's first 'open' on.
const systemSteps = async (stage) => {
  const all = await steps(stage);
  return all.slice(all.indexOf('system|open') + 1);
};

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
const select = (...quests) => quests.map((quest) => `quests|select|${quest}`);
const word = (page, text) => page.getByText(text, { exact: true });

// The quests tab has drawn the quest it opened on.
const questsUp = (page) => expect(page.getByText('Burn three bee hives (1/3)')).toBeVisible();
const statsUp = (page) => expect(page.getByText('Locations Discovered')).toBeVisible();
const systemUp = (page) => expect(word(page, 'Quit')).toBeVisible();

async function toSystem(page) {
  await page.keyboard.press('Digit3');
  await systemUp(page);
}

// The typical game's saves to load: fourteen of Ragna's, newest first.
async function toLoad(page) {
  await toSystem(page);
  await press(page, 'KeyS', 'KeyE');
  await expect(page.getByText('Sleeping Giant Inn')).toBeVisible();
}

async function toSettings(page) {
  await toSystem(page);
  await press(page, 'KeyS', 'KeyS', 'KeyE');
  await expect(word(page, 'Gameplay')).toBeVisible();
}

async function toControls(page) {
  await toSystem(page);
  await press(page, ...times(5, 'KeyS'), 'KeyE');
  await expect(word(page, 'Ready/Sheathe')).toBeVisible();
}

// A quest's name that one row of the stress list shows and no other, so the row can be found by it.
const findable = (text) => text === text.trim() && text.length > 8 && !/\s\s|[<>&$\n\t]/.test(text) && stressQuests.filter((quest) => quest.text.includes(text)).length === 1;

// Steps on until the selection rests on a quest whose row can be found by its name, and returns the name.
async function selectedQuest(stage, step) {
  for (let tries = 0; tries < 40; tries += 1) {
    const index = Number((await said(stage)).filter((text) => text.startsWith('quests|select|')).at(-1).split('|')[2]);
    const text = stressQuests[index]?.text ?? '';
    if (findable(text)) return text;
    await step();
  }
  throw new Error('no quest with a name of its own within 40 rows');
}

test.describe('journal', () => {
  test('opens on the quest it was closed on and asks for its objectives', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await expect(word(page, 'Thieves Guild')).toBeVisible();
    await expect(page.getByText('Brynjolf has sent me to Goldenglow Estate')).toBeVisible();
    await expect(word(page, 'Miscellaneous')).toBeVisible();
    expect(await said(stage)).toEqual(['quests|open', 'quests|select|2']);
    expect((await shows(stage))[0].state).toEqual({ tab: 0, tabsDisabled: false, closeKeys: ['KeyJ'] });
    expect((await updates(stage))[0]).toMatchObject({ tab: 'quests', at: 2, showOnMap: true });
  });

  test('the keys 1 to 3 switch tabs, and each tab asks for what it draws', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await page.keyboard.press('Digit2');
    await statsUp(page);
    await toSystem(page);
    await expect(word(page, 'Mod Configuration')).toBeVisible();
    await page.keyboard.press('Digit3'); // the tab it is on: nothing
    await page.keyboard.press('Digit1');
    await questsUp(page);
    expect(await said(stage)).toEqual(['quests|open', 'quests|select|2', 'tab|1', 'stats|list', 'tab|2', 'system|open', 'tab|0', 'quests|open', 'quests|select|2']);
  });

  test('the shoulders of the pad switch tabs, round and round', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await tap(stage, 'rightShoulder');
    await statsUp(page);
    await expect(word(page, 'LB')).toBeVisible();
    await expect(word(page, 'RB')).toBeVisible();
    await tap(stage, 'rightShoulder');
    await systemUp(page);
    await tap(stage, 'rightShoulder');
    await questsUp(page);
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    expect(await said(stage)).toEqual([
      'quests|open', 'quests|select|2', 'tab|1', 'stats|list', 'tab|2', 'system|open', 'tab|0', 'quests|open', 'quests|select|2', 'tab|2', 'system|open',
    ]);
  });

  test('the Journal key and Escape close it from the quests, and it opens again on the tab it was left on', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await page.keyboard.press('Digit2');
    await statsUp(page);
    await page.keyboard.press('KeyJ');
    expect(await isUp(stage)).toBe(false);
    await page.keyboard.press('F4');
    await statsUp(page);
    expect((await shows(stage))[1].state.tab).toBe(1);
    await page.keyboard.press('Digit1');
    await questsUp(page);
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['quests|open', 'quests|select|2', 'tab|1', 'stats|list', 'close', 'stats|list', 'tab|0', 'quests|open', 'quests|select|2', 'close']);
  });

  test('up and down move through the quests, and each is asked about', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await page.keyboard.press('KeyS');
    await expect(page.getByText('Retrieve the fragment')).toBeVisible();
    await expect(word(page, 'Companions')).toBeVisible();
    await page.keyboard.press('KeyS');
    await expect(page.getByText('Kill one of the captives')).toBeVisible();
    // Up to the first quest and no further.
    await press(page, ...times(7, 'KeyW'));
    await expect(page.getByText('Kill the dragon Sahloknir')).toBeVisible();
    // The objectives done are folded away, and show once they are unfolded.
    await expect(page.getByText('Talk to Delphine in Riverwood')).toHaveCount(0);
    await page.getByRole('button', { name: /Completed objectives/ }).click();
    await expect(page.getByText('Talk to Delphine in Riverwood')).toBeVisible();
    await expect(word(page, 'Talk to Delphine'), 'an objective yet to be given is not listed').toHaveCount(0);
    expect((await said(stage)).slice(2)).toEqual(select(3, 4, 3, 2, 1, 0));
  });

  test('the pad moves through quests and objectives, and A tracks a quest', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await tap(stage, 'dpadDown', 'stickDown');
    await expect(page.getByText('Kill one of the captives')).toBeVisible();
    // Into the objectives, where A does nothing for a quest that is not Miscellaneous, and back.
    await tap(stage, 'dpadRight', 'south', 'dpadDown', 'dpadLeft');
    expect((await said(stage)).slice(2)).toEqual(select(3, 4));
    await tap(stage, 'south');
    await expect(page.getByRole('option', { name: /With Friends Like These/ })).toContainText('Tracked');
    expect((await said(stage)).slice(2)).toEqual([...select(3, 4), 'quests|toggle|4']);
    expect((await updates(stage)).at(-1)).toEqual({ quest: { index: 4, active: true }, tab: 'quests' });
    expect(await notes(stage)).toContain('sound: UIQuestActive');
  });

  test('accept stops tracking a quest and tracks it again', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    const row = page.getByRole('option', { name: /Loud and Clear/ });
    await expect(row).toContainText('Tracked');
    await page.keyboard.press('KeyE');
    await expect(row).not.toContainText('Tracked');
    expect((await updates(stage)).at(-1)).toEqual({ quest: { index: 2, active: false }, tab: 'quests' });
    await page.keyboard.press('KeyE');
    await expect(row).toContainText('Tracked');
    expect((await said(stage)).slice(2)).toEqual(['quests|toggle|2', 'quests|toggle|2']);
    expect((await notes(stage)).filter((note) => note.startsWith('sound: UIQuest'))).toEqual(['sound: UIQuestInactive', 'sound: UIQuestActive']);
  });

  test('Miscellaneous: its entry and each of its objectives are tracked on their own, a completed quest not at all', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await press(page, ...times(9, 'KeyS'));
    await expect(page.getByText('Deliver Frost Salts to Farengar Secret-Fire')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect.poll(async () => (await updates(stage)).at(-1)).toEqual({ quest: { index: 23, active: false }, tab: 'quests' });
    // The second objective, which is tracked.
    await press(page, 'KeyD', 'KeyS', 'KeyE');
    await expect.poll(async () => (await updates(stage)).at(-1).objectives?.[1]).toMatchObject({ text: 'Bring one Mammoth Tusk to Ysolda', index: 1, active: false, target: true });
    // On to the completed quests, the first of which is selected, where accept does nothing.
    await press(page, 'KeyA', 'KeyV');
    await expect(page.getByText('Bring the claw to Lucan')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect((await said(stage)).slice(2)).toEqual([...select(3, 4, 5, 6, 7, 8, 9, 10, 23), 'quests|toggle|23', 'quests|objective|23|1', 'quests|select|11']);
    expect(await notes(stage)).toContain('the game hides the miscellaneous objectives during play');
  });

  test('show on map closes the Journal on the quests tab, once an objective the game can show is selected', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    // The first objective is done and has no place on the map: nothing to show yet.
    await expect(page.getByText('Show on map')).toHaveCount(0);
    await page.keyboard.press('KeyM');
    expect((await said(stage)).slice(2)).toEqual([]);
    // The objectives still to do come first: the first is the hives, which the game can show.
    await tap(stage, 'dpadRight');
    await expect(page.getByText('Show on map')).toBeVisible();
    await tap(stage, 'west');
    expect(await isUp(stage)).toBe(false);
    expect((await notes(stage)).some((note) => note.includes("opens the map on the quest's target"))).toBe(true);
    await page.keyboard.press('F4');
    await questsUp(page);
    expect((await shows(stage))[1].state.tab).toBe(0);
    expect((await said(stage)).slice(2)).toEqual(['quests|map|2|2', 'quests|open', 'quests|select|2']);
  });

  test('a list of 420 quests moves with the selection: PageUp, PageDown and the arrows', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'stress');
    await expect.poll(() => said(stage)).toContain('quests|select|219');
    await expect(word(page, 'Objectives')).toBeVisible();
    await press(page, ...times(4, 'PageUp'), ...times(6, 'KeyW'));
    const above = await selectedQuest(stage, () => page.keyboard.press('KeyW'));
    await expect(word(page, above).first()).toBeInViewport();
    await press(page, ...times(5, 'PageDown'));
    const below = await selectedQuest(stage, () => page.keyboard.press('KeyS'));
    await expect(word(page, below).first()).toBeInViewport();
    await expect(word(page, above).first(), 'the row left five pages back is out of the window').not.toBeInViewport();
    expect((await said(stage)).length).toBeGreaterThan(16);
    expect(stage.errors).toEqual([]);
  });

  test('a direction held on the pad runs down the long list, and the selection stays in view', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'stress');
    await expect.poll(() => said(stage)).toContain('quests|select|219');
    await expect(word(page, 'Objectives')).toBeVisible();
    await stage.harness((h) => h.input.press('dpadDown'));
    await page.waitForTimeout(1500);
    await stage.harness((h) => h.input.release('dpadDown'));
    expect((await said(stage)).length, 'the held direction repeats').toBeGreaterThan(8);
    const now = await selectedQuest(stage, () => tap(stage, 'dpadDown'));
    await expect(word(page, now).first()).toBeInViewport();
    expect(stage.errors).toEqual([]);
  });

  test('the stats: categories and stats with keyboard and pad, and nothing more is asked', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'statsTab');
    await statsUp(page);
    expect((await shows(stage))[0].state.tab).toBe(1);
    await expect(word(page, '143')).toBeVisible();
    await expect(word(page, 'Ragna')).toBeVisible();
    await expect(page.getByText("Loredas, 9:14 PM, 23rd of Sun's Dusk, 4E 201")).toBeVisible();
    await page.keyboard.press('KeyS');
    await expect(page.getByText('Main Quests Completed')).toBeVisible();
    await tap(stage, 'dpadDown');
    await expect(word(page, 'Skyforge Steel Greatsword')).toBeVisible();
    // The headline stats, the foes by kind as bars, and the rest.
    await expect(word(page, 'Favorite Weapon')).toBeVisible();
    await expect(word(page, 'Enemies defeated')).toBeVisible();
    await expect(word(page, 'Bunnies Slaughtered')).toBeVisible();
    await tap(stage, 'dpadUp', 'dpadUp');
    await statsUp(page);
    expect(await said(stage)).toEqual(['stats|list']);
    // A stat that goes up shows the next time the tab comes up.
    await stage.harness((h) => h.event('statChanged'));
    await expect(word(page, '143')).toBeVisible();
    await page.keyboard.press('Digit3');
    await systemUp(page);
    await page.keyboard.press('Digit2');
    await expect(word(page, '144')).toBeVisible();
  });

  test('the saves to load: the selected save is asked about, and Escape leaves the list before it closes the Journal', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await expect(word(page, 'Helgen Keep')).toBeVisible();
    await expect.poll(() => said(stage)).toContain('system|detail|0');
    await expect(page.getByText(/Ragna, Nord, Level 27\s+061\.12\.07\s+11\/21\/2026 8:13 PM/)).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(page.getByText('Sleeping Giant Inn')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|saves|load', 'system|stop', 'close']);
    const first = (await updates(stage)).find((message) => message.saves);
    expect(first).toMatchObject({ tab: 'system', menu: 1, saves: { saving: false, characters: false, from: 0, processed: 14, total: 14 } });
    expect(first.saves.rows[0]).toEqual({ text: 'Breezehome', fileNum: 'AUTO', file: { name: 'Ragna', level: 27, played: 3672, saved: '2026-11-21 20:13' } });
  });

  test("each save's number stands on a plate in front of its name, as the game numbers it (fileNum)", async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await expect(word(page, 'Dragonsreach')).toBeVisible();
    // Before the name and on its line.
    const plate = (await word(page, '58').boundingBox()) ?? {};
    const name = (await word(page, 'Dragonsreach').boundingBox()) ?? {};
    expect(plate.x + plate.width).toBeLessThan(name.x);
    expect(Math.abs(plate.y + plate.height / 2 - (name.y + name.height / 2))).toBeLessThan(4);
    for (const number of ['57', '56', '55']) await expect(word(page, number)).toBeVisible();
    // The game's own saves carry its word for them.
    await expect(word(page, 'AUTO').first()).toBeVisible();
    await expect(word(page, 'QUICK')).toBeVisible();
    // Their plates are as wide as a number's: the names line up down the list.
    const start = async (text) => Math.round((await word(page, text).boundingBox())?.x ?? -1);
    expect(await start('Whiterun')).toBe(await start('Skyrim'));
    // To save in: the new save has no number, and its name starts where the numbered saves' names do (with
    // the selection off it, as the chosen row's name steps to the right).
    await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'New save')).toBeVisible();
    await page.keyboard.press('KeyS');
    await expect.poll(async () => (await start('New save')) - (await start('Dragonsreach'))).toBe(0);
  });

  test("the engine's list runs oldest first, as in the game: every row has its character and level before the game reads it", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    // Fourteen saves of Ragna's, each with her name and its level at the right, none of them read but the first.
    await expect(word(page, 'Ragna')).toHaveCount(14);
    await expect(word(page, 'Level 24')).toHaveCount(2);
    await expect(word(page, 'Level 1')).toBeVisible();
    const rows = (await updates(stage)).find((message) => message.saves).saves.rows;
    expect(rows.at(-1)).toEqual({ text: 'Helgen Keep', fileNum: 1, file: expect.objectContaining({ name: 'Ragna', level: 1 }) });
    expect((await notes(stage)).some((note) => note.includes('nothing is told'))).toBe(false);
  });

  test("rows the save files told nothing of: the card's name line is there before the game reads the save, and only its text changes", async ({ page }) => {
    // In the game the plugin finds the engine's list in another order and tells no row by its file, so the
    // name comes only with what the game reads; a name line put in the page then was not drawn until the
    // mouse passed over the card. Every element added from here on is noted: the card's name line must come
    // in with its card, never by itself.
    const stage = await openStage(page, 'journal', 'typical');
    await stage.harness((h) => h.event('savesApart'));
    await page.evaluate(() => {
      window.lateNames = 0;
      new MutationObserver((records) => {
        for (const record of records) {
          for (const node of record.addedNodes) {
            if (node.nodeType !== 1) continue;
            const card = node.matches('.save') || node.querySelector('.save');
            if (!card && (node.matches('.who') || node.querySelector('.who'))) window.lateNames += 1;
          }
        }
      }).observe(document.body, { childList: true, subtree: true });
    });
    await toLoad(page);
    const card = page.locator('.save .who');
    await expect(card).toHaveText('Ragna, Nord, Level 27');
    expect((await updates(stage)).find((message) => message.saves).saves.rows[0].file).toBeUndefined();
    // Down a row: the next save is read, and the same line takes its name.
    await page.keyboard.press('KeyS');
    await expect(card).toHaveText('Ragna, Nord, Level 27');
    await expect.poll(() => said(stage)).toContain('system|detail|1');
    expect(await page.evaluate(() => window.lateNames)).toBe(0);
  });

  test('with the keyboard standing in for the pad: RB to the system tab, A into the saves, B out and out', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await page.keyboard.press('F2');
    await page.keyboard.press('KeyE');
    await statsUp(page);
    await page.keyboard.press('KeyE');
    await systemUp(page);
    await press(page, 'ArrowDown', 'Enter');
    await expect(page.getByText('Sleeping Giant Inn')).toBeVisible();
    await page.keyboard.press('Backspace');
    await expect(page.getByText('Sleeping Giant Inn')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(false);
    expect(await steps(stage)).toEqual(['quests|open', 'quests|select|2', 'tab|1', 'stats|list', 'tab|2', 'system|open', 'system|saves|load', 'system|stop', 'close']);
  });

  test("the pad's Y lists the characters, and A one character's saves", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    await tap(stage, 'dpadDown', 'south');
    await expect(page.getByText('Sleeping Giant Inn')).toBeVisible();
    await tap(stage, 'north');
    await expect(word(page, "Dar'Zhan")).toBeVisible();
    await expect(word(page, 'All saves')).toBeVisible();
    await expect(word(page, 'Elsinire')).toBeVisible();
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect(word(page, 'The Ragged Flagon')).toBeVisible();
    await expect(page.getByText("Load: Dar'Zhan")).toBeVisible();
    await expect(page.getByText('Sleeping Giant Inn')).toHaveCount(0);
    // B leaves the list, then the Journal.
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(true);
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|saves|load', 'system|characters', 'system|character|1', 'system|stop', 'close']);
    const characters = (await updates(stage)).find((message) => message.saves?.characters);
    expect(characters.saves.rows).toEqual([
      { text: 'Ragna', id: 0x5a3c1f0e, flags: 0 },
      { text: "Dar'Zhan", id: 0x1b7e44a2, flags: 0 },
      { text: 'Elsinire', id: 0xc09d3311, flags: 0 },
    ]);
  });

  test('loading asks the game first, then the player: no forgets it, yes loads', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await page.keyboard.press('KeyE');
    const question = page.getByText('Load this game? All unsaved progress will be lost.');
    await expect(question).toBeVisible();
    expect((await updates(stage)).findLast((message) => 'mayLoad' in message && !message.hello)).toEqual({ mayLoad: 0, menu: 1, tab: 'system' });
    await press(page, 'KeyD', 'KeyE');
    await expect(question).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await expect(question).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|saves|load', 'system|ask|0', 'system|noload', 'system|ask|0', 'system|load|0']);
    expect((await notes(stage)).some((note) => note.startsWith("the game loads 'Autosave1_5A3C1F0E_"))).toBe(true);
  });

  test("a save that needs the game's own message: the page steps aside, and finds the answer when it is back", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await press(page, ...times(9, 'KeyS'), 'KeyE');
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({
      text: 'This save relies on content that is no longer present. Some objects may no longer be available. Continue Loading?',
      buttons: ['Yes', 'No'],
    });
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.answer(0));
    await expect(page.getByText('Load this game? All unsaved progress will be lost.')).toBeVisible();
    await expect(word(page, 'Goldenglow Estate').first()).toBeVisible();
    expect((await systemSteps(stage)).slice(1)).toEqual(['system|ask|9', 'system|open', 'system|list']);
    expect((await updates(stage)).findLast((message) => message.hello)).toMatchObject({ hello: true, menu: 1, asked: -1, mayLoad: 9 });
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect((await systemSteps(stage)).at(-1)).toBe('system|load|9');
  });

  test('a corrupt save is marked once the game has read it, and the game refuses it with a message of its own', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await press(page, ...times(12, 'KeyS'));
    await expect(word(page, 'Corrupt')).toBeVisible();
    expect((await updates(stage)).findLast((message) => message.detail)).toMatchObject({ detail: { row: 12, text: 'Bleak Falls Barrow', corrupt: true }, shot: null, fileless: false });
    await page.keyboard.press('KeyE');
    await expect.poll(() => stage.harness((h) => h.box())).toEqual({ text: 'This save appears to be corrupt and cannot be loaded.', buttons: ['OK'] });
    await stage.harness((h) => h.answer(0));
    await expect(word(page, 'Helgen Keep')).toBeVisible();
    await expect(page.getByText('Load this game?')).toHaveCount(0);
    await expect(page.getByText('Asking the game...')).toHaveCount(0);
    expect((await systemSteps(stage)).slice(1)).toEqual(['system|ask|12', 'system|open', 'system|list']);
    expect((await updates(stage)).findLast((message) => message.hello)).toMatchObject({ asked: -1, mayLoad: -1 });
  });

  test('saving: a new save at once, which closes the Journal on the system tab', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'New save')).toBeVisible();
    await expect(page.getByText('Sleeping Giant Inn')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|saves|save', 'system|save|0']);
    expect((await notes(stage)).some((note) => note.startsWith("the game saves a new game as 'Save204_5A3C1F0E_0_5261676E61_WhiterunBreezehome_006112_20261121201500_27_1'"))).toBe(true);
    // Open again: on the system tab, and the save is there to load.
    await page.keyboard.press('F4');
    await systemUp(page);
    expect((await shows(stage))[1].state.tab).toBe(2);
    // The new Journal's answer first: until it comes the tab still shows the last Journal's list.
    await expect.poll(async () => (await updates(stage)).findLast((message) => message.hello).menu).toBe(2);
    await press(page, 'KeyS', 'KeyE');
    await expect(word(page, 'Breezehome')).toHaveCount(2);
    const rows = (await updates(stage)).findLast((message) => message.saves);
    expect(rows).toMatchObject({ menu: 2, saves: { total: 15 } });
    expect(rows.saves.rows[0]).toMatchObject({ text: 'Breezehome', fileNum: 204, file: { name: 'Ragna', level: 27, played: 3672, saved: '2026-11-21 20:15' } });
  });

  test('saving over a save asks first: cancel is no, accept is yes', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'New save')).toBeVisible();
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    const question = page.getByText('Save over this game?');
    await expect(question).toBeVisible();
    await page.keyboard.press('Tab');
    await expect(question).toHaveCount(0);
    expect(await systemSteps(stage)).toEqual(['system|saves|save']);
    await press(page, 'KeyE', 'KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|saves|save', 'system|save|3']);
    expect((await notes(stage)).some((note) => note.startsWith("the game saves over 'Save58_5A3C1F0E_"))).toBe(true);
  });

  test('deleting a save asks first, and the list comes again without it', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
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
    expect(await systemSteps(stage)).toEqual(['system|saves|load', 'system|delete|0']);
    expect((await updates(stage)).findLast((message) => message.saves)).toMatchObject({ saves: { from: 0, processed: 14, total: 14 } });
    expect((await updates(stage)).findLast((message) => message.saves).saves.rows).toHaveLength(13);
    expect((await notes(stage)).some((note) => note.startsWith("the game deletes 'Autosave1_5A3C1F0E_"))).toBe(true);
  });

  test('the triggers page through 200 saves, and the save the selection rests on is asked about', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'stress');
    await expect.poll(() => said(stage)).toContain('quests|select|219');
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    await tap(stage, 'dpadDown', 'south');
    await expect.poll(() => said(stage)).toContain('system|detail|0');
    await tap(stage, 'rightTrigger', 'rightTrigger');
    const rested = async () => Number((await said(stage)).filter((text) => text.startsWith('system|detail|')).at(-1).split('|')[2]);
    await expect.poll(rested).toBeGreaterThan(10);
    const far = await rested();
    await tap(stage, 'leftTrigger');
    await expect.poll(rested).toBeLessThan(far);
    // The saves came a batch at a time.
    const batches = (await updates(stage)).filter((message) => message.saves).map((message) => message.saves.from);
    expect(batches.slice(0, 3)).toEqual([0, 30, 60]);
    expect(stage.errors).toEqual([]);
  });

  test('settings: a check, a slider, a list of choices, the defaults, and leaving saves', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSettings(page);
    await expect(word(page, 'Display')).toBeVisible();
    await expect(word(page, 'Audio')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Missing Creations Warning')).toBeVisible();
    await expect(word(page, 'Hard')).toBeVisible();
    await expect(page.getByText('Use Kinect Commands'), 'a setting the game gave no id is not listed').toHaveCount(0);
    expect((await updates(stage)).at(-1).settings.list.rows[6]).toEqual({
      text: 'Difficulty', kind: 'steps', value: 3, choices: ['Very Easy', 'Easy', 'Normal', 'Hard', 'Very Hard', 'Legendary'], disabled: false, default: true,
    });
    // Invert Y on, the look sensitivity a place up, nothing for the setting the game has shut, the difficulty up.
    await press(page, 'KeyE', 'KeyS', 'KeyD');
    await expect(word(page, '40%')).toBeVisible();
    await press(page, 'KeyS', 'KeyE', ...times(4, 'KeyS'), 'KeyD');
    await expect(word(page, 'Very Hard')).toBeVisible();
    await page.keyboard.press('KeyT');
    await expect(page.getByText('Reset settings to default values?')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Normal')).toBeVisible();
    await expect(word(page, '30%')).toBeVisible();
    // Cancel leaves the category, then the page, which has the game save first; then the Journal.
    await press(page, 'Tab', 'Tab');
    await expect(page.getByText('Saving...')).toBeVisible();
    await expect(page.getByText('Saving...')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Tab');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual([
      'system|settings|open', 'system|settings|list|0', 'system|settings|set|0|1', 'system|settings|set|1|0.4', 'system|settings|set|6|4', 'system|settings|reset', 'system|settings|save', 'close',
    ]);
    expect((await updates(stage)).at(-1)).toEqual({ settings: { saved: true }, menu: 1, tab: 'system' });
  });

  test('settings with the pad: B leaves the question, the category, the page and the Journal in turn', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect(word(page, 'Gameplay')).toBeVisible();
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect(word(page, 'Footsteps')).toBeVisible();
    // Master is full: right changes nothing, left takes a twentieth off.
    await tap(stage, 'dpadRight', 'dpadLeft');
    await expect(word(page, '95%')).toBeVisible();
    await tap(stage, 'north');
    const question = page.getByText('Reset settings to default values?');
    await expect(question).toBeVisible();
    await tap(stage, 'east');
    await expect(question).toHaveCount(0);
    await expect(word(page, 'Footsteps')).toBeVisible();
    await tap(stage, 'east');
    await expect(word(page, 'Footsteps')).toHaveCount(0);
    await expect(word(page, 'Gameplay')).toBeVisible();
    await tap(stage, 'east');
    await expect(page.getByText('Saving...')).toBeVisible();
    await expect(word(page, 'Gameplay')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|settings|open', 'system|settings|list|2', 'system|settings|set|0|0.95', 'system|settings|save', 'close']);
  });

  test("a setting the game asks about first: the page steps aside for the game's message", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSettings(page);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Survival Mode')).toBeVisible();
    await press(page, ...times(5, 'KeyS'), 'KeyE');
    await expect.poll(() => stage.harness((h) => h.box()?.text ?? '')).toContain('Survival Mode makes Skyrim a harsher land');
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.answer(1));
    await expect(word(page, 'Survival Mode')).toBeVisible();
    await expect.poll(() => systemSteps(stage)).toEqual(['system|settings|open', 'system|settings|list|0', 'system|settings|set|5|1', 'system|open']);
    // The game kept it off: the list says so when it is asked for again.
    await press(page, 'Tab', 'KeyE');
    await expect.poll(async () => (await steps(stage)).at(-1)).toBe('system|settings|list|0');
    await expect.poll(async () => (await updates(stage)).at(-1).settings?.list?.rows[5]).toMatchObject({ text: 'Survival Mode', kind: 'check', value: 0 });
  });

  test('a setting changed outside the page shows when its category is listed again', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSettings(page);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Hard')).toBeVisible();
    const before = await steps(stage);
    await stage.harness((h) => h.event('settingChanged'));
    await expect(word(page, 'Hard')).toBeVisible();
    expect(await steps(stage)).toEqual(before);
    await press(page, 'Tab', 'KeyE');
    await expect(word(page, 'Very Hard')).toBeVisible();
  });

  test('controls: the game reads the press to bind, swaps a button in use, and refuses one it keeps', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toControls(page);
    await expect(word(page, 'R-Alt')).toBeVisible();
    await expect(word(page, 'Fixed')).toBeVisible();
    await expect(word(page, 'None')).toBeVisible();
    const rows = async () => Object.fromEntries((await updates(stage)).findLast((message) => message.controls?.rows).controls.rows.map((row) => [row.text, row.buttonName]));
    const bound = async () => (await updates(stage)).at(-1).controls?.bound;
    expect((await updates(stage)).at(-1).controls.rows[7]).toEqual({ text: 'Ready Weapon', name: 'Ready/Sheathe', buttonName: 'R', sortIndex: 7, fixed: false });

    await press(page, ...times(11, 'KeyS'), 'KeyE');
    await expect(page.getByText('Press a key or button for Sprint')).toBeVisible();
    expect(await stage.harness((h) => h.state()), 'the game has the keys').toBe('lent');
    await page.keyboard.press('KeyG');
    await expect.poll(bound).toBe(true);
    await expect(word(page, 'G')).toBeVisible();
    expect(await rows()).toMatchObject({ Sprint: 'G', Forward: 'W' });

    // W is Forward's: the two change places.
    await page.waitForTimeout(450);
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Press a key or button for Sprint')).toBeVisible();
    await page.keyboard.press('KeyW');
    await expect(page.getByText('Press a key or button for Sprint')).toHaveCount(0);
    expect(await rows()).toMatchObject({ Sprint: 'W', Forward: 'G' });

    // The console's key is the game's own.
    await page.waitForTimeout(450);
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Press a key or button for Sprint')).toBeVisible();
    await page.keyboard.press('Backquote');
    await expect(page.getByText('That button is reserved.')).toBeVisible();
    expect(await bound()).toBe(false);

    await page.waitForTimeout(450);
    await page.keyboard.press('KeyT');
    await expect(page.getByText('Reset the controls to their default values?')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Defaults restored')).toBeVisible();
    expect(await rows()).toMatchObject({ Sprint: 'L-Alt', Forward: 'W', Wait: 'T', 'Quick Stats': 'Slash' });
    expect((await updates(stage)).at(-1).controls.reset).toBe(true);

    // Cancel leaves the page, then the Journal.
    await page.keyboard.press('Tab');
    await expect(word(page, 'Ready/Sheathe')).toHaveCount(0);
    await page.keyboard.press('Tab');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual([
      'system|controls|list', 'system|controls|rebind|Sprint', 'system|controls|rebind|Sprint', 'system|controls|rebind|Sprint', 'system|controls|reset', 'close',
    ]);
  });

  test("controls: the game is asked by the action's text, a click binds too, and only the press the game refuses says it is reserved", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toControls(page);
    const rows = async () => Object.fromEntries((await updates(stage)).findLast((message) => message.controls?.rows).controls.rows.map((row) => [row.text, row.buttonName]));
    const bound = async () => (await updates(stage)).at(-1).controls?.bound;
    const reserved = page.getByText('That button is reserved.');

    // Ready Weapon is shown as Ready/Sheathe: the game hears its text. A press it refuses changes nothing.
    await press(page, ...times(7, 'KeyS'), 'KeyE');
    await expect(page.getByText('Press a key or button for Ready/Sheathe')).toBeVisible();
    await page.keyboard.press('Backquote');
    await expect(reserved).toBeVisible();
    expect(await bound()).toBe(false);
    expect(await rows()).toMatchObject({ 'Ready Weapon': 'R' });

    // A click on the row asks for a press as Accept does, and the note of the refusal goes.
    await page.waitForTimeout(450);
    await word(page, 'Ready/Sheathe').click();
    await expect(page.getByText('Press a key or button for Ready/Sheathe')).toBeVisible();
    await expect(reserved).toHaveCount(0);
    await page.keyboard.press('KeyG');
    await expect.poll(bound).toBe(true);
    await expect(reserved).toHaveCount(0);
    expect(await rows()).toMatchObject({ 'Ready Weapon': 'G' });

    // An action the game keeps as it is: the game says no to any press.
    await page.waitForTimeout(450);
    await word(page, 'Pause').click();
    await expect(page.getByText('Press a key or button for Pause')).toBeVisible();
    await page.keyboard.press('KeyK');
    await expect(reserved).toBeVisible();
    expect(await rows()).toMatchObject({ Pause: 'Esc' });

    expect(await systemSteps(stage)).toEqual([
      'system|controls|list', 'system|controls|rebind|Ready Weapon', 'system|controls|rebind|Ready Weapon', 'system|controls|rebind|Pause',
    ]);
  });

  test("controls on the pad: the game lists the pad's bindings and reads the pad's button", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await stage.harness((h) => h.event('deviceChanged'));
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    await tap(stage, ...times(5, 'dpadDown'), 'south');
    await expect(word(page, 'Left Hand')).toBeVisible();
    await expect(word(page, 'LS')).toBeVisible();
    await tap(stage, 'dpadDown', 'dpadDown', 'south');
    await expect(page.getByText('Press a key or button for Left Hand')).toBeVisible();
    await tap(stage, 'north');
    await expect(page.getByText('Press a key or button for Left Hand')).toHaveCount(0);
    const rows = Object.fromEntries((await updates(stage)).at(-1).controls.rows.map((row) => [row.text, row.buttonName]));
    expect(rows).toMatchObject({ 'Left Attack/Block': '360_Y', Jump: '360_LT' });
    expect((await updates(stage)).at(-1).controls.bound).toBe(true);
    expect(await systemSteps(stage)).toEqual(['system|controls|list', 'system|controls|rebind|Left Attack/Block']);
  });

  test("help: each topic's text is asked for once, with the game's buttons in it", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(6, 'KeyS'), 'KeyE');
    await expect(page.getByText('In Survival Mode you must eat, sleep and keep warm.')).toBeVisible();
    await expect(word(page, 'Survival Mode').first()).toBeVisible();
    await page.keyboard.press('KeyS');
    await expect(page.getByText('to draw or sheathe your weapons and spells.')).toBeVisible();
    await expect(word(page, 'R')).toBeVisible();
    await expect(word(page, 'Mouse1')).toBeVisible();
    await press(page, 'KeyW', 'KeyS');
    await expect(page.getByText('to draw or sheathe your weapons and spells.')).toBeVisible();
    expect((await updates(stage)).findLast((message) => message.help?.text).help.text.lines[0]).toEqual(['Press ', { key: 'R' }, ' to draw or sheathe your weapons and spells.']);
    // Cancel leaves the page, then the Journal.
    await page.keyboard.press('Tab');
    await expect(page.getByText('to draw or sheathe your weapons and spells.')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Tab');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|help|open', 'system|help|text|15', 'system|help|text|0', 'close']);
  });

  test('help on the pad: A goes into a long text, where B comes back to the topics first', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await tap(stage, 'leftShoulder');
    await systemUp(page);
    await tap(stage, ...times(6, 'dpadDown'), 'south');
    await expect(page.getByText('In Survival Mode you must eat, sleep and keep warm.')).toBeVisible();
    await tap(stage, ...times(12, 'dpadDown'));
    await expect(page.getByText('An alchemist brews potions and poisons at an alchemy lab.')).toBeVisible();
    const asked = await systemSteps(stage);
    expect(asked.at(-1)).toBe('system|help|text|8');
    // In the text the directions move the text, not the selection.
    await tap(stage, 'south', 'dpadDown', 'dpadDown', 'rightTrigger');
    expect(await systemSteps(stage)).toEqual(asked);
    await tap(stage, 'east', 'dpadDown');
    await expect(page.getByText('to crouch and move quietly.')).toBeVisible();
    expect((await systemSteps(stage)).at(-1)).toBe('system|help|text|2');
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(true);
    await tap(stage, 'east');
    expect(await isUp(stage)).toBe(false);
  });

  test('about: sits between Help and Quit, shows the Lodestar logo, version, author and credits, and cancel returns to System', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(7, 'KeyS'), 'KeyE');
    await expect(page.locator('img[alt="Lodestar"]')).toBeVisible();
    await expect(word(page, 'Version 0.94.0')).toBeVisible();
    await expect(page.getByText('Created by ColdSun')).toBeVisible();
    await expect(word(page, 'SkyUI')).toBeVisible();
    await expect(word(page, 'RaceMenu')).toBeVisible();
    await page.keyboard.press('Tab');
    await expect(page.locator('img[alt="Lodestar"]')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('quitting: the ways out, a question, and cancel back through each', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, 'KeyW', 'KeyE');
    await expect(word(page, 'Main Menu')).toBeVisible();
    await expect(word(page, 'Desktop')).toBeVisible();
    expect((await updates(stage)).at(-1)).toEqual({ quit: { desktop: true }, menu: 1, tab: 'system' });
    await press(page, 'KeyS', 'KeyE');
    const desktop = page.getByText('Quit to desktop? Any unsaved progress will be lost.');
    await expect(desktop).toBeVisible();
    await page.keyboard.press('Tab');
    await expect(desktop).toHaveCount(0);
    await page.keyboard.press('Tab');
    await expect(word(page, 'Main Menu')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Main Menu')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Quit to main menu? Any unsaved progress will be lost.')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|quitlist', 'system|quitlist', 'system|quit|menu']);
    expect((await notes(stage)).some((note) => note.includes('quits to the main menu'))).toBe(true);
  });

  test('Lodestar Settings: sits between Settings and Mod Configuration, a page for each part, and General sets the UI scale a step of 5% at a time from 50% to 110%', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    for (const name of ['General', 'Main Menu', 'HUD', 'Notifications', 'Floating Bars', 'Target Cards', 'Crosshair', 'Compass', 'Dialogue', 'Loading Screens', 'Items', 'Character', 'Map', 'Other Menus', 'Widgets']) {
      await expect(page.getByRole('button', { name, exact: true })).toBeVisible();
    }
    // The mod configuration menu is always Lodestar's: no page and no switch for it.
    await expect(page.getByRole('button', { name: 'MCM Menus', exact: true })).toHaveCount(0);
    await expect(word(page, 'UI Scale')).toBeVisible();
    await expect(word(page, '80%')).toBeVisible();
    const scale = () => page.evaluate(() => document.documentElement.style.getPropertyValue('--ls-scale'));

    // Into General: right and left move the scale a step, and every page is sent it.
    await press(page, 'KeyE', 'KeyD');
    await expect(word(page, '85%')).toBeVisible();
    await expect.poll(scale).toBe('0.85');
    await press(page, 'KeyA', 'KeyA');
    await expect(word(page, '75%')).toBeVisible();

    // It stops at its ends.
    await press(page, ...times(30, 'KeyD'));
    await expect(word(page, '110%')).toBeVisible();
    await press(page, ...times(30, 'KeyA'));
    await expect(word(page, '50%')).toBeVisible();
    const sets = (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|set|'));
    expect(sets.slice(0, 3)).toEqual(['system|lodestar|set|scale|0.85', 'system|lodestar|set|scale|0.8', 'system|lodestar|set|scale|0.75']);
    expect(sets).toHaveLength(3 + 7 + 12);
    expect(sets.at(-1)).toBe('system|lodestar|set|scale|0.5');

    // Back to the shortcuts, and into the next section: the keys are on its first setting.
    await press(page, 'Tab', 'KeyS', 'KeyE');
    await expect(page.locator('.options .field.selected')).toContainText('Main menu');

    // Back out to the tab's list.
    await press(page, 'Tab');
    await systemUp(page);
  });

  test("Lodestar Settings, Widgets: the surface's switch turns it off and on, by Accept or by the sides", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
    await press(page, 'KeyW');
    await expect(word(page, "HUD widgets in Lodestar's look")).toBeVisible();
    const toggle = page.getByRole('switch', { name: "HUD widgets in Lodestar's look" });
    await expect(toggle).toHaveAttribute('aria-checked', 'true');
    await press(page, 'KeyE');
    expect((await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|set|')), 'opening the page sends nothing').toEqual([]);
    await press(page, 'KeyE');
    await expect.poll(() => systemSteps(stage)).toContain('system|lodestar|set|{"section":"widgets","key":"enabled","value":false}');
    await expect(toggle).toHaveAttribute('aria-checked', 'false');
    expect((await notes(stage)).some((note) => note.includes('widgets is switched off'))).toBe(true);
    await press(page, 'KeyD');
    await expect.poll(() => systemSteps(stage)).toContain('system|lodestar|set|{"section":"widgets","key":"enabled","value":true}');
    await expect(toggle).toHaveAttribute('aria-checked', 'true');
    // Right again changes nothing: it is on.
    const sent = (await systemSteps(stage)).length;
    await press(page, 'KeyD');
    expect((await systemSteps(stage)).length).toBe(sent);
  });

  // FastLoot's section: the eighth shortcut, after Crosshair. Its rows in order: the switch, seven more
  // switches, Stands at, Moved across, Moved down, Size, the two opacities, the two row counts, Columns, Order,
  // then the Take All key (the 19th) and the Search key.
  async function toQuickLoot(page) {
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
    await press(page, ...times(7, 'KeyS'), 'KeyE');
  }
  const quickLootSets = async (stage) => (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|') && text.includes('"quickloot"'));

  test('Lodestar Settings, FastLoot: its own section after Crosshair, and its switch turns FastLoot off and on', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
    const shortcuts = await page.getByRole('button').allTextContents();
    const at = (name) => shortcuts.findIndex((text) => text.trim() === name);
    expect(at('FastLoot')).toBe(at('Crosshair') + 1);
    await press(page, ...times(7, 'KeyS'), 'KeyE');
    const toggle = page.getByRole('switch', { name: 'FastLoot' });
    await expect(toggle).toHaveAttribute('aria-checked', 'true');
    await press(page, 'KeyE');
    await expect.poll(() => quickLootSets(stage)).toContain('system|lodestar|set|{"section":"quickloot","key":"enabled","value":false}');
    await expect(toggle).toHaveAttribute('aria-checked', 'false');
    await press(page, 'KeyE');
    await expect.poll(() => quickLootSets(stage)).toContain('system|lodestar|set|{"section":"quickloot","key":"enabled","value":true}');
  });

  test('Lodestar Settings, FastLoot: Accept on the Take All key waits for a press, and T rebinds it from R to T', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toQuickLoot(page);
    await press(page, ...times(18, 'KeyS'));
    await expect(page.locator('.options .field.selected')).toContainText('Take All key');
    await expect(page.locator('.options .field.selected')).toContainText('R');
    await press(page, 'KeyE');
    await expect.poll(() => quickLootSets(stage)).toEqual(['system|lodestar|readkey|{"section":"quickloot","key":"keyTakeAll"}']);
    await expect(word(page, 'Press a key…')).toBeVisible();
    await press(page, 'KeyT');
    await expect(page.locator('.options .field.selected')).toContainText('T');
    await expect(word(page, 'Press a key…')).toHaveCount(0);
    expect((await notes(stage)).some((note) => note.includes('quickloot.keyTakeAll = "KeyT"'))).toBe(true);
  });

  test('Lodestar Settings, FastLoot: Escape while a press is awaited leaves the key as it was', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toQuickLoot(page);
    await press(page, ...times(19, 'KeyS'), 'KeyE');
    await expect(word(page, 'Press a key…')).toBeVisible();
    await press(page, 'Escape');
    await expect(word(page, 'Press a key…')).toHaveCount(0);
    await expect(page.locator('.options .field.selected')).toContainText('Q');
    expect((await notes(stage)).some((note) => note.includes('quickloot.keySearch ='))).toBe(false);
  });

  test("Lodestar Settings, FastLoot: the key rows say the pad's buttons are fixed", async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await toQuickLoot(page);
    await expect(word(page, 'On a pad: X (fixed).')).toBeVisible();
    await expect(word(page, 'On a pad: Back (fixed).')).toBeVisible();
  });

  test("Lodestar Settings, FastLoot: a key the game's Activate has, Escape, or the other FastLoot key is refused", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toQuickLoot(page);
    await press(page, ...times(18, 'KeyS'));
    for (const key of ['KeyE', 'KeyQ']) {
      await press(page, 'KeyE');
      await expect(word(page, 'Press a key…')).toBeVisible();
      await press(page, key);
      await expect(word(page, 'Press a key…')).toHaveCount(0);
      await expect(page.locator('.options .field.selected')).toContainText('R');
    }
    expect((await notes(stage)).some((note) => note.includes('quickloot.keyTakeAll ='))).toBe(false);
    expect((await notes(stage)).filter((note) => note.includes('refused')).length).toBe(2);
  });

  async function toLodestarSettings(page) {
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
  }

  test('Lodestar Settings, Cheats: the section shows Shift + 5 and Shift + 6 as key caps', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await toLodestarSettings(page);
    await page.getByRole('button', { name: 'Cheats', exact: true }).click();
    for (const [name, last] of [['Mod Search', '5'], ['Item Search', '6']]) {
      const row = page.locator('.options .field', { hasText: name });
      await expect(row).toBeVisible();
      await expect(row.locator('.cap')).toHaveCount(2);
      await expect(row.locator('.cap').first()).toHaveText('Shift');
      await expect(row.locator('.cap').last()).toHaveText(last);
      await expect(row.locator('.plus')).toHaveText('+');
    }
  });

  test('Lodestar Settings, General: shows Enable Cheats, on', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await toLodestarSettings(page);
    await expect(page.getByRole('switch', { name: 'Enable Cheats' })).toHaveAttribute('aria-checked', 'true');
  });

  test('Lodestar Settings, FastLoot: the order steps through its five choices', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toQuickLoot(page);
    await press(page, ...times(17, 'KeyS'));
    await expect(page.locator('.options .field.selected')).toContainText('Order');
    await press(page, ...times(5, 'KeyD'));
    const orders = (await quickLootSets(stage)).map((text) => JSON.parse(text.slice('system|lodestar|set|'.length)).value);
    expect(orders.slice(0, 4)).toEqual(['value', 'ratio', 'weight', 'name']);
  });

  test('Lodestar Settings, General: its entry under the theme, Arrange HUD and widgets, closes the Journal for the arrange view', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
    await expect(word(page, 'Arrange HUD and widgets')).toBeVisible();
    // General's rows: the UI scale, the theme, the entry, Enable Cheats.
    const names = await page.locator('.block').first().locator('.item').allTextContents();
    const at = (text) => names.findIndex((name) => name.includes(text));
    expect(at('Theme')).toBeLessThan(at('Arrange HUD and widgets'));
    expect(at('Arrange HUD and widgets')).toBeLessThan(at('Enable Cheats'));
    // Into General at the UI scale, down past the theme to the entry.
    await press(page, 'KeyE', 'KeyS', 'KeyS');
    expect((await systemSteps(stage)).filter((text) => text === 'system|lodestar|arrange'), 'opening the page sends nothing').toEqual([]);
    await press(page, 'KeyE');
    await expect.poll(() => systemSteps(stage)).toContain('system|lodestar|arrange');
    expect(await isUp(stage)).toBe(false);
    expect((await notes(stage)).some((note) => note.includes('arrange view'))).toBe(true);
  });

  test('Lodestar Settings, HUD: an action field is a row with a button, sent once as act| and ready again after the answer', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    await page.getByRole('button', { name: 'HUD', exact: true }).click();
    await expect(word(page, 'Retake portraits')).toBeVisible();
    const retake = page.getByRole('button', { name: 'Retake', exact: true });
    await expect(retake).toBeEnabled();
    const acts = async () => (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|act|'));
    expect(await acts(), 'opening the page sends nothing').toEqual([]);
    await retake.click();
    await expect(retake).toBeDisabled();
    await expect.poll(acts).toEqual([`system|lodestar|act|${JSON.stringify({ section: 'portraits', key: 'retake' })}`]);
    await expect(retake).toBeEnabled();
    await retake.click();
    await expect.poll(async () => (await acts()).length).toBe(2);
    await expect(retake).toBeEnabled();
  });

  // Portraits under HUD: Retake portraits alone; hiding the follower
  // frame is its own switch, which says it stops the followers' pictures.
  test('Lodestar Settings, HUD: Portraits holds Retake portraits alone, and the follower frame says what hiding it saves', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    await page.getByRole('button', { name: 'HUD', exact: true }).click();
    const items = await page.locator('.options .item').allInnerTexts();
    // A heading is drawn in capitals, so the text is matched whatever its case.
    const at = (text) => items.findIndex((item) => item.toLowerCase().includes(text.toLowerCase()));
    expect(at('Portraits'), 'in HUD').toBeGreaterThan(at('Health, magicka and stamina'));
    await expect(word(page, 'Retake portraits')).toBeVisible();
    await expect(page.locator('.options .item', { hasText: 'Simple' })).toHaveCount(0);
    await expect(page.locator('.options')).toContainText('Lodestar takes no pictures of your followers');
  });

  test('Lodestar Settings, HUD: individual player and follower portrait retakes work alongside Retake all', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    await stage.harness((h) => h.event('partyPortraits'));
    await page.getByRole('button', { name: 'HUD', exact: true }).click();
    await expect(word(page, 'Retake portraits')).toBeVisible();
    await expect(word(page, 'Vulkus')).toBeVisible();
    await expect(word(page, 'Halja Wolf-Sister')).toBeVisible();
    await expect(word(page, 'Kelsa Iceheart')).toBeVisible();

    const rowOf = (name) => page.locator('.options .item', { hasText: name });
    const retakes = async () => (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|retake|'));

    // Retake a single follower: only Halja becomes queued.
    await rowOf('Halja Wolf-Sister').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect.poll(retakes).toEqual([`system|lodestar|retake|${JSON.stringify({ form: 0x01000803 })}`]);
    await expect(rowOf('Halja Wolf-Sister')).toContainText('queued');
    await expect(rowOf('Vulkus')).not.toContainText('queued');
    await expect(rowOf('Kelsa Iceheart')).not.toContainText('queued');

    // Retake the player only: Vulkus becomes queued, Kelsa stays untouched.
    await rowOf('Vulkus').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect.poll(async () => (await retakes()).length).toBe(2);
    await expect(rowOf('Vulkus')).toContainText('queued');
    await expect(rowOf('Kelsa Iceheart')).not.toContainText('queued');

    // Retake all still works and queues Kelsa too.
    await rowOf('Retake portraits').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect(rowOf('Kelsa Iceheart')).toContainText('queued');

    // Lock the player portrait: clears queued status, disables Retake, and survives Retake all.
    const locks = async () => (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|lock|'));
    await rowOf('Vulkus').getByRole('button', { name: 'Lock', exact: true }).click();
    await expect.poll(locks).toEqual([`system|lodestar|lock|${JSON.stringify({ form: 20, locked: true })}`]);
    await expect(rowOf('Vulkus')).toContainText('locked');
    await expect(rowOf('Vulkus').getByRole('button', { name: 'Locked', exact: true })).toBeVisible();
    await expect(rowOf('Vulkus').getByRole('button', { name: 'Retake', exact: true })).toBeDisabled();

    // Lock a follower too, then unlock the player so Retake becomes enabled again.
    await rowOf('Halja Wolf-Sister').getByRole('button', { name: 'Lock', exact: true }).click();
    await expect(rowOf('Halja Wolf-Sister')).toContainText('locked');
    await expect(rowOf('Halja Wolf-Sister').getByRole('button', { name: 'Retake', exact: true })).toBeDisabled();

    await rowOf('Vulkus').getByRole('button', { name: 'Locked', exact: true }).click();
    await expect(rowOf('Vulkus').getByRole('button', { name: 'Lock', exact: true })).toBeVisible();
    await expect(rowOf('Vulkus').getByRole('button', { name: 'Retake', exact: true })).toBeEnabled();

    // Retake all queues unlocked Vulkus but leaves locked Halja locked and unqueued.
    await rowOf('Retake portraits').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect(rowOf('Vulkus')).toContainText('queued');
    await expect(rowOf('Halja Wolf-Sister')).toContainText('locked');
    await expect(rowOf('Halja Wolf-Sister')).not.toContainText('queued');

    // Hiding the follower frame hides follower portrait rows while keeping Retake portraits and the player.
    await rowOf('Follower frame').getByRole('switch').click();
    await expect(rowOf('Vulkus')).toBeVisible();
    await expect(rowOf('Halja Wolf-Sister')).toHaveCount(0);
    await expect(rowOf('Kelsa Iceheart')).toHaveCount(0);
  });

  test('Lodestar Settings, HUD: Custom Portraits imports, locks, replaces, and unlocks on Retake', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    await stage.harness((h) => h.event('partyPortraits'));
    await page.getByRole('button', { name: 'HUD', exact: true }).click();
    await expect(word(page, 'Custom Portraits')).toBeVisible();

    // Open Custom Portraits screen from HUD -> Portraits.
    const rowOf = (name) => page.locator('.options .item', { hasText: name });
    await rowOf('Custom Portraits').getByRole('button', { name: 'Open', exact: true }).click();
    await expect(word(page, 'Select Portrait Image')).toBeVisible();
    await expect(word(page, 'Vulkus_Portrait.png')).toBeVisible();
    await expect(word(page, 'Halja_Winter.jpg')).toBeVisible();

    // Navigate into Followers subfolder and back up via breadcrumb.
    await page.locator('.folder-card', { hasText: 'Followers' }).click();
    await expect(word(page, 'Lydia_Whiterun.png')).toBeVisible();
    await page.locator('.crumb', { hasText: 'Pictures' }).click();
    await expect(word(page, 'Halja_Winter.jpg')).toBeVisible();

    // Select Halja Wolf-Sister, pick Halja_Winter.jpg, and import it.
    await page.locator('.char-row', { hasText: 'Halja Wolf-Sister' }).click();
    await page.locator('.image-card', { hasText: 'Halja_Winter.jpg' }).click();
    await expect(page.locator('.dock-dims')).toHaveText('1080×1440');
    await page.getByRole('button', { name: 'Import Portrait', exact: true }).click();
    await expect(page.locator('.notice')).toContainText('Imported custom portrait for Halja Wolf-Sister');
    await expect(page.locator('.char-row', { hasText: 'Halja Wolf-Sister' })).toContainText('Custom');

    // Return to Lodestar Settings -> HUD: Halja is marked Custom & locked, survives Retake all, and Retake unlocks her.
    await page.getByRole('button', { name: 'Back', exact: true }).click();
    await expect(word(page, 'Custom Portraits')).toBeVisible();
    await expect(rowOf('Halja Wolf-Sister')).toContainText('custom (locked');
    await rowOf('Retake portraits').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect(rowOf('Halja Wolf-Sister')).toContainText('custom (locked');
    await expect(rowOf('Halja Wolf-Sister')).not.toContainText('queued');

    // Clicking Retake on a custom locked portrait unlocks it and queues a fresh retake.
    await expect(rowOf('Halja Wolf-Sister').getByRole('button', { name: 'Retake', exact: true })).toBeEnabled();
    await rowOf('Halja Wolf-Sister').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect(rowOf('Halja Wolf-Sister')).toContainText('queued');
    await expect(rowOf('Halja Wolf-Sister')).not.toContainText('custom (locked');

    // Re-open Custom Portraits, import for player Vulkus, then click Retake directly inside Custom Portraits to unlock.
    await rowOf('Custom Portraits').getByRole('button', { name: 'Open', exact: true }).click();
    await expect(word(page, 'Vulkus_Portrait.png')).toBeVisible();
    await page.locator('.char-row', { hasText: 'Vulkus' }).click();
    await page.locator('.image-card', { hasText: 'Vulkus_Portrait.png' }).click();
    await page.getByRole('button', { name: 'Import Portrait', exact: true }).click();
    await expect(page.locator('.char-row', { hasText: 'Vulkus' })).toContainText('Custom');

    await page.locator('.dock').getByRole('button', { name: 'Retake', exact: true }).click();
    await expect(page.locator('.notice')).toContainText("Vulkus's portrait unlocked and queued for retake.");
    await expect(page.locator('.char-row', { hasText: 'Vulkus' })).toContainText('Queued');
    expect(stage.errors).toEqual([]);
  });

  // Every part of Lodestar the plugin describes, by the page it is on (the fixture's panel is the plugin's).
  const pagesOf = {
    General: ['Theme'],
    'Main Menu': ['Main menu'],
    HUD: ['Health, magicka and stamina', 'Active effects', 'Follower frame', 'Shout cooldown', 'Quest tracker'],
    Notifications: ['Notifications', 'Banners'],
    'Floating Bars': ['Nameplates'],
    'Target Cards': ['Target bar'],
    Crosshair: ['Crosshair and stealth', 'Activation prompt'],
    FastLoot: ['FastLoot'],
    Compass: ['Compass'],
    Dialogue: ['Dialogue', 'Subtitles'],
    'Loading Screens': ['Loading screens'],
    Items: ['Favorites menu', 'Inventory', 'Magic', 'Container', 'Barter', 'Gift', 'Crafting'],
    Character: ['Skills and perks', 'Level up', 'Character (RaceMenu)', 'Training'],
    Cheats: ['Mod Search', 'Item Search'],
    Map: ['Map'],
    'Other Menus': ['Message boxes', 'UIExtensions menus', 'Waiting and sleeping'],
    Widgets: ["HUD widgets in Lodestar's look"],
  };
  const lodestarUp = async (page) => {
    await toSystem(page);
    await press(page, ...times(3, 'KeyS'), 'KeyE');
    await expect(word(page, 'UI Scale')).toBeVisible();
  };
  const lodestarSets = async (stage) => (await systemSteps(stage)).filter((text) => text.startsWith('system|lodestar|set|{'));
  const setting = (section, key, value) => `system|lodestar|set|${JSON.stringify({ section, key, value })}`;

  test('Lodestar Settings: every part of Lodestar has its switch on a page, every one the Tab menu had but the Journal', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    const shown = [];
    for (const [name, parts] of Object.entries(pagesOf)) {
      await page.getByRole('button', { name, exact: true }).click();
      for (const part of parts) {
        await expect(page.locator('.options .item').getByText(part, { exact: true }), `${part} on ${name}`).toBeVisible();
        shown.push(part);
      }
    }
    const described = fixture.scenarios.typical.data.system.lodestar;
    const switches = described.filter((group) => group.fields[0]?.key === 'enabled').map((group) => group.title);
    expect(switches.filter((title) => !shown.includes(title)), 'a switch no page shows').toEqual([]);
    expect(described.some((group) => group.section === 'journal'), 'the Journal has no switch of its own').toBe(false);
    await expect(page.getByRole('switch', { name: 'Journal', exact: true })).toHaveCount(0);
  });

  test('Lodestar Settings: each change is sent as it is made, and the plugin keeps it', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    // Compass: Accept turns its switch off, the side keys on, and a side that is already there sends nothing.
    await page.getByRole('button', { name: 'Compass', exact: true }).click();
    const compass = page.getByRole('switch', { name: 'Compass', exact: true });
    await press(page, 'KeyE');
    await expect(compass).toHaveAttribute('aria-checked', 'false');
    await press(page, 'KeyA', 'KeyD', 'KeyD');
    await expect(compass).toHaveAttribute('aria-checked', 'true');
    expect(await lodestarSets(stage)).toEqual([setting('compass', 'enabled', false), setting('compass', 'enabled', true)]);
    expect((await notes(stage)).some((note) => note.includes('compass is switched off'))).toBe(true);

    // Notifications: a number moves a step each way, with its unit, and stops at its ends.
    await press(page, 'Tab');
    await page.getByRole('button', { name: 'Notifications', exact: true }).click();
    await press(page, 'KeyS', 'KeyD');
    await expect(word(page, '5,250 ms')).toBeVisible();
    await press(page, 'KeyA', 'KeyA');
    await expect(word(page, '4,750 ms')).toBeVisible();
    await press(page, ...times(6, 'KeyS'), 'KeyA', 'KeyA', ...times(20, 'KeyD'));
    await expect(word(page, '3')).toBeVisible();
    const sets = await lodestarSets(stage);
    expect(sets.slice(2, 5)).toEqual([setting('notifications', 'holdMs', 5250), setting('notifications', 'holdMs', 5000), setting('notifications', 'holdMs', 4750)]);
    expect(sets.at(-1)).toBe(setting('notifications', 'maxRows', 3));
    expect(sets.filter((text) => text.includes('maxRows'))).toHaveLength(4);

    // The answer is the panel with the change: the page shows it when it comes back.
    await press(page, 'Tab', 'Tab', 'KeyE');
    await page.getByRole('button', { name: 'Notifications', exact: true }).click();
    await expect(word(page, '4,750 ms')).toBeVisible();
  });

  test('Lodestar Settings: a choice goes round its list, and the hints follow the kind of setting', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    const hints = () => page.locator('.hints .label:visible').allTextContents();
    await press(page, 'KeyE');
    await expect.poll(hints).toContain('Change');
    await press(page, 'KeyS');
    await expect.poll(hints).toContain('Next');
    // Five themes ship. Accept goes round them, Lodestar to Regal, Obsidian, Frost, OStim and back, and each is set at
    // once: every page is sent it, this one too.
    const theme = () => page.evaluate(() => document.documentElement.dataset.theme ?? 'skyrim');
    for (const [label, id] of [['Regal', 'regal'], ['Obsidian', 'obsidian'], ['Frost', 'frost'], ['OStim', 'ostim'], ['Lodestar', 'skyrim']]) {
      await press(page, 'KeyE');
      await expect(page.locator('.choice .value').first()).toHaveText(label);
      await expect.poll(theme).toBe(id);
    }
    // Left goes back the other way, from Lodestar round to OStim.
    await press(page, 'KeyA');
    await expect.poll(theme).toBe('ostim');
    expect(await lodestarSets(stage)).toEqual(['regal', 'obsidian', 'frost', 'ostim', 'skyrim', 'ostim'].map((id) => setting('core', 'theme', id)));
    // A new UI scale keeps the theme.
    await press(page, 'KeyW', 'KeyD');
    await expect(word(page, '85%')).toBeVisible();
    await expect.poll(theme).toBe('ostim');
    await press(page, 'KeyA', 'KeyS');
    // Under the theme, the entry that opens the arrange view.
    await press(page, 'KeyS');
    await expect.poll(hints).toContain('Arrange');
    await press(page, 'Tab', ...times(16, 'KeyS'), 'KeyE');
    await expect(word(page, "HUD widgets in Lodestar's look")).toBeVisible();
    await expect.poll(hints).toContain('Turn off');
  });

  test('Lodestar Settings: each section is its own page; switching sections shows only that section and options stay within it', async ({ page }) => {
    await openStage(page, 'journal', 'typical');
    await lodestarUp(page);
    // Only the active section's page is rendered in the right pane.
    await expect(page.locator('.options .block')).toHaveCount(1);
    await expect(page.locator('.options .block .name')).toHaveText('General');
    await expect(word(page, 'UI Scale')).toBeVisible();
    await expect(page.locator('.options').getByText('FastLoot', { exact: true })).toHaveCount(0);

    // Down the section list to Items: the right pane switches to Items alone.
    await press(page, ...times(11, 'KeyS'));
    await expect(page.locator('.page.selected')).toHaveText('Items');
    await expect(page.locator('.options .block')).toHaveCount(1);
    await expect(page.locator('.options .block .name')).toHaveText('Items');
    await expect(word(page, 'UI Scale')).toHaveCount(0);
    await expect(word(page, 'Favorites menu')).toBeVisible();

    // One more: switches to Character.
    await press(page, 'KeyS');
    await expect(page.locator('.page.selected')).toHaveText('Character');
    await expect(page.locator('.options .block .name')).toHaveText('Character');
    await expect(word(page, 'Skills and perks')).toBeVisible();

    // A click on Crosshair switches straight to Crosshair and puts the keys on its first setting.
    await page.getByRole('button', { name: 'Crosshair', exact: true }).click();
    await expect(page.locator('.options .block .name')).toHaveText('Crosshair');
    await expect(page.locator('.options .field.selected')).toContainText('Crosshair and stealth');
    // Stepping down wraps inside Crosshair without spilling into FastLoot.
    await press(page, 'KeyS', 'KeyS');
    await expect(page.locator('.options .block .name')).toHaveText('Crosshair');
    await expect(page.locator('.options .field.selected')).toContainText('Crosshair and stealth');
    await expect(page.locator('.options').getByText('FastLoot', { exact: true })).toHaveCount(0);
  });

  test('secondary menu navigation: clicking another System entry switches directly without Tab or Escape', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    const rail = page.getByRole('listbox', { name: 'System' });
    const entry = (name) => rail.getByRole('option', { name, exact: true });

    // Hovering another entry while Load is open leaves Load highlighted until clicked.
    await entry('Settings').hover();
    await expect(rail.locator('[aria-selected="true"]')).toHaveText('Load');

    // Clicking Settings from Load stops the save list and opens Settings directly.
    await entry('Settings').click();
    await expect(word(page, 'Gameplay')).toBeVisible();
    await expect(rail.locator('[aria-selected="true"]')).toHaveText('Settings');

    // Open a Skyrim Settings category, then click Lodestar Settings directly: saves Skyrim settings first, then opens Lodestar Settings.
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Survival Mode')).toBeVisible();
    await entry('Lodestar Settings').click();
    await expect(word(page, 'UI Scale')).toBeVisible({ timeout: 5000 });
    await expect(rail.locator('[aria-selected="true"]')).toHaveText('Lodestar Settings');

    // Click Controls directly from Lodestar Settings, then Quit directly from Controls.
    await entry('Controls').click();
    await expect(word(page, 'Ready/Sheathe')).toBeVisible();
    await entry('Quit').click();
    await expect(word(page, 'Main Menu')).toBeVisible();
    await expect(word(page, 'Desktop')).toBeVisible();

    const sent = await systemSteps(stage);
    expect(sent).toContain('system|stop');
    expect(sent).toContain('system|settings|open');
    expect(sent).toContain('system|settings|save');
    expect(sent).toContain('system|lodestar|open');
    expect(sent).toContain('system|controls|list');
    expect(sent).toContain('system|quitlist');
  });

  test('Lodestar Settings, stress: a part no page names is on Other Menus, a setting with no value takes no keys, and the lists scroll', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'stress');
    await page.setViewportSize({ width: 1280, height: 720 });
    await lodestarUp(page);
    // Down the pages to Widgets, the last: the list keeps it in view.
    await press(page, ...times(17, 'KeyS'));
    await expect(page.getByRole('button', { name: 'Widgets', exact: true })).toBeInViewport();
    await press(page, 'KeyW', 'KeyW', 'KeyE');
    await expect(page.getByText(/A part of Lodestar added by a plugin no page knows/)).toBeVisible();
    await expect(word(page, '25,000 units')).toBeVisible();
    await press(page, ...times(4, 'KeyS'), 'KeyD', 'KeyE');
    expect(await lodestarSets(stage)).toEqual([]);
    await press(page, 'KeyS', 'KeyD');
    expect(await lodestarSets(stage)).toEqual([setting('modded', 'distance', 25500)]);
    const spill = await page.evaluate(() => {
      const list = document.querySelector('.options .list').getBoundingClientRect();
      return [...document.querySelectorAll('.options .list .field, .options .list .field .label')]
        .map((element) => element.getBoundingClientRect())
        .filter((box) => box.left < list.left - 1 || box.right > list.right + 1).length;
    });
    expect(spill, 'no setting is wider than the list').toBe(0);
  });

  test('Lodestar Settings: the shortcuts rail shows a scrollbar when overflowing and responds to wheel and track clicks', async ({ page }) => {
    await openStage(page, 'journal', 'stress');
    await page.setViewportSize({ width: 1280, height: 720 });
    await lodestarUp(page);

    const bar = page.locator('.pages .window > .bar');
    await expect(bar).toBeVisible();
    const scrollTop = () => page.evaluate(() => document.querySelector('.pages .rows').scrollTop);
    expect(await scrollTop()).toBe(0);

    // Wheel over the shortcuts moves the list without changing the options selection.
    const rowsBox = await page.locator('.pages .rows').boundingBox();
    await page.mouse.move(rowsBox.x + rowsBox.width / 2, rowsBox.y + rowsBox.height / 2);
    await page.mouse.wheel(0, 120);
    await expect.poll(scrollTop).toBeGreaterThan(0);

    // Clicking the foot of the scrollbar track brings the last section (Widgets) into view.
    const barBox = await bar.boundingBox();
    await page.mouse.click(barBox.x + barBox.width / 2, barBox.y + barBox.height - 4);
    await expect(page.getByRole('button', { name: 'Widgets', exact: true })).toBeInViewport();
  });

  test("the mod configuration panel is the game's own Journal's: the page asks for it and goes", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toSystem(page);
    await press(page, ...times(4, 'KeyS'), 'KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await systemSteps(stage)).toEqual(['system|mcm']);
    expect((await notes(stage)).some((note) => note.includes("the game's own Journal is shown from here on"))).toBe(true);
  });

  test("a movie Lodestar does not know: saves, settings, controls and help are the game's menu", async ({ page }) => {
    const stage = await openStage(page, 'journal', 'gamesOwn');
    await systemUp(page);
    await expect(page.getByText("Game's menu")).toHaveCount(6);
    expect((await updates(stage))[0]).toEqual({
      hello: true,
      entries: [
        { id: 'save', disabled: false, game: true },
        { id: 'load', disabled: false, game: true },
        { id: 'settings', disabled: false, game: true },
        { id: 'lodestar', disabled: false, game: false },
        { id: 'mcm', disabled: false, game: true },
        { id: 'controls', disabled: false, game: true },
        { id: 'help', disabled: false, game: true },
        { id: 'about', disabled: false, game: false },
        { id: 'quit', disabled: false, game: false },
      ],
      asked: -1,
      mayLoad: -1,
      version: '0.94.0',
      menu: 1,
      tab: 'system',
    });
    await press(page, 'KeyS', 'KeyS', 'KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['system|open', 'system|game']);
  });

  test('with the tabs shut the Journal stays on System, and what the game has shut cannot be chosen until it opens', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'tabsDisabled');
    await systemUp(page);
    expect((await shows(stage))[0].state).toEqual({ tab: 2, tabsDisabled: true, closeKeys: ['KeyJ'] });
    await expect(page.getByText('Not now')).toBeVisible();
    await press(page, 'Digit1', 'Digit2', 'KeyE');
    await tap(stage, 'leftShoulder', 'rightShoulder', 'south');
    await systemUp(page);
    expect(await said(stage)).toEqual(['system|open']);
    // The game opens saving again, and tells the page.
    await stage.harness((h) => h.event('saveShut'));
    await expect(page.getByText('Not now')).toHaveCount(0);
    expect((await updates(stage)).at(-1).entries[0]).toEqual({ id: 'save', disabled: false, game: false });
    await page.keyboard.press('KeyE');
    await expect(word(page, 'New save')).toBeVisible();
    expect(await steps(stage)).toEqual(['system|open', 'system|saves|save']);
  });

  test('a quest added or moved on shows the next time the quests are asked for', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await questsUp(page);
    await stage.harness((h) => h.event('objectiveCompleted'));
    await stage.harness((h) => h.event('questAdded'));
    await expect(page.getByText('Diplomatic Immunity')).toHaveCount(0);
    expect(await said(stage), 'the plugin pushes nothing').toEqual(['quests|open', 'quests|select|2']);
    expect((await updates(stage)).length).toBe(2);
    await page.keyboard.press('Digit2');
    await statsUp(page);
    await page.keyboard.press('Digit1');
    await questsUp(page);
    await expect(word(page, 'Diplomatic Immunity')).toBeVisible();
    // Loud and Clear is still the quest selected, one row further down; A Blade in the Dark has moved on.
    expect((await said(stage)).at(-1)).toBe('quests|select|3');
    await press(page, 'KeyW', 'KeyW');
    await expect(word(page, 'Talk to Delphine')).toBeVisible();
    // The objective done is folded away with the others done, and shows once they are unfolded.
    await expect(page.getByRole('button', { name: /Kill the dragon Sahloknir/ })).toHaveCount(0);
    await page.getByRole('button', { name: /Completed objectives/ }).click();
    await expect(page.getByRole('button', { name: /Kill the dragon Sahloknir/ })).toBeVisible();
  });

  test('an autosave the game makes is in the list the next time it is asked for', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'typical');
    await toLoad(page);
    await expect(word(page, 'Breezehome')).toHaveCount(1);
    await page.keyboard.press('Tab');
    await stage.harness((h) => h.event('saveAppeared'));
    await page.keyboard.press('KeyE');
    await expect(word(page, 'Breezehome')).toHaveCount(2);
    expect(await systemSteps(stage)).toEqual(['system|saves|load', 'system|stop', 'system|saves|load']);
  });

  test('the UI scale makes what is in the plates smaller, not the plates: they stand where they do at full size', async ({ page }) => {
    // At 1920 by 1080, where the frame's lengths are whole pixels: a unit of the frame is a pixel.
    const box = (selector) => page.locator(selector).evaluate((el) => ['left', 'top', 'width', 'height'].map((side) => Math.round(el.getBoundingClientRect()[side])));
    for (const scale of [1, 0.8]) {
      await openStage(page, 'journal', 'typical', { scale });
      await questsUp(page);
      // Once the menu has risen into place.
      await expect.poll(() => box('.sheet'), `the sheet at a scale of ${scale}`).toEqual([96, 162, 1728, 815]);
      expect(await box('.titles')).toEqual([96, 162, 640, 815]);
      expect(await box('.detail')).toEqual([764, 162, 1060, 815]);
      // What is in them: an objective's row is 50 units of the scale.
      const row = await page.locator('.objective').first().evaluate((el) => parseFloat(getComputedStyle(el).minHeight));
      expect(row).toBeCloseTo(50 * scale, 1);
    }
  });

  test('a new game: no quests and nothing to do with them, a category with no stats, a first save', async ({ page }) => {
    const stage = await openStage(page, 'journal', 'empty');
    await expect(page.getByText('No active quests.')).toBeVisible();
    expect((await shows(stage))[0].state).toEqual({ tab: 0, tabsDisabled: false, closeKeys: [] });
    await press(page, 'KeyS', 'KeyE', 'KeyD', 'KeyM', 'PageDown', 'KeyJ');
    await tap(stage, 'dpadDown', 'south', 'west');
    expect(await said(stage)).toEqual(['quests|open']);
    await page.keyboard.press('Digit2');
    await statsUp(page);
    await expect(word(page, 'Prisoner')).toBeVisible();
    await press(page, 'KeyS', 'KeyS', 'KeyS');
    await expect(page.getByText('Nothing counted here.')).toBeVisible();
    // The first quest starts.
    await stage.harness((h) => h.event('questAdded'));
    await page.keyboard.press('Digit1');
    await expect(page.getByText('Make your way to the Keep')).toBeVisible();
    await toSystem(page);
    await expect(page.getByText('Mod Configuration')).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await expect(word(page, 'New save')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['quests|open', 'tab|1', 'stats|list', 'tab|0', 'quests|open', 'quests|select|0', 'tab|2', 'system|open', 'system|saves|save', 'system|save|0']);
    expect((await notes(stage)).some((note) => note.startsWith("the game saves a new game as 'Save1_A0B1C2D3_"))).toBe(true);
    expect(stage.errors).toEqual([]);
  });
});
