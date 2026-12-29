// The Cheat Menu on its stand-in: Mod Search, Item Search and its results, the items of an entry, How many? and
// Add all, and the items screen in the inventory's look: icons, Type and colours, the four columns and their
// sort, the game's card and Currently Equipped (docs/contracts/cheats.md).
import { expect, test } from '@playwright/test';
import { openStage, said as everythingSaid } from './stage.js';

// What the page asked the game for, without the card| and nomodel the items screen sends as its selection moves
// and as it is left: the tests of those read everythingSaid.
const said = async (stage) => (await everythingSaid(stage)).filter((text) => !text.startsWith('card|') && text !== 'nomodel');

const isUp = (stage) => stage.harness((h) => h.isUp());
const press = async (page, ...keys) => {
  for (const key of keys) await page.keyboard.press(key);
};
// The hints at the foot.
const hints = (page) => page.locator('.hints .label:visible').allTextContents();
const rows = (page) => page.getByRole('option');
const box = (page) => page.getByRole('textbox', { name: 'Search' });

test.describe('cheats', () => {
  test('Mod Search lists entries with counts and sends items|<id> on accept', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    expect(await said(stage)).toEqual(['mods|load']);
    // The six plugins listed by category come one row for each category, with the counts grouped.
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    await expect(rows(page).first()).toContainText('1,204');
    await expect(rows(page).nth(1)).toContainText('Skyrim.esm · Armor');
    await expect(rows(page).nth(1)).toContainText('1,890');
    expect(await hints(page)).toEqual(['Open', 'Order: Load order', 'Search', 'Close']);

    await press(page, 'KeyS', 'Enter');
    expect((await said(stage)).at(-1)).toBe('items|0:armor');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm · Armor' })).toBeVisible();
    await expect(page.locator('.panel .aside').first()).toHaveText('1,890');

    // Escape steps back to the list, on the row it was on.
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(true);
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    await expect(rows(page).nth(1)).toHaveAttribute('aria-selected', 'true');

    // A plugin of its own is one row, by its file name, and its id is its index.
    await press(page, '/');
    await page.keyboard.type('cloaks');
    await press(page, 'Enter');
    await expect(rows(page)).toHaveCount(1);
    await expect(rows(page).first()).toContainText('Cloaks.esp');
    await expect(rows(page).first()).toContainText('118');
    await press(page, 'KeyE');
    expect((await said(stage)).at(-1)).toBe('items|17');
  });

  test('B goes round the four orders and sends mods|<order>', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');

    await press(page, 'KeyB');
    // In load order reversed, the light plugins come first, the last loaded first.
    await expect(rows(page).first()).toContainText('ccBGSSSE037-Curios.esl');
    expect(await hints(page)).toContain('Order: Load order reversed');
    await press(page, 'KeyB');
    await expect(rows(page).first()).toContainText('BSAssets.esm · Weapons');
    expect(await hints(page)).toContain('Order: Name A–Z');
    await press(page, 'KeyB');
    await expect(rows(page).first()).toContainText('Wintersun - Faiths of Skyrim.esp');
    expect(await hints(page)).toContain('Order: Name Z–A');
    await press(page, 'KeyB');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    expect(await hints(page)).toContain('Order: Load order');

    expect(await said(stage)).toEqual([
      'mods|load',
      'order|loadDesc',
      'mods|loadDesc',
      'order|name',
      'mods|name',
      'order|nameDesc',
      'mods|nameDesc',
      'order|load',
      'mods|load',
    ]);
  });

  test('typing filters the mod list and Escape clears the filter before closing', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    const all = await page.locator('.panel .aside').textContent();

    // Space is the search's key here, so the filter starts with /. B and Space are letters while it is typed.
    await press(page, '/');
    await page.keyboard.type('iron b');
    await expect(rows(page)).toHaveCount(1);
    await expect(rows(page).first()).toContainText('Ironbound Armory.esp');
    await press(page, 'Backspace', 'Backspace');
    await expect(rows(page)).toHaveCount(2);
    await expect(rows(page).nth(0)).toContainText('IronWorks.esp');
    await expect(rows(page).nth(1)).toContainText('Ironbound Armory.esp');
    expect(await said(stage), 'nothing is sent for the letters typed').toEqual(['mods|load']);

    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(true);
    await expect(page.locator('.panel .aside')).toHaveText(all);
    await press(page, 'Escape');
    expect(await isUp(stage), 'Escape on the first screen ends the menu in the host').toBe(false);
  });

  test('Space opens Item Search', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    await press(page, 'Space');
    await expect(page.getByRole('heading', { name: 'Item Search' })).toBeVisible();
    await expect(box(page)).toBeFocused();
    await expect(box(page)).toHaveValue('');
    expect(await hints(page)).toEqual(['Search', 'Paste', 'Back']);
    // Letters are the box's, and Space too.
    await page.keyboard.type('ebony b');
    await expect(box(page)).toHaveValue('ebony b');
    expect(await said(stage)).toEqual(['mods|load']);

    // From a screen after the first, Escape steps back.
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(true);
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
  });

  test("a search with matching file names lists them and 'Items named …' last", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await expect(page.getByRole('heading', { name: 'Item Search' })).toBeVisible();
    // The last search is in the box, and nothing is asked for until the player searches.
    await expect(box(page)).toHaveValue('iron');
    await expect(page.getByRole('heading')).toHaveCount(1);
    expect(await said(stage)).toEqual([]);

    await press(page, 'Enter');
    expect(await said(stage)).toEqual(['lastsearch|"iron"', 'search|"iron"']);
    const { named } = JSON.parse((await stage.harness((h) => h.received('update'))).at(-1)).search;
    expect(named).toBeGreaterThan(0);
    await expect(page.getByRole('heading', { name: 'Results for “iron”' })).toBeVisible();
    await expect(rows(page)).toHaveCount(3);
    await expect(rows(page).nth(0)).toContainText('IronWorks.esp');
    await expect(rows(page).nth(1)).toContainText('Ironbound Armory.esp');
    await expect(rows(page).nth(2)).toContainText('Items named “iron”');
    await expect(rows(page).nth(2)).toContainText(named.toLocaleString('en-US'));

    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe('items|15');
    await press(page, 'Escape');
    await expect(rows(page).first()).toHaveAttribute('aria-selected', 'true');
    await press(page, 'ArrowUp', 'Enter');
    expect((await said(stage)).at(-1)).toBe('named|"iron"');
    await expect(page.getByRole('heading', { name: 'Items named “iron”' })).toBeVisible();

    // Back to the results, and back to the box with its text, which Escape then closes: it is the first screen.
    await press(page, 'Escape', 'Escape');
    await expect(box(page)).toHaveValue('iron');
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
  });

  test('a search with no matching file name goes straight to the items (sends named|)', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await expect(box(page)).toBeFocused();
    // The last search is selected: what is typed takes its place.
    await page.keyboard.type('sword');
    await press(page, 'Enter');
    await expect(page.getByRole('heading', { name: 'Items named “sword”' })).toBeVisible();
    expect(await said(stage)).toEqual(['lastsearch|"sword"', 'search|"sword"', 'named|"sword"']);
    // Escape goes back to the box: there was no list of results.
    await press(page, 'Escape');
    await expect(box(page)).toHaveValue('sword');
  });

  test('nothing found says so and stays on the box', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await page.keyboard.type('xyzzy');
    await press(page, 'Enter');
    await expect(page.getByText('Nothing found for “xyzzy”.')).toBeVisible();
    await expect(box(page)).toBeFocused();
    await expect(box(page)).toHaveValue('xyzzy');
    expect(await said(stage)).toEqual(['lastsearch|"xyzzy"', 'search|"xyzzy"']);
    // A new text takes the line away.
    await page.keyboard.type('e');
    await expect(page.getByText('Nothing found for “xyzzy”.')).toHaveCount(0);
    // A box with nothing in it searches for nothing.
    await box(page).fill('  ');
    await press(page, 'Enter');
    expect(await said(stage)).toEqual(['lastsearch|"xyzzy"', 'search|"xyzzy"']);
  });

  test('F1 in the search box sends paste and puts the clipboard in the box', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await press(page, 'F1');
    expect(await said(stage)).toEqual(['paste']);
    await expect(box(page)).toHaveValue('Glass Dagger');
    await expect(box(page)).toBeFocused();
    await press(page, 'Enter');
    expect((await said(stage)).slice(1)).toEqual(['lastsearch|"Glass Dagger"', 'search|"Glass Dagger"', 'named|"Glass Dagger"']);
  });

  test("the pad's X goes round the orders", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    await stage.harness((h) => h.input.tap('west'));
    await expect(rows(page).first()).toContainText('ccBGSSSE037-Curios.esl');
    expect(await said(stage)).toEqual(['mods|load', 'order|loadDesc', 'mods|loadDesc']);
    expect(await hints(page)).toEqual(['Open', 'Order: Load order reversed', 'Close']);

    // Y has no job here: a pad reaches Item Search from the Tab menu.
    await stage.harness((h) => h.input.tap('north'));
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    expect(await said(stage)).toEqual(['mods|load', 'order|loadDesc', 'mods|loadDesc']);
    expect(await isUp(stage)).toBe(true);
  });

  test('Item Search opened on a pad says typing needs the keyboard, and B closes it', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    // X does nothing here; it only puts the pad in hand.
    await stage.harness((h) => h.input.tap('west'));
    await expect(page.getByText('Typing a search needs the keyboard.')).toBeVisible();
    expect(await said(stage)).toEqual([]);
    await stage.harness((h) => h.input.tap('east'));
    expect(await isUp(stage)).toBe(false);
  });

  test('Mod Search keeps its order, filter and row when it is opened again', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    await press(page, 'KeyB', 'KeyB', '/');
    await page.keyboard.type('esp');
    await press(page, 'Enter', 'KeyS', 'KeyS');
    const chosen = await page.locator('[role=option][aria-selected=true]').textContent();

    await stage.harness((h) => h.event('modKey'));
    expect(JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state.order).toBe('name');
    await expect(page.locator('.filter .typed')).toHaveText('esp');
    await expect(page.locator('[role=option][aria-selected=true]')).toHaveText(chosen);
    expect(await hints(page)).toContain('Order: Name A–Z');
  });

  test('no plugin with an item says so, and so does a search', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'empty');
    await expect(page.getByText('No plugin holds an item.')).toBeVisible();
    await press(page, 'Space');
    await page.keyboard.type('iron');
    await press(page, 'Enter');
    await expect(page.getByText('Nothing found for “iron”.')).toBeVisible();
    expect(await said(stage)).toEqual(['mods|load', 'lastsearch|"iron"', 'search|"iron"']);
  });

  test('stress: 300 plugins and 200-character names do not overflow the row', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'stress');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    // Every row drawn keeps its name and its count inside it, all the way down the list.
    const inside = () =>
      page.evaluate(() =>
        [...document.querySelectorAll('[role=option]')].every((option) => {
          const row = option.getBoundingClientRect();
          const label = option.querySelector('[data-part=label]').getBoundingClientRect();
          const count = option.querySelector('.count').getBoundingClientRect();
          return label.right <= count.left && count.right <= row.right + 0.5 && label.left >= row.left;
        }),
      );
    let long = 0;
    for (let step = 0; step < 24; step++) {
      expect(await inside(), `rows inside their list, page ${step}`).toBe(true);
      long += await page.evaluate(() => [...document.querySelectorAll('[role=option] [data-part=label]')].filter((label) => label.textContent.length >= 190).length);
      await press(page, 'PageDown');
    }
    expect(long, 'some 200-character names were drawn').toBeGreaterThan(0);

    // An unkind name is shown as it is, and its id goes back as it came.
    await press(page, '/');
    await page.keyboard.type('pipes');
    await expect(rows(page)).toHaveCount(1);
    await expect(rows(page).first()).toContainText('Pipes | and; "quotes" - the worst file name.esp');
    await press(page, 'Enter', 'KeyE');
    expect((await said(stage)).at(-1)).toBe('items|6');

    // The entry of 12,000 items.
    await press(page, 'Escape', 'Escape', '/');
    await page.keyboard.type('bagel');
    await expect(rows(page).first()).toContainText('12,000');
    await press(page, 'Enter', 'KeyE');
    await expect(page.locator('.panel .aside').first()).toHaveText('12,000');
    expect(stage.errors).toEqual([]);
  });

  // The box had the keys when Escape ended the menu in the host: the next show must not take it away with them.
  test('after Item Search is closed with Escape, Mod Search opened by its key has the keys', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await expect(box(page)).toBeFocused();
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.event('modKey'));
    await expect(rows(page).first()).toHaveAttribute('aria-selected', 'true');
    await press(page, 'KeyS');
    await expect(rows(page).nth(1)).toHaveAttribute('aria-selected', 'true');
    await press(page, 'KeyB');
    expect((await said(stage)).slice(-2)).toEqual(['order|loadDesc', 'mods|loadDesc']);
  });

  test('after Item Search is closed with Escape, Item Search opened by its key has the keys', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await expect(box(page)).toBeFocused();
    await press(page, 'Escape');
    expect(await isUp(stage)).toBe(false);
    await stage.harness((h) => h.event('itemKey'));
    await expect(box(page)).toBeFocused();
    await page.keyboard.type('ebony');
    await expect(box(page)).toHaveValue('ebony');
    await press(page, 'Enter');
    expect((await said(stage)).slice(-3)).toEqual(['lastsearch|"ebony"', 'search|"ebony"', 'named|"ebony"']);
  });

  test('the stand-in answers mods|<order> in the order asked for', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await expect(rows(page).first()).toContainText('Skyrim.esm · Weapons');
    // As the page would send it: through the bridge, which the stand-in hears.
    await page.evaluate(() => window.magelight.send('menu', 'mods|nameDesc'));
    await expect.poll(async () => (await stage.harness((h) => h.received('update'))).length).toBe(2);
    const answer = JSON.parse((await stage.harness((h) => h.received('update'))).at(-1));
    expect(answer.mods[0].plugin).toBe('Wintersun - Faiths of Skyrim.esp');
  });
});

// The items of an entry: tabs, the card, How many?, Add all and copying a name.
test.describe('cheats items', () => {
  // Mod Search narrowed to the entry whose name holds `text`, and opened.
  const openEntry = async (page, text) => {
    await expect(rows(page).first()).toBeVisible();
    await press(page, 'Slash');
    await page.keyboard.type(text);
    await press(page, 'Enter', 'KeyE');
    await expect(page.locator('.items [role=option]').first()).toBeVisible();
  };
  const tabs = (page) => page.getByRole('tab');
  const chosenTab = (page) => page.locator('[role=tab][aria-selected=true]');
  const chosenRow = (page) => page.locator('[role=option][aria-selected=true]');
  const dialog = (page) => page.getByRole('dialog');
  const amount = (page) => page.getByRole('spinbutton', { name: 'How many' });
  const pad = (stage, control) => stage.harness((h, name) => h.input.tap(name), control);
  const hex = (formId) => `0x${formId.toString(16).toUpperCase().padStart(8, '0')}`;
  // The last update the stand-in sent with this field.
  const lastUpdate = async (stage, field) =>
    (await stage.harness((h) => h.received('update'))).map((raw) => JSON.parse(raw)).filter((message) => field in message).at(-1)?.[field];
  // The items the stand-in listed last, in the order the page draws them: by name A to Z, in the page's own
  // collation, an item with no name as "Unnamed", alike names in the order they came.
  const inPageOrder = async (page, stage) =>
    page.evaluate((list) => {
      const name = (item) => (item.text?.trim() ? item.text : 'Unnamed');
      return list
        .map((item, at) => ({ item, at }))
        .sort((a, b) => name(a.item).localeCompare(name(b.item)) || a.at - b.at)
        .map(({ item }) => item);
    }, (await lastUpdate(stage, 'items')).list);
  // The card| the page has sent, oldest first.
  const cardsAsked = async (stage) => (await everythingSaid(stage)).filter((text) => text.startsWith('card|'));
  // The row of the list whose name is this, exactly.
  const rowNamed = (page, name) => page.locator('[role=option]').filter({ has: page.locator('[data-part=label]', { hasText: new RegExp(`^${name}$`) }) });
  const itemCard = (page) => page.locator('.card:not(.versus)');
  const versus = (page) => page.locator('.card.versus');

  test('the items screen has tabs for the categories present, LB/RB change them', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    // CSV_Inalion.esp has a weapon and eleven pieces of armor: All, Weapons and Armor.
    await openEntry(page, 'inalion');
    expect((await said(stage)).at(-1)).toBe('items|20');
    await expect(page.getByRole('heading', { name: 'CSV_Inalion.esp' })).toBeVisible();
    await expect(tabs(page)).toHaveCount(3);
    await expect(chosenTab(page)).toContainText('All');
    await expect(rows(page)).toHaveCount(12);

    await pad(stage, 'rightShoulder');
    await expect(chosenTab(page)).toContainText('Weapons');
    await expect(rows(page)).toHaveCount(1);
    await expect(rows(page).first()).toContainText('Falmer Mace of Harvesting');
    await pad(stage, 'rightShoulder');
    await expect(chosenTab(page)).toContainText('Armor');
    await expect(rows(page)).toHaveCount(11);
    // Round from the last to the first, and back.
    await pad(stage, 'rightShoulder');
    await expect(chosenTab(page)).toContainText('All');
    await pad(stage, 'leftShoulder');
    await expect(chosenTab(page)).toContainText('Armor');
    // The keyboard's left and right do the same.
    await press(page, 'KeyA');
    await expect(chosenTab(page)).toContainText('Weapons');
    await press(page, 'KeyD');
    await expect(chosenTab(page)).toContainText('Armor');
    // A click on a tab goes to it.
    await tabs(page).first().click();
    await expect(chosenTab(page)).toContainText('All');

    // An entry of one category has its tabs too, as the inventory's: All and that category.
    // Back to Mod Search, its filter cleared, and its first entry.
    await press(page, 'Escape', 'Escape');
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    await press(page, 'Home', 'KeyE');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm · Weapons' })).toBeVisible();
    await expect(rows(page).first()).toBeVisible();
    await expect(tabs(page)).toHaveCount(2);
    await expect(chosenTab(page)).toContainText('All');
    await press(page, 'KeyD');
    await expect(chosenTab(page)).toContainText('Weapons');
    await expect(rows(page).first()).toBeVisible();
  });

  test('accept asks How many with 1, Add sends add|<formId>|1', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const [first] = await inPageOrder(page, stage);
    await expect(rows(page).first()).toContainText(first.text);
    // The card: the name, the form ID in hex, the plugin, the figures.
    const card = itemCard(page);
    await expect(card.getByRole('heading', { name: first.text })).toBeVisible();
    await expect(card).toContainText(hex(first.formId));
    await expect(card).toContainText('CSV_Inalion.esp');
    expect(await hints(page)).toEqual(['Add…', 'Add all…', 'Copy name', 'Category', 'Sort', 'Back']);

    await press(page, 'Enter');
    await expect(dialog(page)).toBeVisible();
    await expect(dialog(page).getByRole('heading', { name: 'How many?' })).toBeVisible();
    await expect(dialog(page)).toContainText(first.text);
    await expect(amount(page)).toHaveAttribute('aria-valuenow', '1');
    await expect(amount(page)).toHaveText('1');
    expect(await hints(page)).toEqual(['Add', 'Change', 'By 10', 'Back']);
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${first.formId}|1`);
    await expect(dialog(page)).toHaveCount(0);
    // The game's answer lights the row a moment.
    await expect(rows(page).first()).toContainText('+1');
    await expect(rows(page).first()).not.toContainText('+1', { timeout: 4000 });

    // Escape steps out of the question, and nothing is sent; the screen stays.
    await press(page, 'KeyE');
    await expect(dialog(page)).toBeVisible();
    await press(page, 'Escape');
    await expect(dialog(page)).toHaveCount(0);
    await expect(page.getByRole('heading', { name: 'CSV_Inalion.esp' })).toBeVisible();
    expect((await said(stage)).at(-1)).toBe(`add|${first.formId}|1`);
    // A click on a row asks too, and Back answers it.
    await rows(page).nth(1).click();
    await expect(dialog(page)).toBeVisible();
    await dialog(page).getByRole('button', { name: 'Back' }).click();
    await expect(dialog(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('right steps to 2, PageUp to 12, typing 250 gives 250, Add sends add|…|250', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const [{ formId }] = await inPageOrder(page, stage);
    await press(page, 'Enter');
    await press(page, 'ArrowRight');
    await expect(amount(page)).toHaveText('2');
    await press(page, 'PageUp');
    await expect(amount(page)).toHaveText('12');
    await page.keyboard.type('250');
    await expect(amount(page)).toHaveText('250');
    await expect(amount(page)).toHaveAttribute('aria-valuenow', '250');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|250`);

    // Left, PageDown and the pad's triggers step it too, never under 1.
    await press(page, 'Enter');
    await press(page, 'PageDown', 'ArrowLeft');
    await expect(amount(page)).toHaveText('1');
    await pad(stage, 'rightTrigger');
    await expect(amount(page)).toHaveText('11');
    await pad(stage, 'dpadRight');
    await expect(amount(page)).toHaveText('12');
    await pad(stage, 'leftTrigger');
    await expect(amount(page)).toHaveText('2');
    await pad(stage, 'south');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|2`);
  });

  test('a held right steps by 1, then by 10 after half a second', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    await press(page, 'Enter');
    await page.keyboard.down('ArrowRight');
    await page.keyboard.down('ArrowRight'); // the key held: a repeat
    await expect(amount(page)).toHaveText('3');
    await page.waitForTimeout(550);
    await page.keyboard.down('ArrowRight');
    await expect(amount(page)).toHaveText('13');
    await page.keyboard.up('ArrowRight');
    // Pressed anew, it steps by 1 again.
    await press(page, 'ArrowRight');
    await expect(amount(page)).toHaveText('14');
    expect(stage.errors).toEqual([]);
  });

  test('typing 0, 123456 or nothing gives 1, 9999 and 1', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const [{ formId }] = await inPageOrder(page, stage);

    await press(page, 'Enter');
    await page.keyboard.type('0');
    await expect(amount(page)).toHaveText('1');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|1`);

    await press(page, 'Enter');
    await page.keyboard.type('123456');
    await expect(amount(page)).toHaveText('9,999');
    await expect(amount(page)).toHaveAttribute('aria-valuenow', '9999');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|9999`);

    // Backspace takes the 1 away: an empty field reads as 1.
    await press(page, 'Enter', 'Backspace');
    await expect(amount(page)).toHaveAttribute('aria-valuenow', '1');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|1`);

    // A leading zero is no digit of the count: 0 then 5 is 5, and zeros alone read as 1.
    await press(page, 'Enter');
    await page.keyboard.type('05');
    await expect(amount(page)).toHaveText('5');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|5`);
    await press(page, 'Enter');
    await page.keyboard.type('00000');
    await expect(amount(page)).toHaveAttribute('aria-valuenow', '1');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${formId}|1`);
  });

  test("R asks 'Add all N items?' with N the filtered count and sends addall|1|[…]", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    await press(page, 'Slash');
    await page.keyboard.type('daedric');
    await press(page, 'Enter');
    await expect(rows(page)).toHaveCount(6);
    const shown = (await inPageOrder(page, stage)).filter((item) => item.text.toLowerCase().includes('daedric'));

    await press(page, 'KeyR');
    await expect(dialog(page).getByRole('heading', { name: 'Add all 6 items?' })).toBeVisible();
    await expect(dialog(page)).toContainText('How many of each?');
    await expect(amount(page)).toHaveText('1');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`addall|1|${JSON.stringify(shown.map((item) => item.formId))}`);
    // Until the plugin has answered, the dialog says so and no other Add all is offered.
    await expect(dialog(page)).toContainText('Adding…');
    await expect(dialog(page).getByRole('heading', { name: '6 items, 1 of each' })).toBeVisible();
    await expect(dialog(page).getByRole('button')).toHaveCount(0);
    const sent = (await said(stage)).length;
    await press(page, 'KeyR', 'Enter');
    expect(await said(stage)).toHaveLength(sent);
    await expect(dialog(page)).toHaveCount(0, { timeout: 3000 });
    expect(await lastUpdate(stage, 'addedAll')).toEqual({ count: 6 });

    // In a tab, the tab's items as filtered: one weapon, and its count asked for.
    await press(page, 'Escape');
    await expect(rows(page)).toHaveCount(12);
    await press(page, 'KeyD', 'KeyR');
    await expect(dialog(page).getByRole('heading', { name: 'Add all 1 item?' })).toBeVisible();
    await press(page, 'ArrowRight', 'ArrowRight', 'Enter');
    expect((await said(stage)).at(-1)).toBe('addall|3|[268437510]');
    // Stepping out of "Adding…" leaves the Add all running: none is offered until it is done.
    await press(page, 'Escape');
    await expect(dialog(page)).toHaveCount(0);
    expect(await hints(page)).not.toContain('Add all…');
    await press(page, 'KeyR');
    await expect(dialog(page)).toHaveCount(0);
    await expect.poll(() => lastUpdate(stage, 'addedAll'), { timeout: 3000 }).toEqual({ count: 1 });
    await expect.poll(() => hints(page)).toContain('Add all…');
    expect(stage.errors).toEqual([]);
  });

  test('an Add all stepped out of still says Adding… until it is done', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const adding = page.locator('.items .adding');
    await expect(adding).toHaveCount(0);
    await press(page, 'KeyR', 'Enter', 'Escape');
    await expect(dialog(page)).toHaveCount(0);
    await expect(adding).toHaveText('Adding…');
    await expect(adding).toBeVisible();
    await expect.poll(() => lastUpdate(stage, 'addedAll'), { timeout: 3000 }).toEqual({ count: 12 });
    await expect(adding).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('Y on the pad is Add all', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const all = (await inPageOrder(page, stage)).map((item) => item.formId);
    await pad(stage, 'north');
    await expect(dialog(page).getByRole('heading', { name: 'Add all 12 items?' })).toBeVisible();
    await pad(stage, 'south');
    expect((await said(stage)).at(-1)).toBe(`addall|1|${JSON.stringify(all)}`);
    await expect(dialog(page)).toHaveCount(0, { timeout: 3000 });
  });

  test('F1 sends copy|<formId>', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const list = await inPageOrder(page, stage);
    await press(page, 'F1');
    expect((await said(stage)).at(-1)).toBe(`copy|${list[0].formId}`);
    await press(page, 'KeyS', 'F1');
    expect((await said(stage)).at(-1)).toBe(`copy|${list[1].formId}`);
    // Not while How many? is asked.
    await press(page, 'Enter', 'F1');
    expect((await said(stage)).at(-1)).toBe(`copy|${list[1].formId}`);
  });

  test("'Items named' rows show their plugin", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'item');
    await page.keyboard.type('sword');
    await press(page, 'Enter');
    await expect(page.getByRole('heading', { name: 'Items named “sword”' })).toBeVisible();
    await expect(rows(page).first()).toBeVisible();
    const list = await inPageOrder(page, stage);
    const drawn = await rows(page).count();
    for (let at = 0; at < Math.min(drawn, 8); at++) {
      await expect(rows(page).nth(at).locator('[data-part=label]')).toHaveText(list[at].text);
      await expect(rows(page).nth(at).locator('[data-part=sub]')).toHaveText(list[at].plugin);
    }
    await expect(itemCard(page)).toContainText(list[0].plugin);
    await press(page, 'Enter', 'ArrowRight', 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${list[0].formId}|2`);
  });

  test('an unnamed item reads Unnamed with its form ID', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'stress');
    await openEntry(page, 'pipes');
    // Unnamed is sorted as its name: the filter finds the items with none, in the order they came.
    const first = (await inPageOrder(page, stage)).find((item) => !item.text);
    expect(first.name).toBe('');
    await press(page, 'Slash');
    await page.keyboard.type('unnamed');
    await press(page, 'Enter');
    await expect(rows(page).first().locator('[data-part=label]')).toHaveText('Unnamed');
    await expect(rows(page).first()).toContainText(hex(first.formId));
    await expect(itemCard(page).getByRole('heading', { name: 'Unnamed' })).toBeVisible();
    await expect(itemCard(page)).toContainText(hex(first.formId));
    // It has no name to copy: F1 sends nothing, and the hint is not offered. It can still be added.
    expect(await hints(page)).not.toContain('Copy name');
    const sent = (await said(stage)).length;
    await press(page, 'F1');
    expect(await said(stage)).toHaveLength(sent);
    await press(page, 'Enter');
    await expect(dialog(page)).toContainText('Unnamed');
    await press(page, 'Enter');
    expect((await said(stage)).at(-1)).toBe(`add|${first.formId}|1`);
  });

  test('stress: the 12,000-item entry scrolls to its last row with End and filters', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'stress');
    await openEntry(page, 'bagel');
    const list = await inPageOrder(page, stage);
    expect(list).toHaveLength(12000);
    await expect(page.locator('.panel .aside').first()).toHaveText('12,000');
    // Every category: All and thirteen more.
    await expect(tabs(page)).toHaveCount(14);
    // Only the rows in the window are drawn.
    expect(await rows(page).count()).toBeLessThan(60);

    await press(page, 'End');
    await expect(chosenRow(page).locator('[data-part=label]')).toHaveText(list.at(-1).text || 'Unnamed');
    const inView = await chosenRow(page).evaluate((row) => {
      const frame = row.closest('[role=listbox]').getBoundingClientRect();
      const here = row.getBoundingClientRect();
      return here.top >= frame.top - 0.5 && here.bottom <= frame.bottom + 0.5;
    });
    expect(inView, 'the last row is in the window').toBe(true);
    await press(page, 'Home');
    await expect(chosenRow(page).locator('[data-part=label]')).toHaveText(list[0].text || 'Unnamed');

    await press(page, 'Slash');
    await page.keyboard.type('glass dagger');
    const daggers = list.filter((item) => /glass/i.test(item.text) && /dagger/i.test(item.text));
    expect(daggers.length).toBeGreaterThan(0);
    const many = (count) => `${count.toLocaleString('en-US')} ${count === 1 ? 'item' : 'items'}`;
    await expect(page.locator('.panel .aside').first()).toHaveText(daggers.length.toLocaleString('en-US'));
    await press(page, 'Enter', 'KeyR');
    await expect(dialog(page).getByRole('heading', { name: `Add all ${many(daggers.length)}?` })).toBeVisible();
    await press(page, 'Escape', 'Escape');
    await expect(page.locator('.panel .aside').first()).toHaveText('12,000');

    // Add all over the whole list: one message, all 12,000 form IDs.
    await press(page, 'KeyR');
    await expect(dialog(page).getByRole('heading', { name: 'Add all 12,000 items?' })).toBeVisible();
    await press(page, 'Enter');
    expect(JSON.parse((await said(stage)).at(-1).split('|')[2])).toHaveLength(12000);
    await expect(dialog(page)).toHaveCount(0, { timeout: 3000 });
    expect(stage.errors).toEqual([]);
  });

  test('the list keeps its place when the menu is opened again', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    await pad(stage, 'leftShoulder'); // round to Armor
    await expect(chosenTab(page)).toContainText('Armor');
    await press(page, 'Slash');
    await page.keyboard.type('daedric');
    await press(page, 'Enter', 'KeyS', 'KeyS');
    const chosen = await chosenRow(page).locator('[data-part=label]').textContent();
    expect(chosen).toMatch(/Daedric/);

    await stage.harness((h) => h.event('modKey'));
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    await expect(chosenRow(page)).toContainText('CSV_Inalion.esp');
    await press(page, 'KeyE');
    await expect(page.getByRole('heading', { name: 'CSV_Inalion.esp' })).toBeVisible();
    await expect(chosenTab(page)).toContainText('Armor');
    await expect(page.locator('.items .filter .typed')).toHaveText('daedric');
    await expect(chosenRow(page).locator('[data-part=label]')).toHaveText(chosen);
    expect(stage.errors).toEqual([]);
  });

  // The items screen in the inventory's look (the design's addendum of 2026-11-29).
  const heading = (page, name) => page.getByRole('columnheader', { name });
  // The rows drawn are in the column's order, 'up' (A to Z, least first) or 'down', in the page's collation.
  const sortedBy = (page, column, way) =>
    page.evaluate(
      ({ column, way }) => {
        const cells = [...document.querySelectorAll(`[role=option] .cell.${column}`)].map((cell) => cell.textContent);
        const key = column === 'type' ? (text) => text : (text) => Number(text.replace(/,/g, ''));
        const compare = column === 'type' ? (a, b) => a.localeCompare(b) : (a, b) => a - b;
        const flip = way === 'up' ? 1 : -1;
        return cells.length > 1 && cells.every((text, at) => at === 0 || flip * compare(key(cells[at - 1]), key(text)) <= 0);
      },
      { column, way },
    );
  // Until the next frame has drawn what came.
  const frameDrawn = (page) => page.evaluate(() => new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done))));

  test("rows show the inventory's icon, Type and colour", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'ironworks');
    await expect(page.locator('[role=columnheader] .word')).toHaveText(['Name', 'Type', 'Weight', 'Value']);
    await press(page, 'Slash');
    await page.keyboard.type('war axe');
    await press(page, 'Enter');
    const axe = rowNamed(page, 'Iron War Axe');
    await expect(axe.locator('.art img')).toHaveAttribute('src', /icons\/war-axe\.png$/);
    await expect(axe.locator('.cell.type')).toHaveText('War Axe');

    await press(page, 'Escape', 'Slash');
    await page.keyboard.type('iron armor');
    await press(page, 'Enter');
    const cuirass = rowNamed(page, 'Iron Armor');
    await expect(cuirass.locator('.art img')).toHaveAttribute('src', /icons\/armor-heavy-body\.png$/);
    await expect(cuirass.locator('.cell.type')).toHaveText('Heavy Armor');
    const item = (await lastUpdate(stage, 'items')).list.find((each) => each.text === 'Iron Armor');
    await expect(cuirass.locator('.cell.weight')).toHaveText(item.weight.toLocaleString('en-US'));
    await expect(cuirass.locator('.cell.value')).toHaveText(item.value.toLocaleString('en-US'));

    // An enchanted weapon's name is drawn in the enchanted colour, as the inventory draws it; a plain one's is not.
    // The filter cleared, back to Mod Search, its filter cleared, and its first entry.
    await press(page, 'Escape', 'Escape', 'Escape', 'Home', 'KeyE');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm · Weapons' })).toBeVisible();
    await press(page, 'Slash');
    await page.keyboard.type('iron sword');
    await press(page, 'Enter');
    await expect(rowNamed(page, 'Iron Sword of Burning').locator('.row')).toHaveClass(/\benchanted\b/);
    await expect(rowNamed(page, 'Iron Sword of Burning').locator('.cell.type')).toHaveText('Sword');
    await expect(rowNamed(page, 'Iron Sword').locator('.row')).not.toHaveClass(/\benchanted\b/);
    expect(stage.errors).toEqual([]);
  });

  test("selection asks card|<formId> and draws the game's card", async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const list = await inPageOrder(page, stage);
    // The first item is selected as the list comes: its card is asked for, which shows its model too.
    await expect.poll(() => cardsAsked(stage)).toEqual([`card|${list[0].formId}`]);
    await expect(itemCard(page).getByRole('heading', { name: list[0].text })).toBeVisible();

    // The next row: its card, the game's, with its own figures and its enchantment in the game's words.
    await press(page, 'KeyS');
    await expect.poll(() => cardsAsked(stage)).toEqual([`card|${list[0].formId}`, `card|${list[1].formId}`]);
    const answer = await lastUpdate(stage, 'card');
    expect(answer.of).toBe(list[1].formId);
    await expect(itemCard(page).getByRole('heading', { name: list[1].text })).toBeVisible();
    await expect(itemCard(page).locator('.lead .amount').first()).toHaveText(String(answer.card.armor));
    await expect(itemCard(page)).toContainText('Enchanted with Fire Abatement');

    // A filter that keeps the selected item asks nothing more.
    await press(page, 'Slash');
    await page.keyboard.type('daedric armor');
    await press(page, 'Enter');
    await expect(rows(page)).toHaveCount(1);
    expect(await cardsAsked(stage)).toHaveLength(2);

    // Back to Mod Search, the model goes. Closing the menu from there sends nothing of it: the menu's close
    // lets go of the model itself.
    await press(page, 'Escape', 'Escape');
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    expect((await everythingSaid(stage)).at(-1)).toBe('nomodel');
    await press(page, 'Escape', 'Escape');
    expect(await isUp(stage)).toBe(false);
    expect((await everythingSaid(stage)).filter((text) => text === 'nomodel')).toHaveLength(1);
    expect(stage.errors).toEqual([]);
  });

  test('a weapon with something in hand shows Currently Equipped with gains', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    await pad(stage, 'rightShoulder');
    await expect(chosenTab(page)).toContainText('Weapons');
    await expect(itemCard(page).getByRole('heading', { name: 'Falmer Mace of Harvesting' })).toBeVisible();
    expect((await lastUpdate(stage, 'card')).equipped.text).toBe('Skyforge Steel Sword');
    await expect(versus(page)).toContainText('Currently Equipped');
    await expect(versus(page)).toContainText('Skyforge Steel Sword');
    // The mace does 4 more damage and is worth 2,740 more (better), and weighs 5 more (worse).
    await expect(versus(page).locator('.gain.better')).toHaveText(['+4', '+2,740']);
    await expect(versus(page).locator('.gain.worse')).toHaveText(['+5']);
    // It stands over the selected item's card.
    const over = await versus(page).boundingBox();
    const under = await itemCard(page).boundingBox();
    expect(over.y + over.height).toBeLessThanOrEqual(under.y);

    // Armor for the body is weighed against what is worn there: 17 less armor is worse, 10 less weight and
    // 1,074 more gold are better. An amulet has nothing to be weighed against.
    await pad(stage, 'rightShoulder');
    await expect(chosenTab(page)).toContainText('Armor');
    await expect(itemCard(page).getByRole('heading', { name: 'Amulet of Julianos' })).toBeVisible();
    await expect(versus(page)).toHaveCount(0);
    await press(page, 'KeyS');
    await expect(versus(page)).toContainText('Steel Plate Armor');
    await expect(versus(page).locator('.gain.worse')).toHaveText(['−17']);
    await expect(versus(page).locator('.gain.better')).toHaveText(['−10', '+1,074']);
    expect(stage.errors).toEqual([]);
  });

  test('no versus card for a key', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'keys');
    await expect(page.getByRole('heading', { name: 'Skyrim.esm · Keys' })).toBeVisible();
    const list = await inPageOrder(page, stage);
    await expect.poll(async () => (await lastUpdate(stage, 'card'))?.of).toBe(list[0].formId);
    expect((await lastUpdate(stage, 'card')).equipped).toBeNull();
    await expect(itemCard(page).getByRole('heading', { name: list[0].text })).toBeVisible();
    await expect(versus(page)).toHaveCount(0);

    // A card the game fills with nothing ({}): the card shows the row's own weight and value.
    await press(page, 'End');
    await expect.poll(async () => (await lastUpdate(stage, 'card'))?.of).toBe(list.at(-1).formId);
    expect((await lastUpdate(stage, 'card')).card).toEqual({});
    await expect(itemCard(page).getByRole('heading', { name: list.at(-1).text })).toBeVisible();
    await expect(itemCard(page).locator('.fact .cap')).toHaveText(['Weight', 'Value']);
    await expect(versus(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('a stale card is dropped', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'inalion');
    const list = await inPageOrder(page, stage);
    await press(page, 'KeyS');
    await expect(itemCard(page).getByRole('heading', { name: list[1].text })).toBeVisible();
    await expect(itemCard(page)).toContainText('Enchanted with Fire Abatement');
    // The game's answer for the item selected before comes only now: it is not the selection's, and goes unseen.
    await stage.harness((h) => h.event('lateCard'));
    expect((await lastUpdate(stage, 'card')).of).toBe(list[0].formId);
    await frameDrawn(page);
    await expect(page.getByText('A card that came late.')).toHaveCount(0);
    await expect(itemCard(page).getByRole('heading', { name: list[1].text })).toBeVisible();
    await expect(itemCard(page)).toContainText('Enchanted with Fire Abatement');

    // The game closing the menu over the items screen sends no nomodel: the menu's close lets go of the model.
    await stage.harness((h) => h.event('modKey'));
    await expect(page.getByRole('heading', { name: 'Mod Search' })).toBeVisible();
    expect(await everythingSaid(stage)).not.toContain('nomodel');
    expect(stage.errors).toEqual([]);
  });

  test('C sorts by the next column, V turns it, a heading click sorts', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');
    await openEntry(page, 'ironworks');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'ascending');
    expect(await hints(page)).toContain('Sort');
    await press(page, 'KeyS', 'KeyS');
    const chosen = await chosenRow(page).locator('[data-part=label]').textContent();
    await expect.poll(async () => (await cardsAsked(stage)).length).toBe(3);

    await press(page, 'KeyC');
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'ascending');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'none');
    expect(await sortedBy(page, 'type', 'up')).toBe(true);
    await press(page, 'KeyV');
    await expect(heading(page, 'Type')).toHaveAttribute('aria-sort', 'descending');
    expect(await sortedBy(page, 'type', 'down')).toBe(true);

    // Value starts from the most; a second click turns it about.
    await heading(page, 'Value').locator('button').click();
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'descending');
    expect(await sortedBy(page, 'value', 'down')).toBe(true);
    await heading(page, 'Value').locator('button').click();
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'ascending');
    expect(await sortedBy(page, 'value', 'up')).toBe(true);

    // The pad's stick buttons: the left the next column (round to Name), the right turns it about.
    await pad(stage, 'leftThumb');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'ascending');
    await pad(stage, 'rightThumb');
    await expect(heading(page, 'Name')).toHaveAttribute('aria-sort', 'descending');

    // The selected item stays selected through every sort, and the game is asked nothing more.
    await expect(chosenRow(page).locator('[data-part=label]')).toHaveText(chosen);
    expect(await cardsAsked(stage)).toHaveLength(3);
    expect(stage.errors).toEqual([]);
  });

  test('the stress list sorts by Value and keeps the selection', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'stress');
    await openEntry(page, 'bagel');
    await press(page, 'PageDown', 'PageDown');
    await expect.poll(async () => (await cardsAsked(stage)).length).toBe(3);
    const asked = await cardsAsked(stage);
    const chosen = await chosenRow(page).locator('[data-part=label]').textContent();

    const started = Date.now();
    await heading(page, 'Value').locator('button').click();
    await expect(heading(page, 'Value')).toHaveAttribute('aria-sort', 'descending');
    const took = Date.now() - started;
    expect(await sortedBy(page, 'value', 'down')).toBe(true);
    // The same item, in view, and nothing more asked of the game.
    await expect(chosenRow(page).locator('[data-part=label]')).toHaveText(chosen);
    const inView = await chosenRow(page).evaluate((row) => {
      const frame = row.closest('[role=listbox]').getBoundingClientRect();
      const here = row.getBoundingClientRect();
      return here.top >= frame.top - 0.5 && here.bottom <= frame.bottom + 0.5;
    });
    expect(inView, 'the selected row is in the window').toBe(true);
    expect(await cardsAsked(stage)).toEqual(asked);
    expect(took, 'the 12,000 rows sorted in good time').toBeLessThan(2000);

    // The first row is the item worth the most.
    await press(page, 'Home');
    const most = Math.max(...(await lastUpdate(stage, 'items')).list.map((item) => item.value));
    await expect(chosenRow(page).locator('.cell.value')).toHaveText(most.toLocaleString('en-US'));
    expect(stage.errors).toEqual([]);
  });
});
