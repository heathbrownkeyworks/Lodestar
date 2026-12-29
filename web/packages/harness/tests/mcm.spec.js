// The mod configuration menu on its stand-in: the list of mods (order, filter, keys, pad, mouse, mods registering
// while it is up), and a mod's pages as its script builds them: the two columns, choosing and changing options,
// the dialogs, a key map option and the question a mod asks, and Escape stepping back one level at a time.
// Names and ids come from the fixture, which is read from the mods' real menus (fixtures/build/mcm.mjs).
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/mcm.json', import.meta.url), 'utf8'));
const typical = fixture.scenarios.typical.data.state.mods;
const idOf = (name, mods = typical) => mods.find((m) => m.name === name).id;

const rows = (page) => page.getByRole('listbox', { name: 'Mods' }).locator('.label');
const option = (page, name) => page.locator('.cell.option', { hasText: name }).first();
const press = async (page, ...keys) => {
  for (const key of keys) await page.keyboard.press(key);
};
const last = async (stage) => (await said(stage)).at(-1);

// The list's first rows, as the page orders them: by name, without regard to case.
const sorted = [...typical].map((m) => m.name).sort((a, b) => (a.toLowerCase() < b.toLowerCase() ? -1 : 1));

// Opens a mod by typing its name into the list's filter.
async function openMod(page, name) {
  await press(page, 'Space');
  await page.keyboard.type(name.toLowerCase());
  await press(page, 'Enter', 'KeyE');
  await expect(page.locator('.detail h2, .detail .title').first()).toBeVisible();
}

test.describe('mcm: the list', () => {
  test('typical: every mod, in the order of their names, the first chosen', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await expect(page.getByText(`${typical.length} mods`)).toBeVisible();
    await expect(rows(page).first()).toHaveText(sorted[0]);
    await expect(rows(page).nth(1)).toHaveText(sorted[1]);
    await expect(page.locator('.detail')).toContainText(sorted[0]);
    expect(stage.errors).toEqual([]);
  });

  test('down and accept open the chosen mod; back from the list returns to the Journal', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await press(page, 'KeyS', 'KeyE');
    expect(await said(stage)).toContain(`open|${idOf(sorted[1])}`);
    await press(page, 'Tab'); // back to the list
    expect(await last(stage)).toBe('leave');
    await press(page, 'Tab');
    expect(await last(stage)).toBe('back');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('typing narrows the list; Escape clears it before it goes back', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await press(page, 'Space');
    await page.keyboard.type('true');
    const matching = typical.filter((m) => m.name.toLowerCase().includes('true'));
    await expect(rows(page)).toHaveCount(matching.length);
    await expect(page.getByText(`${matching.length} of ${typical.length}`)).toBeVisible();
    await press(page, 'Enter', 'Escape');
    await expect(page.getByText(`${typical.length} mods`)).toBeVisible();
    expect(await said(stage)).not.toContain('back');
  });

  test('the pad moves down the list and opens the mod there', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await stage.harness((h) => h.input.tap('dpadDown'));
    await stage.harness((h) => h.input.tap('dpadDown'));
    await expect(page.locator('.detail')).toContainText(sorted[2]);
    await stage.harness((h) => h.input.tap('south'));
    expect(await said(stage)).toContain(`open|${idOf(sorted[2])}`);
  });

  test('a click opens the mod under it', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await rows(page).filter({ hasText: sorted[3] }).click();
    expect(await said(stage)).toContain(`open|${idOf(sorted[3])}`);
  });

  test('registering: mods that register while the menu is up join the list; the choice stays', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'registering');
    const start = fixture.scenarios.registering.data.state;
    await expect(page.getByText(`${start.registering} still loading`)).toBeVisible();
    await press(page, 'KeyS');
    const chosen = await page.locator('.detail .title, .detail h2').first().textContent();
    await stage.harness((h) => h.event('registered'));
    await stage.harness((h) => h.event('registered'));
    await expect(page.getByText(`${start.mods.length + 2} mods`)).toBeVisible();
    await expect(page.locator('.detail')).toContainText(chosen.trim());
    await stage.harness((h) => h.event('allRegistered'));
    await expect(page.getByText(/still loading/)).toHaveCount(0);
  });

  test('empty: says no mod has settings here', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'empty');
    await expect(page.getByText('No mod has settings here.')).toBeVisible();
    await press(page, 'Tab');
    expect(await last(stage)).toBe('back');
  });

  test("stress: 420 mods scroll to the end; markup shows as text; a mod with no name has its plugin's", async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'stress');
    await expect(page.getByText('420 mods')).toBeVisible();
    await press(page, 'End');
    await expect(page.locator('.detail')).toContainText('Ærøskøbing Café Überhaul');
    await press(page, 'Space');
    await page.keyboard.type('red text');
    await expect(rows(page).first()).toHaveText('Red Text Mod');
    await press(page, 'Escape', 'Space');
    await page.keyboard.type('noname');
    await expect(rows(page).first()).toHaveText('NoName');
    expect(stage.errors).toEqual([]);
  });
});

test.describe('mcm: a mod', () => {
  test('an opening page with nothing on it is passed over for the first page, whose first option is highlighted', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await expect(page.locator('.detail').getByText('Enable Actor Info Bars')).toBeVisible();
    const sent = await said(stage);
    expect(sent).toContain(`open|${idOf('TrueHUD')}`);
    expect(sent).toContain('page|0');
    expect(sent.at(-1)).toMatch(/^highlight\|\d+$/);
    await expect(page.getByRole('listbox', { name: 'Pages' }).getByText('Overview')).toHaveCount(0);
    await expect(page.locator('.info')).toContainText('Enable the actor info bar module');
    expect(stage.errors).toEqual([]);
  });

  test('accept on a toggle chooses it, and the mod switches it', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    const toggle = option(page, 'Enable Actor Info Bars');
    await expect(toggle).toContainText('On');
    await press(page, 'KeyE');
    expect(await last(stage)).toMatch(/^select\|\d+$/);
    await expect(toggle).toContainText('Off');
  });

  test('a toggle the mod is slow over pulses until the mod is done, and a second click meanwhile is not sent', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await stage.harness((h) => h.event('slow'));
    const toggle = option(page, 'Enable Actor Info Bars');
    await expect(toggle).toContainText('On');
    await toggle.click();
    await expect(toggle).toHaveAttribute('aria-busy', 'true');
    await expect(toggle.locator('.toggle.busy')).toHaveCount(1);
    await toggle.click();
    await press(page, 'KeyT'); // Default: held too
    expect((await said(stage)).filter((m) => /^(select|default)\|/.test(m))).toHaveLength(1);
    await expect(toggle).toContainText('Off');
    await expect(toggle).toHaveAttribute('aria-busy', 'false');
    await toggle.click();
    expect((await said(stage)).filter((m) => m.startsWith('select|'))).toHaveLength(2);
    await expect(toggle).toContainText('On');
    expect(stage.errors).toEqual([]);
  });

  test('a toggle whose mod waits for the menu to close (Fertility Mode+): the page is built again, the rest is free', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await stage.harness((h) => h.event('stuck'));
    const toggle = option(page, 'Enable Actor Info Bars');
    await expect(toggle).toContainText('On');
    await toggle.click();
    await expect(toggle).toHaveAttribute('aria-busy', 'true');
    // After a while the page asks for itself again and shows what the mod has set, still pulsing.
    await expect(toggle).toContainText('Off', { timeout: 4000 });
    expect((await said(stage)).some((m) => m.startsWith('page|'))).toBe(true);
    await expect(toggle).toHaveAttribute('aria-busy', 'true');
    await expect(page.locator('.info')).toContainText('still working on this');
    // The same toggle again is held; another option is free.
    await toggle.click();
    expect((await said(stage)).filter((m) => m.startsWith('select|'))).toHaveLength(1);
    const other = page.locator('.cell.option[aria-busy="false"]', { has: page.locator('.toggle') }).first();
    await other.click();
    expect((await said(stage)).filter((m) => m.startsWith('select|'))).toHaveLength(2);
    // The mod answers at last: the toggle stops pulsing.
    await stage.harness((h) => h.event('stuck'));
    await expect(toggle).toHaveAttribute('aria-busy', 'false');
    await expect(toggle).toContainText('Off');
    expect(stage.errors).toEqual([]);
  });

  test('a slider opens its dialog as the mod sets it, and the value accepted is shown', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await press(page, 'Digit2');
    await expect(option(page, 'Difficulty Level Threshold')).toBeVisible();
    await option(page, 'Difficulty Level Threshold').hover();
    await press(page, 'KeyE');
    const dialog = page.getByRole('dialog', { name: 'Difficulty Level Threshold' });
    await expect(dialog).toContainText('10');
    await press(page, 'KeyD', 'KeyE');
    expect(await last(stage)).toBe('sliderAccept|11');
    await expect(option(page, 'Difficulty Level Threshold')).toContainText('11');
  });

  test('a list of choices: down and accept choose the next', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await press(page, 'Digit2');
    await expect(option(page, 'Display for Hostiles')).toContainText('Never');
    await press(page, 'KeyE');
    await expect(page.getByRole('dialog', { name: 'Display for Hostiles' })).toBeVisible();
    await press(page, 'KeyS', 'KeyE');
    expect(await last(stage)).toBe('menuAccept|1');
    await expect(option(page, 'Display for Hostiles')).toContainText('On hit');
  });

  test('a key map option takes the next key, and asks first when the game uses it', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'Hotkey Reminder');
    await press(page, 'KeyE');
    await expect(page.getByText('Press a key')).toBeVisible();
    await press(page, 'KeyG');
    expect(await last(stage)).toMatch(/^keymap\|\d+\|KeyG$/);
    await expect(option(page, 'Activate Key')).toContainText('G');
    await press(page, 'KeyE', 'KeyR');
    await expect(page.getByText('Are you sure you want to continue?')).toBeVisible();
    await press(page, 'KeyE');
    expect(await last(stage)).toBe('message|1');
    await expect(option(page, 'Activate Key')).toContainText('R');
  });

  test("a key map option takes a pad button or a mouse button too; the pad's B leaves it as it is", async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'Hotkey Reminder');
    await press(page, 'KeyE');
    await expect(page.getByText('Press a key')).toBeVisible();
    await stage.harness((h) => h.input.tap('west'));
    expect(await last(stage)).toMatch(/^keymap\|\d+\|X$/);
    await press(page, 'KeyE');
    await expect(page.getByText('Press a key')).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByText('Press a key')).toHaveCount(0);
    expect(await last(stage)).toMatch(/^keymap\|\d+\|X$/);
    await press(page, 'KeyE');
    await page.mouse.click(200, 900, { button: 'right' });
    expect(await last(stage)).toMatch(/^keymap\|\d+\|Mouse2$/);
  });

  test('a colour: the palette, and the colour chosen goes to the mod', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'Hotkey Reminder');
    await option(page, 'Preset Color 1').hover();
    await press(page, 'KeyE');
    await expect(page.getByRole('dialog', { name: 'Preset Color 1' })).toBeVisible();
    await page.locator('.swatch[aria-label="#ff4040"]').click();
    expect(await last(stage)).toBe(`colorAccept|${0xff4040}`);
    await expect(option(page, 'Preset Color 1')).toContainText('#FF4040');
  });

  test('Escape steps back one level at a time: the dialog, then the mod, then the menu', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await press(page, 'Digit2', 'KeyE');
    await expect(page.getByRole('dialog')).toBeVisible();
    await press(page, 'Escape');
    await expect(page.getByRole('dialog')).toHaveCount(0);
    expect(await last(stage)).not.toBe('leave');
    await press(page, 'Escape');
    expect(await last(stage)).toBe('leave');
    await expect(page.getByText(`${typical.length} mods`)).toBeVisible();
    // The list's filter still holds the name typed to find the mod: Escape clears it first.
    await press(page, 'Escape', 'Escape');
    expect(await last(stage)).toBe('back');
  });

  test('the pages: the digits and the shoulders change page, and left goes from the left column to them', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await press(page, 'Digit3');
    expect(await said(stage)).toContain('page|2');
    await stage.harness((h) => h.input.tap('rightShoulder'));
    expect(await said(stage)).toContain('page|3');
    // From the right column, left goes to the left column first, and from there to the pages.
    await press(page, 'KeyA', 'KeyA');
    await press(page, 'KeyS', 'KeyE');
    // The page asked for, then its first option highlighted as it comes.
    expect((await said(stage)).slice(-2)).toEqual(['page|4', expect.stringMatching(/^highlight\|\d+$/)]);
  });

  test("a mod's coloured text keeps its colour, and its logo stands in the middle of its opening page", async ({ page }) => {
    await openStage(page, 'mcm', 'typical');
    await openMod(page, "A Horse's Life");
    await expect(page.locator('img[src*="AHLSplash"]')).toBeVisible();
    await press(page, 'Digit1');
    const coloured = page.locator('.run', { hasText: 'Interface' }).first();
    await expect(coloured).toHaveCSS('color', 'rgb(185, 161, 50)');
  });

  test("a header longer than its column is shown whole, broken between its parts (Fertility Mode's column legend)", async ({ page }) => {
    await openStage(page, 'mcm', 'typical');
    await openMod(page, 'Fertility Mode+');
    await press(page, 'Digit3');
    const legend = page.locator('.cell.header', { hasText: 'Ttl' });
    await expect(legend).toBeVisible();
    const text = await legend.evaluate((el) => el.textContent.replace(/\u200B/g, '').trim());
    expect(text).toBe('Curr.father]SpermCount[Concept.%]Ttl.Births');
    const cut = await legend.locator('.head').evaluate((el) => el.scrollWidth > el.clientWidth + 1);
    expect(cut).toBe(false);
  });

  test('a logo the page cannot draw (a Flash movie) has the mod\'s seal and name in its place', async ({ page }) => {
    await openStage(page, 'mcm', 'typical');
    await openMod(page, 'QuickLoot IE');
    await expect(page.locator('.stand-name')).toHaveText(/QuickLoot/);
  });

  test("a mod that opens its own menu through SkyUI's panel (NL_MCM) is shown, and its going back shows the list", async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const asking = typical.at(-1).name;
    await stage.harness((h) => h.event('panelOpen'));
    await expect(page.locator('.detail h2, .detail .title').first()).toContainText(asking);
    // The plugin ran its OpenConfig already: the page asks for nothing.
    expect((await said(stage)).some((m) => m.startsWith('open|'))).toBe(false);
    await stage.harness((h) => h.event('panelList'));
    await expect(page.getByText(`${typical.length} mods`)).toBeVisible();
    expect(await last(stage)).not.toBe('leave');
    expect(stage.errors).toEqual([]);
  });

  test('stress: a page of 128 options scrolls to its last, and the 129th is dropped as SkyUI drops it', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'stress');
    await press(page, 'Space');
    await page.keyboard.type('thirty pages');
    await press(page, 'Enter', 'KeyE');
    await press(page, 'Digit1');
    await expect(page.locator('.cell.option')).toHaveCount(128);
    for (let i = 0; i < 12; i++) await press(page, 'PageDown');
    await expect(page.locator('.cell.option.selected')).toBeInViewport();
    expect(stage.errors).toEqual([]);
  });
});

// The memory: the options the player changed, remembered in profiles and restored (docs/contracts/mcm.md, "The
// memory"). The counts are read from the fixture's store (fixtures/build/mcm.mjs).
test.describe('mcm: the memory', () => {
  const store = fixture.scenarios.typical.data.memory;
  const profileOf = (name) => store.profiles[name];
  const sum = (counts) => Object.values(counts).reduce((total, n) => total + n, 0);
  const held = profileOf('Default').mods;
  const heldSettings = sum(held);
  const heldMods = Object.keys(held).length;
  const failing = sum(profileOf('Default').failing);
  const nameOfId = (id) => typical.find((m) => m.id === Number(id)).name;
  // The first mod a restore of every mod takes: the first in the order they registered.
  const firstRestored = nameOfId(Object.keys(held).map(Number).sort((a, b) => a - b)[0]);

  const strip = (page) => page.locator('.strip');
  const band = (page) => page.locator('.detail .kept');
  async function choose(page, name) {
    await press(page, 'Space');
    await page.keyboard.type(name.toLowerCase());
    await press(page, 'Enter');
    await expect(page.locator('.detail')).toContainText(name);
  }

  test('the strip shows the profile, what it holds and what the last restore did; a mod shows its own', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await expect(strip(page)).toContainText(store.profile);
    await expect(strip(page)).toContainText(`${heldSettings} settings in ${heldMods} mods`);
    await expect(strip(page)).toContainText(`${profileOf('Default').elsewhere} of mods not here`);
    await expect(strip(page)).toContainText(`Last restore: ${store.last.restored} restored in ${store.last.mods} mods`);
    await choose(page, 'TrueHUD');
    await expect(band(page)).toContainText(`${held[idOf('TrueHUD')]} settings remembered in Default`);
    await press(page, 'Escape');
    await choose(page, 'Atlas Map Markers');
    await expect(band(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('Restore all sends memoryRestore: the strip shows how far it has come, then what it did', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await press(page, 'KeyR');
    expect(await last(stage)).toBe('memoryRestore');
    await expect(strip(page)).toContainText(new RegExp(`Restoring settings: \\d of ${heldMods}`));
    await expect(strip(page)).toContainText(firstRestored);
    await stage.harness((h) => h.event('restoreEnd'));
    await expect(strip(page)).toContainText(`Restored ${heldSettings - failing} settings in ${heldMods} mods`);
    await expect(strip(page)).toContainText(`${failing} could not be restored`);
    expect(stage.errors).toEqual([]);
  });

  test("the pad's X restores every mod and its Y opens the profiles", async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await stage.harness((h) => h.input.tap('north'));
    await expect(page.getByRole('dialog', { name: 'Profile' })).toBeVisible();
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.getByRole('dialog')).toHaveCount(0);
    await stage.harness((h) => h.input.tap('west'));
    expect(await last(stage)).toBe('memoryRestore');
  });

  test('no mod opens while a restore runs: the strip says why, and mods open once it is done', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'newgame');
    await expect(strip(page)).toContainText(/Restoring settings: \d of \d/);
    await press(page, 'KeyE');
    await rows(page).filter({ hasText: sorted[2] }).click();
    await expect(strip(page)).toContainText('Mods open again once the restore is done.');
    expect((await said(stage)).some((m) => m.startsWith('open|'))).toBe(false);
    await expect(page.getByRole('listbox', { name: 'Pages' })).toHaveCount(0);
    await stage.harness((h) => h.event('restoreEnd'));
    await expect(strip(page)).toContainText(`Restored ${heldSettings - failing} settings`);
    await press(page, 'KeyE');
    await expect(page.getByRole('listbox', { name: 'Pages' })).toBeVisible();
    expect((await said(stage)).filter((m) => m.startsWith('open|'))).toHaveLength(1);
  });

  test('the profiles: switch to one, make a new one, and delete one after asking', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await press(page, 'KeyP');
    const dialog = page.getByRole('dialog', { name: 'Profile' });
    await expect(dialog).toContainText('Survival');
    await expect(dialog).toContainText('New profile…');
    await press(page, 'KeyS', 'KeyE');
    expect(await last(stage)).toBe('memoryProfile|Survival');
    const survival = profileOf('Survival');
    await expect(strip(page)).toContainText('Survival');
    await expect(strip(page)).toContainText(`${sum(survival.mods)} settings in ${Object.keys(survival.mods).length} mods`);

    // A new one: the last row, then its name, without the characters a profile's name may not have.
    await expect(page.getByRole('dialog')).toHaveCount(0);
    await press(page, 'KeyP', 'KeyS', 'KeyE');
    await expect(page.getByRole('dialog', { name: 'New profile' })).toBeVisible();
    await page.keyboard.type('Hard/Mode');
    await press(page, 'Enter');
    expect(await last(stage)).toBe('memoryProfile|HardMode');
    await expect(strip(page)).toContainText('HardMode');
    await expect(strip(page)).toContainText('Nothing remembered yet');

    // Delete it: T on its row asks first; Default cannot be deleted.
    await expect(page.getByRole('dialog')).toHaveCount(0);
    await press(page, 'KeyP');
    await expect(page.getByRole('dialog', { name: 'Profile' })).toBeVisible();
    await press(page, 'KeyT');
    await expect(page.getByText('Delete the profile HardMode?')).toBeVisible();
    await press(page, 'KeyE');
    expect(await last(stage)).toBe('memoryDelete|HardMode');
    await expect(strip(page)).toContainText('Default');
    await expect(page.getByRole('dialog')).toHaveCount(0);
    await press(page, 'KeyP');
    await expect(page.getByRole('dialog', { name: 'Profile' })).toBeVisible();
    await press(page, 'KeyT');
    await expect(page.getByText(/Delete the profile/)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('Forget all on a mod asks first, then sends memoryForget|<id>; its Restore sends memoryRestore|<id>', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const id = idOf('TrueHUD');
    await choose(page, 'TrueHUD');
    await band(page).getByRole('button', { name: 'Restore this mod' }).click();
    expect(await last(stage)).toBe(`memoryRestore|${id}`);
    await page.mouse.move(5, 5);
    await stage.harness((h) => h.event('restoreEnd'));
    await expect(band(page).getByRole('button', { name: 'Forget all' })).toBeVisible();
    // Right shows the mod's remembered settings; F forgets them all, after asking.
    await press(page, 'KeyD');
    expect(await said(stage)).toContain(`memorySettings|${id}`);
    await press(page, 'KeyF');
    await expect(page.getByText(`Forget the ${held[id]} settings Default remembers for TrueHUD?`)).toBeVisible();
    await press(page, 'Escape');
    await expect(page.getByRole('dialog')).toHaveCount(0);
    expect((await said(stage)).some((m) => m.startsWith('memoryForget|'))).toBe(false);
    await band(page).getByRole('button', { name: 'Forget all' }).click();
    await expect(page.getByRole('dialog')).toBeVisible();
    await press(page, 'KeyE');
    expect(await last(stage)).toBe(`memoryForget|${id}`);
    await expect(band(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test("a mod's remembered settings: shown with their page and value, and forgotten one at a time with T", async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const id = idOf('TrueHUD');
    const settings = page.getByRole('listbox', { name: 'Remembered settings' });
    await choose(page, 'TrueHUD');
    await band(page).getByRole('button', { name: 'Settings' }).click();
    await expect(settings.locator('.label')).toHaveCount(held[id]);
    // Down to the second, and T forgets it: the rest stay, the count goes down by one.
    await page.mouse.move(5, 5);
    await press(page, 'KeyS');
    const second = await settings.locator('.label').nth(1).textContent();
    await press(page, 'KeyT');
    expect(await said(stage)).toContain(`memoryForgetSetting|${id}|1`);
    await expect(settings.locator('.label')).toHaveCount(held[id] - 1);
    await expect(settings.locator('.label', { hasText: second })).toHaveCount(0);
    await expect(band(page)).toContainText(`${held[id] - 1} settings remembered`);
    // Escape goes back to the mods; the plate shows the mod's pages again.
    await press(page, 'Escape');
    await expect(settings).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('a restore that failed: the strip and F list the mods, and one chosen shows why each setting was not put back', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'failures');
    const failures = fixture.scenarios.failures.data.memory;
    const failing = failures.profiles.Default.failing;
    const names = Object.keys(failing).map(nameOfId).sort((a, b) => (a.toLowerCase() < b.toLowerCase() ? -1 : 1));
    await expect(strip(page)).toContainText(`${failures.last.failed} failed`);
    // F opens the mods, by name, with how many of each.
    await press(page, 'KeyF');
    const dialog = page.getByRole('dialog', { name: 'Not restored' });
    await expect(dialog).toBeVisible();
    for (const [mod, n] of Object.entries(failing)) await expect(dialog).toContainText(`${nameOfId(mod)} — ${n} setting${n === 1 ? '' : 's'}`);
    // The first chosen: its settings are shown, the first not put back chosen, each with why.
    await press(page, 'KeyE');
    const first = names[0];
    await expect(page.locator('.detail')).toContainText(first);
    const settings = page.getByRole('listbox', { name: 'Remembered settings' });
    await expect(settings).toContainText('Not restored: ');
    await expect(band(page)).toContainText(`${failing[idOf(first)]} not restored`);
    // Forgetting a failed setting takes it off the count.
    await page.mouse.move(5, 5);
    await press(page, 'KeyT');
    await expect(band(page)).toContainText(`${failing[idOf(first)] - 1} not restored`);
    // The strip's "failed" opens the list too.
    await press(page, 'Escape');
    await strip(page).getByRole('button', { name: /failed/ }).click();
    await expect(dialog).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('Clear all asks first, then sends memoryClear: the profile holds nothing', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const total = heldSettings + profileOf('Default').elsewhere;
    await strip(page).getByRole('button', { name: 'Clear all' }).click();
    await expect(page.getByText(`Forget all ${total} settings Default remembers, of every mod?`)).toBeVisible();
    await press(page, 'Escape');
    expect(await said(stage)).not.toContain('memoryClear');
    // From the profiles too, for the keys and the pad: its last row.
    await press(page, 'KeyP');
    const profiles = page.getByRole('dialog', { name: 'Profile' });
    await expect(profiles).toContainText('Clear Default…');
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    await expect(page.getByText(`Forget all ${total} settings Default remembers, of every mod?`)).toBeVisible();
    await press(page, 'KeyE');
    expect(await last(stage)).toBe('memoryClear');
    await expect(strip(page)).toContainText('Nothing remembered yet');
    await expect(strip(page).getByRole('button', { name: 'Clear all' })).toHaveCount(0);
    await expect(band(page)).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('an option changed in a mod is remembered in the active profile', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    await openMod(page, 'TrueHUD');
    await expect(option(page, 'Enable Actor Info Bars')).toContainText('On');
    await press(page, 'KeyE'); // the toggle the page opens on
    await expect(option(page, 'Enable Actor Info Bars')).toContainText('Off');
    await press(page, 'Tab');
    expect(await last(stage)).toBe('leave');
    await expect(band(page)).toContainText(`${held[idOf('TrueHUD')] + 1} settings remembered`);
    await expect(strip(page)).toContainText(`${heldSettings + 1} settings in ${heldMods} mods`);
  });

  test('excluding a mod from memory hides Restore, skips recording new changes, and can be undone with Include', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const id = idOf('TrueHUD');
    await choose(page, 'TrueHUD');
    const before = held[id];

    // Exclude via header button (or KeyX): sends memoryExclude, shows Excluded tag, hides Restore this mod.
    await page.locator('.detail').getByRole('button', { name: 'Exclude from memory' }).click();
    expect(await last(stage)).toBe(`memoryExclude|${id}`);
    await expect(page.locator('.detail')).toContainText('Excluded');
    await expect(band(page)).toContainText('Excluded from memory');
    await expect(band(page).getByRole('button', { name: 'Restore this mod' })).toHaveCount(0);

    // Changing an option while excluded is not recorded.
    await press(page, 'KeyE');
    await expect(option(page, 'Enable Actor Info Bars')).toBeVisible();
    await press(page, 'KeyE', 'Tab');
    await expect(band(page)).toContainText(`${before} settings held`);

    // Include again with KeyX: sends memoryInclude and restores normal memory controls.
    await press(page, 'KeyX');
    expect(await last(stage)).toBe(`memoryInclude|${id}`);
    await expect(band(page)).toContainText(`${before} settings remembered in Default`);
    await expect(band(page).getByRole('button', { name: 'Restore this mod' })).toBeVisible();
    expect(stage.errors).toEqual([]);
  });
});

test.describe('mcm: gold / silver / bronze stars', () => {
  async function selectMod(page, name) {
    await press(page, 'Space');
    await page.keyboard.type(name.toLowerCase());
    await press(page, 'Enter', 'Escape');
    await expect(page.locator('.detail')).toContainText(name);
  }

  test('starring mods orders Gold, Silver, Bronze at the top ahead of alphabetical mods and keeps selection', async ({ page }) => {
    const stage = await openStage(page, 'mcm', 'typical');
    const modA = sorted[sorted.length - 1];
    const modB = sorted[sorted.length - 2];
    const modC = sorted[sorted.length - 3];

    // Pin modA as Bronze via the detail panel pill.
    await selectMod(page, modA);
    await page.locator('.star-bar').getByRole('button', { name: 'Bronze' }).click();
    expect(await last(stage)).toBe(`star|${idOf(modA)}|1`);
    await expect(rows(page).first()).toHaveText(modA);
    await expect(page.locator('.detail')).toContainText(modA);

    // Pin modB as Silver via the detail panel pill: moves ahead of Bronze.
    await selectMod(page, modB);
    await page.locator('.star-bar').getByRole('button', { name: 'Silver' }).click();
    expect(await last(stage)).toBe(`star|${idOf(modB)}|2`);
    await expect(rows(page).first()).toHaveText(modB);
    await expect(rows(page).nth(1)).toHaveText(modA);

    // Pin modC as Gold via KeyQ: None -> Gold, moves to the very top and stays selected.
    await selectMod(page, modC);
    await press(page, 'KeyQ');
    expect(await last(stage)).toBe(`star|${idOf(modC)}|3`);
    await expect(rows(page).first()).toHaveText(modC);
    await expect(rows(page).nth(1)).toHaveText(modB);
    await expect(rows(page).nth(2)).toHaveText(modA);
    await expect(rows(page).nth(3)).toHaveText(sorted[0]);

    // Pressing KeyQ again cycles Gold -> Silver -> Bronze -> None on the same mod.
    await press(page, 'KeyQ');
    expect(await last(stage)).toBe(`star|${idOf(modC)}|2`);
    await press(page, 'KeyQ');
    expect(await last(stage)).toBe(`star|${idOf(modC)}|1`);
    await press(page, 'KeyQ');
    expect(await last(stage)).toBe(`star|${idOf(modC)}|0`);
    await expect(page.locator('.detail')).toContainText(modC);

    // Jump back to the top of the list: modB (Silver) and modA (Bronze) stay pinned ahead of sorted[0].
    await press(page, 'Home');
    await expect(rows(page).first()).toHaveText(modB);
    await expect(rows(page).nth(1)).toHaveText(modA);
    await expect(rows(page).nth(2)).toHaveText(sorted[0]);

    // Clicking the row star button cycles without opening the mod.
    const beforeOpen = (await said(stage)).filter((m) => m.startsWith('open|')).length;
    await page.locator('.mod-row').first().locator('.row-star').click();
    expect(await last(stage)).toBe(`star|${idOf(modB)}|1`);
    expect((await said(stage)).filter((m) => m.startsWith('open|')).length).toBe(beforeOpen);

    // Clicking the active pill in the detail bar clears the star.
    await page.locator('.star-bar').getByRole('button', { name: 'Bronze' }).click();
    expect(await last(stage)).toBe(`star|${idOf(modB)}|0`);
    expect(stage.errors).toEqual([]);
  });
});
