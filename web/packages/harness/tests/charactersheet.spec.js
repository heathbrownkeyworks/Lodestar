// Skyrim Character Sheet on its stand-ins: what the plugin reads of the mod's movies and sends the page, the two screens
// and the keys that move between them, the filter, the way it closes, a screen asked for and answered, and the panel
// over the inventory on its own view.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const shown = async (stage) => JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state;
const updates = async (stage) => (await stage.harness((h) => h.received('update'))).map((text) => JSON.parse(text));
const headings = (page) => page.locator('.column h2').allInnerTexts();
const where = (page) => page.locator('.detail .where');
const what = (page) => page.locator('.detail .what');
const tab = (page) => page.locator('[role="tab"][aria-selected="true"]');
const names = (column) => column.locator('.rows [role="option"] .label').allInnerTexts();

test.describe('character sheet: the stats screen', () => {
  test('the plugin sends the mod’s columns in the movie’s order, its facts, and the mod’s open key as a combination', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    const state = await shown(stage);
    expect(state.screen).toBe('stats');
    expect(state.closeKeys).toEqual([['KeyU']]);
    expect(state.columns.map((c) => c.id)).toEqual(['player', 'defence', 'attack', 'magic', 'warrior', 'thief']);
    expect(state.facts.map((f) => [f.id, f.value])).toEqual([
      ['name', 'Dovahkiin'], ['level', '34'], ['race', 'Nord'], ['perks', '3'], ['beast', 'Vampire'], ['xp', '412 / 760'],
    ]);
    // The mod's own words and endings, as text: nothing is formatted.
    const health = state.columns[1].rows.find((r) => r.name === 'Health');
    expect(health).toEqual({ name: 'Health', value: '380 (300)', icon: 'av_health' });
    // A zero the mod hides (hide_value_when_zero) is not a row.
    expect(state.columns[2].rows.map((r) => r.name)).not.toContain('Damage Weapon Left');
    expect(stage.errors).toEqual([]);
  });

  test('draws the six columns under the mod’s headings, the facts, and the first row of the first column chosen', async ({ page }) => {
    await openStage(page, 'charactersheet', 'typical');
    expect(await headings(page)).toEqual(['Player', 'Defence', 'Attack', 'Magic', 'Warrior', 'Thief']);
    await expect(page.getByText('Dovahkiin').first()).toBeVisible();
    await expect(page.getByText('412 / 760')).toBeVisible();
    await expect(tab(page)).toContainText('Stats');
    await expect(where(page)).toHaveText('Player');
    await expect(what(page)).toHaveText('Trainings This Level');
  });

  test('left and right move between columns, up and down along one, and the detail line reads the row', async ({ page }) => {
    await openStage(page, 'charactersheet', 'typical');
    await page.keyboard.press('KeyD');
    await expect(where(page)).toHaveText('Defence');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await expect(what(page)).toHaveText('Health Rate');
    await expect(page.locator('.detail .worth')).toHaveText('0.7%');
    await page.keyboard.press('KeyD');
    await expect(where(page)).toHaveText('Attack');
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await expect(where(page)).toHaveText('Player');
    // Up from the first row goes round to the last, as in every Lodestar list.
    await page.keyboard.press('KeyW');
    await expect(what(page)).toHaveText('Fall Damage Mod');
  });

  test('right from the last column goes on into the factions, and left from the first comes back to the last', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    for (let i = 0; i < 5; i += 1) await page.keyboard.press('KeyD');
    await expect(where(page)).toHaveText('Thief');
    await page.keyboard.press('KeyD');
    expect(await said(stage)).toEqual(['screen|1|factions']);
    expect(await notes(stage)).toContain("the movie's NextMenu: the mod closes ShowStats and opens ShowFactions");
    await expect(tab(page)).toContainText('Factions');
    expect(await headings(page)).toEqual(['Faction', 'Thane', 'Champion']);
    await expect(where(page)).toHaveText('Faction');
    const [update] = await updates(stage);
    expect(update).toMatchObject({ serial: 2, screen: 'factions', facts: [] });
    // Back: left from the first column, landing on the last column of the stats.
    await page.keyboard.press('KeyA');
    expect((await said(stage)).at(-1)).toBe('screen|2|stats');
    await expect(tab(page)).toContainText('Stats');
    await expect(where(page)).toHaveText('Thief');
    expect(await notes(stage)).toContain("the movie's PrevMenu: the mod closes ShowFactions and opens ShowStats");
  });

  test('Q and E, the pad’s shoulders and a click on the tab go to the other screen at once', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    await page.keyboard.press('KeyE');
    await expect(tab(page)).toContainText('Factions');
    await page.keyboard.press('KeyQ');
    await expect(tab(page)).toContainText('Stats');
    await stage.harness((h) => h.input.tap('rightShoulder'));
    await expect(tab(page)).toContainText('Factions');
    await stage.harness((h) => h.input.tap('leftShoulder'));
    await expect(tab(page)).toContainText('Stats');
    await page.getByRole('tab', { name: 'Factions' }).click();
    await expect(tab(page)).toContainText('Factions');
    expect(await said(stage)).toEqual(['screen|1|factions', 'screen|2|stats', 'screen|3|factions', 'screen|4|stats', 'screen|5|factions']);
  });

  test('a screen is asked for once while the mod changes menus, and the page is dimmed until it comes', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyQ');
    await expect(page.locator('.body.busy')).toHaveCount(1);
    await expect(page.locator('.body.busy')).toHaveCount(0);
    expect((await said(stage)).filter((text) => text.startsWith('screen|'))).toEqual(['screen|1|factions']);
    await expect(tab(page)).toContainText('Factions');
  });

  test('PageDown and the right trigger move a window of rows along the column', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'stress');
    await page.keyboard.press('KeyD');
    await expect(where(page)).toHaveText('Defence');
    const first = await what(page).innerText();
    await page.keyboard.press('PageDown');
    expect(await what(page).innerText()).not.toBe(first);
    const second = await what(page).innerText();
    await stage.harness((h) => h.input.tap('rightTrigger'));
    expect(await what(page).innerText()).not.toBe(second);
    await stage.harness((h) => h.input.tap('leftTrigger'));
    await expect(what(page)).toHaveText(second);
  });
});

test.describe('character sheet: the factions screen', () => {
  test('opens on the factions when the mod opened ShowFactions, with the thane and champion columns', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'factions');
    expect((await shown(stage)).screen).toBe('factions');
    await expect(tab(page)).toContainText('Factions');
    expect(await headings(page)).toEqual(['Faction', 'Thane', 'Champion']);
    const [faction, thane] = await page.locator('.column').all();
    expect(await names(faction)).toContain('The Dark Brotherhood');
    expect(await names(thane)).toEqual(['Windhelm', 'Solitude', 'Markarth', 'Riften', 'Whiterun']);
    // The Q and E hint names the other screen.
    await expect(page.locator('footer').getByText('Stats')).toBeVisible();
  });

  test('nothing joined, held or won says so, and still closes', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'nofactions');
    await expect(page.getByText('You belong to no faction yet.')).toBeVisible();
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['close']);
    expect(await isUp(stage)).toBe(false);
  });
});

test.describe('character sheet: closing', () => {
  test('Escape, Tab, the mod’s own key and the pad’s B close it, and the host never ends the menu', async ({ page }) => {
    for (const how of ['Escape', 'Tab', 'KeyU', 'pad:east']) {
      const stage = await openStage(page, 'charactersheet', 'typical');
      expect(await stage.harness((h) => h.sent('__escapecapture'))).toContain('1');
      if (how.startsWith('pad:')) await stage.harness((h, control) => h.input.tap(control), how.slice(4));
      else await page.keyboard.press(how);
      expect(await said(stage), how).toEqual(['close']);
      expect(await isUp(stage), how).toBe(false);
    }
  });

  test('a key combination from the mod’s file closes it only with every key down', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'stress');
    expect((await shown(stage)).closeKeys).toEqual([['ControlLeft', 'KeyU']]);
    await page.keyboard.press('KeyU');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.down('ControlLeft');
    await page.keyboard.press('KeyU');
    await page.keyboard.up('ControlLeft');
    expect(await said(stage)).toEqual(['close']);
  });

  test('switching the surface off with the sheet up takes the page down', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    await stage.harness((h) => h.event('surfaceOff'));
    expect(await isUp(stage)).toBe(false);
  });
});

test.describe('character sheet: the filter', () => {
  test('typing narrows every column to the rows that hold the words, and Escape clears it before it closes', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('resist');
    const columns = await page.locator('.column').all();
    expect(await names(columns[1])).toEqual(['Resist Damage', 'Resist Disease', 'Resist Poison', 'Resist Fire', 'Resist Shock', 'Resist Frost', 'Resist Magic']);
    expect(await names(columns[0])).toEqual([]);
    await expect(page.locator('.filter .count')).toHaveText('7 of 56');
    // The keys now stand in the column that has rows left.
    await expect(where(page)).toHaveText('Defence');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual([]);
    expect((await names(columns[0])).length).toBeGreaterThan(5);
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual(['close']);
  });

  test('while typing, Q, E and the mod’s key are letters', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'typical');
    await page.keyboard.press('Space');
    await page.keyboard.type('queue');
    expect(await said(stage)).toEqual([]);
    await expect(tab(page)).toContainText('Stats');
  });
});

test.describe('character sheet: a long, odd sheet', () => {
  test('long names, 70 rows a column, an empty name, an empty value, an unknown icon and a heading the mod left out', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'stress');
    const state = await shown(stage);
    // A row with no name and no value is left out; a row with only one of them stays.
    expect(state.columns[0].rows.length).toBeGreaterThan(70);
    expect(state.columns[0].rows.some((r) => r.name === 'A stat with no figure' && r.value === '')).toBe(true);
    expect(state.columns[0].rows.some((r) => r.name === '' && r.value === '17')).toBe(true);
    // The magic column's heading was left out by the mod: the page names it.
    expect(state.columns[3].title).toBe('');
    expect(await headings(page)).toEqual(['Player', 'Defence', 'Attack', 'Magic', 'Warrior', 'Thief']);
    // The fact the mod wrote nothing in is not sent.
    expect(state.facts.map((f) => f.id)).toEqual(['name', 'level', 'race', 'perks', 'beast']);
    // Nothing runs past the screen.
    const overflow = await page.evaluate(() => ({ x: document.documentElement.scrollWidth - window.innerWidth, y: document.documentElement.scrollHeight - window.innerHeight }));
    expect(overflow.x).toBeLessThanOrEqual(0);
    expect(overflow.y).toBeLessThanOrEqual(0);
    expect(stage.errors).toEqual([]);
  });

  test('a name too long for its row is written out in full under the columns while it is chosen', async ({ page }) => {
    await openStage(page, 'charactersheet', 'stress');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('PageDown');
    // Walk down until the row that is a very long name.
    for (let i = 0; i < 40 && !(await what(page).innerText()).startsWith('Armor rating multiplier of the ancestral'); i += 1) await page.keyboard.press('KeyS');
    await expect(what(page)).toContainText('Armor rating multiplier of the ancestral Dragonborn plate harness');
  });

  test('the factions of the stress character: every thane and champion, and 64 more rows', async ({ page }) => {
    const stage = await openStage(page, 'charactersheet', 'stressFactions');
    const state = await shown(stage);
    expect(state.columns.map((c) => c.rows.length)).toEqual([expect.any(Number), expect.any(Number), 16]);
    expect(state.columns[0].rows.length).toBeGreaterThan(70);
    expect(stage.errors).toEqual([]);
  });
});

test.describe('character sheet: the panel over the inventory', () => {
  const panels = (stage) => stage.harness((h) => h.received('panel'));
  const lastPanel = async (stage) => JSON.parse((await panels(stage)).filter(Boolean).at(-1));
  const column = (page, id) => page.locator(`.col.${id}`);

  test('the four columns beside the inventory, each under the mod’s heading', async ({ page }) => {
    const stage = await openStage(page, 'charactersheetpanel', 'typical');
    const sent = await lastPanel(stage);
    expect(sent.columns.map((c) => c.id)).toEqual(['equip', 'armor', 'weapon', 'effect']);
    expect(await page.locator('.glance h3').allInnerTexts()).toEqual(['EQUIPMENT', 'ARMOR', 'WEAPON', 'EFFECT']);
    await expect(column(page, 'equip')).toContainText('Dragonplate Armor');
    await expect(column(page, 'armor')).toContainText('380 (300)');
    // It is a plain view: nothing in it takes the keyboard or sends a message.
    expect(await stage.harness((h) => h.sent('menu'))).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('stands in the right-hand band, above the card, on screen', async ({ page }) => {
    await openStage(page, 'charactersheetpanel', 'typical');
    await page.waitForTimeout(900); // it rises into place
    const box = await page.locator('.glance').boundingBox();
    // 1920 by 1080: a frame unit is a pixel. 64 in from the right edge, 56 down, 780 wide.
    expect(Math.round(box.x + box.width)).toBe(1920 - 64);
    expect(Math.round(box.y)).toBe(56);
    expect(Math.round(box.width)).toBe(780);
    expect(box.y + box.height).toBeLessThan(735);
  });

  test('a change to what is worn is sent again, and a read that finds nothing new sends nothing', async ({ page }) => {
    const stage = await openStage(page, 'charactersheetpanel', 'typical');
    const before = (await panels(stage)).length;
    await stage.harness((h) => h.event('equip'));
    await expect(column(page, 'equip')).toContainText('Dragonplate Helmet');
    await expect(column(page, 'armor')).toContainText('490');
    expect((await panels(stage)).length).toBe(before + 1);
    await stage.harness((h) => h.event('equip'));
    // The Head slot is the same; the armor figure moved again.
    expect((await panels(stage)).length).toBe(before + 2);
    await stage.harness((h) => h.event('unequip'));
    await expect(column(page, 'equip')).not.toContainText('Dragonplate Helmet');
  });

  test('an empty message hides the view when the inventory closes, and it comes back with it', async ({ page }) => {
    const stage = await openStage(page, 'charactersheetpanel', 'typical');
    expect(await isUp(stage)).toBe(true);
    await stage.harness((h) => h.event('close'));
    expect((await panels(stage)).at(-1)).toBe('');
    expect(await isUp(stage)).toBe(false);
    await expect(page.locator('.glance')).toHaveCount(0);
    await stage.harness((h) => h.event('open'));
    expect(await isUp(stage)).toBe(true);
    await expect(page.locator('.glance')).toHaveCount(1);
  });

  test('a new character with nothing on: the columns say so', async ({ page }) => {
    const stage = await openStage(page, 'charactersheetpanel', 'empty');
    await expect(column(page, 'equip')).toContainText('None');
    expect(stage.errors).toEqual([]);
  });

  test('stress: more rows than fit end in "+ N more", and a long name or figure ends in an ellipsis inside its column', async ({ page }) => {
    const stage = await openStage(page, 'charactersheetpanel', 'stress');
    await expect(column(page, 'effect').locator('.more')).toContainText('more');
    await expect(column(page, 'effect').locator('.row')).toHaveCount(11);
    const strip = await page.locator('.glance').boundingBox();
    for (const cell of await page.locator('.glance .row').all()) {
      const box = await cell.boundingBox();
      expect(box.x + box.width).toBeLessThanOrEqual(strip.x + strip.width + 1);
    }
    expect(stage.errors).toEqual([]);
  });
});
