// The magic menu on the stage: what the page says to the game for each thing the player does, on the keyboard
// and on the pad, and what it shows of the game's answers. Spells are found by what the page tells the game is
// selected, never by where the page draws them.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// The game's lists, as the fixture has them: the abilities in them too, which the plugin does not send.
const fixture = JSON.parse(readFileSync(new URL('../fixtures/magic.json', import.meta.url), 'utf8'));

// The game's flag for the active effects' category.
const ACTIVE_EFFECTS = 0x100;

// What the game last listed for the page.
const listed = (stage) =>
  stage.harness((h) => {
    const updates = h.received('update');
    for (let at = updates.length - 1; at >= 0; at -= 1) {
      const { items } = JSON.parse(updates[at]);
      if (items) return items;
    }
    return null;
  });

// What the page last told the game is selected, as the game listed it (or as in `rows`, a list already in
// hand). Null when nothing is.
async function selected(stage, rows) {
  const index = await stage.harness((h) => Number(h.sent('menu').findLast((text) => text.startsWith('select|'))?.slice(7) ?? -1));
  return (rows ?? (await listed(stage)))?.find((row) => row.index === index) ?? null;
}

const named = async (stage, text) => (await listed(stage)).find((row) => row.text === text);

// What the page has said besides asking for the list and telling its selection.
const acts = async (stage) => (await said(stage)).filter((text) => text !== 'items' && !text.startsWith('select|'));

// Clicks a row where it is drawn. Playwright's own click scrolls what it clicks into view, which moves the list
// under the pointer as nothing in the game does.
async function clickRow(page, text, button = 'left') {
  const box = await page.getByRole('listbox').getByText(text, { exact: true }).boundingBox();
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2, { button });
}

// The menu, once the page has the list and has told the game its selection.
async function open(page, scenario) {
  const stage = await openStage(page, 'magic', scenario);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

// The categories, and one of them.
const kinds = (page) => page.locator('.kinds [role=tab]');
const tab = (page, name) => page.getByRole('tab', { name, exact: true });

// What the page shows in the category shown, as the game listed it: from the first entry down to the last, as
// the page tells the game each is selected.
async function shown(page, stage) {
  const rows = await listed(stage);
  const seen = [];
  for (let step = 0; step < 200; step += 1) {
    const row = await selected(stage, rows);
    if (!row || seen.includes(row)) break;
    seen.push(row);
    await page.keyboard.press('KeyS');
  }
  return seen;
}

const names = (rows) => rows.map((row) => row.text).sort();

// Steps down the list until the named entry is selected, and returns it.
async function goTo(page, stage, text) {
  for (let step = 0; step < 200; step += 1) {
    const row = await selected(stage);
    if (row?.text === text) return row;
    await page.keyboard.press('KeyS');
  }
  throw new Error(`"${text}" was never selected`);
}

test.describe('magic', () => {
  test('the page asks for the list as it comes up and tells the game what is selected', async ({ page }) => {
    const stage = await open(page, 'typical');
    const row = await selected(stage);
    expect(await said(stage)).toEqual(['items', `select|${row.index}`]);
    expect(await listed(stage)).toHaveLength(47);
    // The game's list has no count, value, weight or owner for a spell.
    expect(Object.keys(row).sort()).toEqual(['enabled', 'equipState', 'favorite', 'filter', 'index', 'text', 'type']);
    await expect(page.getByText(row.text).first()).toBeVisible();
    const card = await stage.harness((h) => JSON.parse(h.received('update').at(-1)));
    expect(card.of).toBe(row.index);
    expect(card.card.name).toBe(row.text);
  });

  test("the page is sent what the game's own menu shows: no ability, nothing without a name", async ({ page }) => {
    const stage = await open(page, 'typical');
    const game = fixture.scenarios.typical.data.items;
    const rows = await listed(stage);
    // The game lists the abilities with the spells, under no category.
    const unseen = game.filter((item) => !item.filter || !item.text);
    expect(unseen.map((item) => item.text)).toEqual(['', 'Resist Frost', 'Combat Heal Rate', '1stPCheckSpell', 'Hunger Controller Spell', 'Swim Check Spell', 'XP Controller Ability', 'Footsteps - Player', '']);
    expect(rows).toHaveLength(game.length - unseen.length);
    for (const row of rows) {
      expect(row.filter).not.toBe(0);
      expect(row.text).not.toBe('');
      expect(game[row.index].text, "an entry keeps its place in the game's list").toBe(row.text);
    }
    for (const text of ['Combat Heal Rate', '1stPCheckSpell', 'Hunger Controller Spell', 'Swim Check Spell', 'XP Controller Ability', 'Footsteps - Player']) {
      await expect(page.getByText(text)).toHaveCount(0);
    }
  });

  test('All is every spell, power and shout the player knows, and not the active effects', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(kinds(page)).toHaveText(['All', 'Favorites', 'Alteration', 'Illusion', 'Destruction', 'Conjuration', 'Restoration', 'Shouts', 'Powers', 'Effects']);
    await expect(tab(page, 'All')).toHaveAttribute('aria-selected', 'true');
    const rows = await listed(stage);
    const all = await shown(page, stage);
    expect(names(all)).toEqual(names(rows.filter((row) => !(row.filter & ACTIVE_EFFECTS))));
    expect(all).toHaveLength(40);
    const texts = all.map((row) => row.text);
    // Of five schools; the race's power, a DLC's and a mod's; the shouts, one with no word unlocked.
    for (const text of ['Candlelight', 'Calm', 'Fireball', 'Bound Sword', 'Healing', 'Battle Cry', 'Summon Arvak', 'Horde: Follow', 'Unrelenting Force', 'Throw Voice']) {
      expect(texts).toContain(text);
    }
    for (const text of ['Blessing of Talos', 'Resist Frost', 'Agent of Mara']) expect(texts).not.toContain(text);
    expect(stage.errors).toEqual([]);
  });

  test('each category lists its own: the schools, the favorites, shouts, powers and the active effects', async ({ page }) => {
    const stage = await open(page, 'typical');
    const rows = await listed(stage);
    const flags = { Favorites: 0x1, Alteration: 0x2, Illusion: 0x4, Destruction: 0x8, Conjuration: 0x10, Restoration: 0x20, Shouts: 0x40, Powers: 0x80, Effects: ACTIVE_EFFECTS };
    const lists = {};
    for (const [name, flag] of Object.entries(flags)) {
      await tab(page, name).click();
      await expect(tab(page, name)).toHaveAttribute('aria-selected', 'true');
      const rowsIn = await shown(page, stage);
      expect(names(rowsIn), name).toEqual(names(rows.filter((row) => row.filter & flag)));
      lists[name] = names(rowsIn);
    }
    expect(lists.Alteration).toHaveLength(6);
    expect(lists.Illusion).toHaveLength(5);
    expect(lists.Destruction).toHaveLength(8);
    expect(lists.Conjuration).toHaveLength(6);
    expect(lists.Restoration).toHaveLength(6);
    expect(lists.Favorites).toEqual(['Conjure Flame Atronach', 'Firebolt', 'Flames', 'Healing', 'Unrelenting Force']);
    expect(lists.Shouts).toEqual(['Become Ethereal', 'Clear Skies', 'Fire Breath', 'Throw Voice', 'Unrelenting Force', 'Whirlwind Sprint']);
    expect(lists.Powers).toEqual(['Battle Cry', 'Horde: Follow', 'Summon Arvak']);
    // The effects the game lists, but for the one with no name.
    expect(lists.Effects).toEqual(['Agent of Mara', 'Blessing of Talos', 'Fortify Health', 'Resist Frost', 'Rockjoint', 'The Warrior Stone', 'Well Rested']);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test("a new character: the spells and the power in All, the race's ability nowhere, its effect in Effects", async ({ page }) => {
    const stage = await open(page, 'novice');
    expect((await listed(stage)).map((row) => row.text)).toEqual(['Flames', 'Healing', 'Battle Cry', 'Resist Frost', 'The Warrior Stone']);
    expect((await listed(stage)).find((row) => row.text === 'Resist Frost').type).toBe(18);
    expect(names(await shown(page, stage))).toEqual(['Battle Cry', 'Flames', 'Healing']);
    await tab(page, 'Effects').click();
    expect(names(await shown(page, stage))).toEqual(['Resist Frost', 'The Warrior Stone']);
  });

  test('the keyboard and the pad move the selection, one entry for each press', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    await page.keyboard.press('KeyS');
    const second = await selected(stage);
    expect(second.index).not.toBe(first.index);
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect((await selected(stage)).index).not.toBe(second.index);
    await stage.harness((h) => h.input.tap('stickUp'));
    expect((await selected(stage)).index).toBe(second.index);
    await page.keyboard.press('KeyW');
    expect((await selected(stage)).index).toBe(first.index);

    await page.keyboard.press('F2');
    await page.keyboard.press('ArrowDown');
    expect((await selected(stage)).index).toBe(second.index);
    expect(await acts(stage), 'moving says nothing but the selection').toEqual([]);
  });

  test('PageDown and PageUp, and the triggers, move a window of entries and stop at the ends', async ({ page }) => {
    const stage = await open(page, 'typical');
    const first = await selected(stage);
    const before = (await said(stage)).length;
    await page.keyboard.press('PageUp');
    await stage.harness((h) => h.input.tap('leftTrigger'));
    expect((await said(stage)).length, 'nothing above the first entry').toBe(before);

    // How far a page is: the single steps it takes to come back.
    const stepsBack = async () => {
      for (let steps = 0; steps < 100; steps += 1) {
        if ((await selected(stage)).index === first.index) return steps;
        await page.keyboard.press('KeyW');
      }
      return -1;
    };
    await page.keyboard.press('PageDown');
    const paged = await stepsBack();
    expect(paged).toBeGreaterThan(5);
    await stage.harness((h) => h.input.tap('rightTrigger'));
    expect(await stepsBack(), 'a trigger pages as the key does').toBe(paged);
    expect(await acts(stage), 'the triggers page the list: they put nothing in a hand').toEqual([]);
  });

  test('accept readies a spell, and the game lists its entries again', async ({ page }) => {
    const stage = await open(page, 'typical');
    const fireball = await goTo(page, stage, 'Fireball');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${fireball.index}|-1`]);
    await expect.poll(async () => (await named(stage, 'Fireball')).equipState, 'in the right hand').toBe(3);
    expect((await named(stage, 'Healing')).equipState, 'what was in that hand is not').toBe(0);

    // Accept again puts it away. On the pad it is A.
    await stage.harness((h) => h.input.tap('south'));
    expect((await acts(stage)).at(-1)).toBe(`use|${fireball.index}|-1`);
    await expect.poll(async () => (await named(stage, 'Fireball')).equipState).toBe(0);
  });

  test('1 and 2 put a spell in the left and the right hand', async ({ page }) => {
    const stage = await open(page, 'typical');
    const firebolt = await goTo(page, stage, 'Firebolt');
    await page.keyboard.press('Digit1');
    expect(await acts(stage)).toEqual([`use|${firebolt.index}|1`]);
    await expect.poll(async () => (await named(stage, 'Firebolt')).equipState, 'in the left hand').toBe(2);
    expect((await named(stage, 'Flames')).equipState).toBe(0);

    await page.keyboard.press('Digit2');
    expect((await acts(stage)).at(-1)).toBe(`use|${firebolt.index}|0`);
    await expect.poll(async () => (await named(stage, 'Firebolt')).equipState, 'in both hands').toBe(4);
    expect((await named(stage, 'Healing')).equipState).toBe(0);
    await expect(page.getByText('Both hands')).toBeVisible();
  });

  test("a left click readies a spell in the right hand, and a second click in the left; a right click in the left, as in the game's own menu", async ({ page }) => {
    const stage = await open(page, 'typical');
    const candlelight = await named(stage, 'Candlelight');
    await clickRow(page, 'Candlelight');
    expect(await acts(stage)).toEqual([`use|${candlelight.index}|0`]);
    await expect.poll(async () => (await named(stage, 'Candlelight')).equipState, 'in the right hand').toBe(3);

    await clickRow(page, 'Candlelight');
    expect((await acts(stage)).at(-1)).toBe(`use|${candlelight.index}|1`);
    await expect.poll(async () => (await named(stage, 'Candlelight')).equipState, 'in both hands').toBe(4);

    const clairvoyance = await named(stage, 'Clairvoyance');
    await clickRow(page, 'Clairvoyance', 'right');
    expect((await acts(stage)).at(-1)).toBe(`use|${clairvoyance.index}|1`);
    await expect.poll(async () => (await named(stage, 'Clairvoyance')).equipState, 'in the left hand').toBe(2);

    // A power is in no hand: either button uses it its own way.
    const cry = await named(stage, 'Battle Cry');
    await clickRow(page, 'Battle Cry', 'right');
    expect((await acts(stage)).at(-1)).toBe(`use|${cry.index}|-1`);
    expect(stage.errors).toEqual([]);
  });

  test('a shout or a power takes the place of the one in use', async ({ page }) => {
    const stage = await open(page, 'typical');
    expect((await named(stage, 'Unrelenting Force')).equipState).toBe(1);
    const sprint = await goTo(page, stage, 'Whirlwind Sprint');
    await page.keyboard.press('KeyE');
    expect(await acts(stage)).toEqual([`use|${sprint.index}|-1`]);
    await expect.poll(async () => (await named(stage, 'Whirlwind Sprint')).equipState).toBe(1);
    expect((await named(stage, 'Unrelenting Force')).equipState).toBe(0);
  });

  test('a shout with no word unlocked cannot be used: the page says nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    const voice = await goTo(page, stage, 'Throw Voice');
    expect(voice.enabled).toBe(false);
    await page.keyboard.press('KeyE');
    await page.keyboard.press('Digit1');
    await stage.harness((h) => h.input.tap('south'));
    expect(await acts(stage)).toEqual([]);
  });

  test('F and Y make a spell a favorite, and no longer one', async ({ page }) => {
    const stage = await open(page, 'typical');
    const fireball = await goTo(page, stage, 'Fireball');
    expect(fireball.favorite).toBe(false);
    await page.keyboard.press('KeyF');
    expect(await acts(stage)).toEqual([`favorite|${fireball.index}`]);
    await expect.poll(async () => (await named(stage, 'Fireball')).favorite).toBe(true);

    await stage.harness((h) => h.input.tap('north'));
    expect((await acts(stage)).at(-1)).toBe(`favorite|${fireball.index}`);
    await expect.poll(async () => (await named(stage, 'Fireball')).favorite).toBe(false);
  });

  test('an active effect is neither used nor a favorite: the game does not answer, and the page asks for the list itself', async ({ page }) => {
    const stage = await open(page, 'typical');
    await tab(page, 'Effects').click();
    const effect = await goTo(page, stage, 'Blessing of Talos');
    await page.keyboard.press('KeyF');
    expect(await acts(stage)).toEqual([`favorite|${effect.index}`]);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(2);
    expect((await named(stage, 'Blessing of Talos')).favorite).toBe(false);

    const again = await selected(stage);
    await page.keyboard.press('KeyE');
    expect((await acts(stage)).at(-1)).toBe(`use|${again.index}|-1`);
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(3);
    expect((await named(stage, 'Blessing of Talos')).equipState).toBe(0);
  });

  test('nothing here is dropped: R and X say nothing on spells or fully-unlocked shouts', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyR');
    await stage.harness((h) => h.input.tap('west'));
    await stage.harness((h) => h.input.tap('leftShoulder'));
    await stage.harness((h) => h.input.tap('rightShoulder'));
    expect(await acts(stage)).toEqual([]);
    await expect(page.getByText(/how many/i)).toHaveCount(0);

    await tab(page, 'Shouts').click();
    await goTo(page, stage, 'Unrelenting Force');
    await expect(page.getByText('Unlock')).toHaveCount(0);
    await page.keyboard.press('KeyR');
    await stage.harness((h) => h.input.tap('west'));
    expect(await acts(stage)).toEqual([]);
  });

  test('dragon souls unlock locked shout words via R, pad X, or clicking the hint, and warn when out of souls', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(page.getByText('2 Dragon Souls')).toBeVisible();

    await tab(page, 'Shouts').click();
    // Throw Voice starts with 0/3 words unlocked and enabled=false.
    const voice = await goTo(page, stage, 'Throw Voice');
    expect(voice.enabled).toBe(false);
    await expect(page.getByText('Unlock')).toBeVisible();

    // Pressing R opens the confirmation dialog; Back cancels without sending unlock.
    await page.keyboard.press('KeyR');
    const dialog = page.getByRole('dialog', { name: 'Unlock word?' });
    await expect(dialog).toBeVisible();
    await expect(dialog).toContainText('Zul (Voice)');
    await dialog.getByRole('button', { name: 'Back' }).click();
    await expect(dialog).toBeHidden();
    expect(await acts(stage)).toEqual([]);

    // Confirming with R + E spends 1 dragon soul and enables the shout.
    await page.keyboard.press('KeyR');
    await expect(dialog).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(dialog).toBeHidden();
    expect(await acts(stage)).toEqual([`unlock|${voice.index}`]);
    await expect.poll(async () => (await named(stage, 'Throw Voice')).enabled).toBe(true);
    await expect(page.getByText('1 Dragon Soul')).toBeVisible();

    // Unlocking the second word via gamepad X + A spends the last soul.
    await stage.harness((h) => h.input.tap('west'));
    await expect(dialog).toBeVisible();
    await expect(dialog).toContainText('Mey (Fool)');
    await stage.harness((h) => h.input.tap('south'));
    await expect(dialog).toBeHidden();
    expect(await acts(stage)).toEqual([`unlock|${voice.index}`, `unlock|${voice.index}`]);
    await expect(page.getByText('0 Dragon Souls')).toBeVisible();

    // With 0 souls left, trying to unlock the third word shows the no-souls notice and sends nothing.
    await page.keyboard.press('KeyR');
    const empty = page.getByRole('dialog', { name: 'No dragon souls' });
    await expect(empty).toBeVisible();
    await expect(empty).toContainText('Dragon souls are required to unlock shouts.');
    await empty.getByRole('button', { name: 'OK' }).click();
    await expect(empty).toBeHidden();
    expect(await acts(stage)).toEqual([`unlock|${voice.index}`, `unlock|${voice.index}`]);
    expect(stage.errors).toEqual([]);
  });

  test('Escape and B end the menu in the host; cancel and the key that opens the menu ask the game to close it', async ({ page }) => {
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
    await page.keyboard.press('KeyP');
    expect(await acts(stage)).toEqual(['close']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await page.keyboard.press('F4');
    await expect.poll(async () => (await said(stage)).filter((text) => text === 'items').length).toBe(4);
    await page.keyboard.press('Tab');
    expect((await acts(stage)).filter((text) => text === 'close').length).toBeGreaterThan(1);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('game events: the list the page shows follows the game', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('itemAdded'));
    await goTo(page, stage, 'Ice Storm');
    await expect(page.getByText('Ice Storm').first()).toBeVisible();
    expect(await listed(stage)).toHaveLength(48);

    await stage.harness((h) => h.event('effectGained'));
    await tab(page, 'Effects').click();
    await goTo(page, stage, 'Blessing of Akatosh');
    await expect(page.getByText('Blessing of Akatosh').first()).toBeVisible();

    await stage.harness((h) => h.event('effectEnded'));
    await expect.poll(() => named(stage, 'Resist Frost')).toBeUndefined();
    await expect(page.getByText('Resist Frost')).toHaveCount(0);

    await stage.harness((h) => h.event('itemRemoved'));
    await expect.poll(() => named(stage, 'Ice Storm')).toBeUndefined();

    await stage.harness((h) => h.event('equipChanged'));
    await expect.poll(async () => (await named(stage, 'Flames')).equipState).toBe(0);

    await stage.harness((h) => h.event('relisted'));
    await stage.harness((h) => h.event('closes'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('nothing known: no selection, and nothing to act on', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    await expect(page.getByText('Nothing here.')).toBeVisible();
    for (const key of ['KeyS', 'KeyW', 'KeyE', 'KeyR', 'KeyF', 'Digit1', 'Digit2', 'PageDown', 'KeyP']) await page.keyboard.press(key);
    await stage.harness((h) => ['dpadDown', 'south', 'west', 'north', 'rightTrigger', 'leftShoulder', 'rightShoulder'].forEach((control) => h.input.tap(control)));
    expect(await said(stage)).toEqual(['items', 'select|-1']);
    expect(await stage.harness((h) => h.isUp()), 'no key is bound to the menu in this scenario').toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('1,500 entries: the selection stays in view as the list is paged through', async ({ page }) => {
    const stage = await open(page, 'stress');
    const rows = await listed(stage);
    // Not the entry listed under nothing, nor the spell with no name.
    expect(rows).toHaveLength(1498);
    const once = (text) => rows.filter((row) => row.text === text).length === 1;
    const plain = (text) => text.length > 5 && text.length < 60 && text === text.trim() && !/\s\s|[\n\t]/.test(text);

    // An entry with a plain name that no other has, so that it can be looked for on the screen.
    const settle = async () => {
      for (let step = 0; step < 40; step += 1) {
        const row = await selected(stage, rows);
        if (plain(row.text) && once(row.text)) return row;
        await page.keyboard.press('KeyS');
      }
      throw new Error('no plainly named entry near the selection');
    };
    const inView = async () => {
      const row = await settle();
      const shown = await page.getByText(row.text, { exact: true }).all();
      expect(shown.length).toBeGreaterThan(0);
      for (const one of shown) await expect(one).toBeInViewport();
    };

    for (let pages = 0; pages < 12; pages += 1) await page.keyboard.press('PageDown');
    await inView();
    await stage.harness((h) => {
      for (let pages = 0; pages < 12; pages += 1) h.input.tap('rightTrigger');
    });
    await inView();
    for (let pages = 0; pages < 5; pages += 1) await page.keyboard.press('PageUp');
    await inView();
    await stage.harness((h) => {
      for (let steps = 0; steps < 30; steps += 1) h.input.tap('dpadDown');
    });
    await inView();
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });
});
