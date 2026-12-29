// The card of the selected item (ui/src/components/ItemCard.svelte), in the menus that show one: what it draws of the
// game's card for each kind of thing, that the game's markup is read and never run, and that the worst data
// stays inside it. Items are found by what the page tells the game is selected.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// The menu, once the page has the list and has told the game its selection.
async function open(page, menu, scenario) {
  const stage = await openStage(page, menu, scenario);
  await expect.poll(async () => (await said(stage)).some((text) => text.startsWith('select|'))).toBe(true);
  return stage;
}

// Where the selection is and where the wanted item is, in the list as the page shows it when it comes up:
// the other side's items in a menu with two sides, by name and then by index. `starts` is how the item's name
// begins.
const places = (stage, starts) =>
  stage.harness((h, starts) => {
    const updates = h.received('update');
    let items = null;
    for (let at = updates.length - 1; at >= 0 && !items; at -= 1) items = JSON.parse(updates[at]).items ?? null;
    const index = Number(h.sent('menu').findLast((text) => text.startsWith('select|'))?.slice(7) ?? -1);
    const sides = items.some((row) => row.mine) && items.some((row) => !row.mine);
    const rows = (sides ? items.filter((row) => !row.mine) : items).sort((a, b) => a.text.localeCompare(b.text) || a.index - b.index);
    return { now: rows.findIndex((row) => row.index === index), wanted: rows.findIndex((row) => row.text.startsWith(starts)) };
  }, starts);

// Moves the selection to the first item whose name begins so: a page of rows at a time while it is far off,
// then a row at a time.
async function goTo(page, stage, starts) {
  for (let step = 0; step < 600; step += 1) {
    const { now, wanted } = await places(stage, starts);
    if (wanted < 0) break;
    if (now === wanted) return;
    const by = wanted - now;
    await page.keyboard.press(Math.abs(by) > 14 ? (by > 0 ? 'PageDown' : 'PageUp') : by > 0 ? 'KeyS' : 'KeyW');
  }
  throw new Error(`"${starts}" was never selected`);
}

// What of the card lies outside its plate, and where the plate is on the screen. The plate's gold knots sit
// astride its corners, and a text that is cut short keeps the rest of itself out of sight: neither counts,
// nor does a part that is not drawn at all.
const measured = (stage) =>
  stage.frame.locator('.itemcard:not(.brief)').evaluate((card) => {
    const plate = card.querySelector('.panel').getBoundingClientRect();
    const outside = [...card.querySelectorAll('*')]
      .filter((part) => !part.matches('.corner, .prose *'))
      .filter((part) => {
        const box = part.getBoundingClientRect();
        if (!box.width && !box.height) return false;
        return box.left < plate.left - 1 || box.right > plate.right + 1 || box.top < plate.top - 1 || box.bottom > plate.bottom + 1;
      })
      .map((part) => `${part.tagName.toLowerCase()}.${part.className}`);
    const sheet = card.closest('.sheet').getBoundingClientRect();
    return { outside, top: plate.top, bottom: plate.bottom, sheetTop: sheet.top, sheetBottom: sheet.bottom, screen: window.innerHeight };
  });

test.describe('item card', () => {
  test("a weapon's damage and an armor's rating stand large, with weight and value beside them", async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Skyforge Steel Sword');
    await expect(card.locator('h2')).toHaveText('Skyforge Steel Sword');
    await expect(card.locator('.lead')).toHaveText(/^\s*11\s*Damage\s*$/);
    await expect(card.locator('.fact')).toHaveText([/^\s*12\s*Weight\s*$/, /^\s*70\s*Value\s*$/]);

    await goTo(page, stage, 'Steel Plate Armor');
    await expect(card.locator('.lead')).toHaveText(/^\s*40\s*Heavy Armor\s*$/);
    await expect(card.locator('.fact')).toHaveText([/^\s*38\s*Weight\s*$/, /^\s*625\s*Value\s*$/]);
    expect(stage.errors).toEqual([]);
  });

  test("the game's markup is read: a number is set apart, and no tag is drawn", async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Potion of Healing');
    await expect(card.locator('.prose')).toHaveText('Restore 50 points of Health.');
    await expect(card.locator('.prose strong')).toHaveText('50');
    expect(await card.innerText()).not.toMatch(/<font|EverywhereBoldFont|<\//);

    // An enchanted weapon says so, and shows its charge.
    await goTo(page, stage, 'Dawnbreaker');
    await expect(card.locator('.prose strong')).toHaveText('10');
    await expect(card.locator('.marks')).toHaveText(/Enchanted/);
    await expect(card.getByRole('meter', { name: 'Charge' })).toHaveAttribute('aria-valuemax', '2100');
    expect(await card.innerText()).not.toMatch(/<font|EverywhereBoldFont|<\//);
  });

  test("an ingredient's effects are listed, the unknown ones as unknown", async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Blue Mountain Flower');
    await expect(card.locator('.trait')).toHaveText(['Restore Health', 'Fortify Conjuration', 'Unknown', 'Unknown']);
    await expect(card.locator('.trait.unknown')).toHaveCount(2);
    await expect(card.locator('.trait').nth(1)).not.toHaveClass(/unknown/);

    await goTo(page, stage, 'Void Salts');
    await expect(card.locator('.trait.unknown')).toHaveCount(4);
  });

  test("a shout's words are three steps, the locked ones told apart, each with its recharge", async ({ page }) => {
    const stage = await open(page, 'magic', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Fire Breath');
    await expect(card.locator('.word')).toHaveText([/Yol\s*Fire\s*Recharge 30 s/, /Toor\s*Inferno\s*Recharge 50 s/, /Shul\s*Sun\s*Recharge 100 s/]);
    await expect(card.locator('.word.locked')).toHaveCount(2);
    await expect(card.locator('.word').first()).not.toHaveClass(/locked/);
    // A locked word is drawn with a lock, an unlocked one with the word wall.
    const icons = await card.locator('.word img').evaluateAll((images) => images.map((image) => image.getAttribute('src').split('/').pop()));
    expect(icons).toEqual(['word-of-power.png', 'locked.png', 'locked.png']);
    // A shout's cost is its recharge, not magicka.
    await expect(card.locator('.lead')).toHaveCount(0);

    await goTo(page, stage, 'Unrelenting Force');
    await expect(card.locator('.word')).toHaveCount(3);
    await expect(card.locator('.word.locked')).toHaveCount(0);
  });

  test("a spell's cost and an effect's time left stand large", async ({ page }) => {
    const stage = await open(page, 'magic', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Fireball');
    await expect(card.locator('.lead')).toHaveText(/^\s*133\s*Cost\s*$/);
    await expect(card.locator('.fact')).toHaveText([/Adept\s*Level/, /0\.5 s\s*Cast time/]);

    await page.getByRole('tab', { name: 'Effects' }).click();
    await goTo(page, stage, 'Blessing of Talos');
    await expect(card.locator('.lead')).toHaveText(/^\s*5 hours 59 minutes\s*Left\s*$/);
    // An effect that does not end says nothing of time.
    await goTo(page, stage, 'Resist Frost');
    await expect(card.locator('.prose')).toHaveText('Your Nord blood gives you 50% resistance to frost.');
    await expect(card.locator('.lead')).toHaveCount(0);
  });

  test('the chance of taking an item from a pocket is on its card', async ({ page }) => {
    const stage = await open(page, 'container', 'pickpocket');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Steel Dagger');
    await expect(card.getByRole('meter', { name: 'Chance to take it unseen' })).toHaveAttribute('aria-valuenow', '43');
    await expect(card).toContainText('43%');
  });

  test('the card with every field stays on the screen, and nothing of it lies outside its plate', async ({ page }) => {
    const stage = await open(page, 'inventory', 'stress');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, '[Armor] Ebony Mail of the Eternal Daedric Champion');
    await expect(card.locator('.lead')).toHaveText(/^\s*9,999\s*Heavy Armor\s*$/);
    await expect(card.locator('.marks')).toHaveText(/Enchanted\s*Poisoned\s*Stolen/);
    await expect(card.locator('.prose').first()).toContainText('your pride by 1e21%.');
    await expect(card).toContainText('2,147,483,647');
    await expect(card).toContainText('0%');
    expect(await card.innerText()).not.toMatch(/<font|<b>|<br/);

    const { outside, top, bottom, sheetTop, sheetBottom, screen } = await measured(stage);
    expect(outside).toEqual([]);
    expect(bottom).toBeLessThanOrEqual(screen);
    expect(bottom).toBeLessThanOrEqual(sheetBottom + 1);
    expect(top).toBeGreaterThanOrEqual(sheetTop - 1);

    // A name of one word 240 letters long is cut short inside the plate.
    await goTo(page, stage, 'W'.repeat(40));
    await expect(card.locator('.lead')).toHaveText(/^\s*1\s*Damage\s*$/);
    expect((await measured(stage)).outside).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('a long text is cut short, and the card with it stays on the screen', async ({ page }) => {
    const stage = await open(page, 'magic', 'stress');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'A spell whose name is a whole sentence');
    await expect(card.locator('.prose')).toHaveClass(/cut/);
    const { outside, top, sheetTop } = await measured(stage);
    expect(outside).toEqual([]);
    expect(top).toBeGreaterThanOrEqual(sheetTop - 1);

    // Every field a spell's card can have, at once.
    await goTo(page, stage, "[Apocalypse] Ocato's Preparation");
    await expect(card.locator('.lead').first()).toHaveText(/^\s*2,147,483,647\s*Cost\s*$/);
    const all = await measured(stage);
    expect(all.outside).toEqual([]);
    expect(all.top).toBeGreaterThanOrEqual(all.sheetTop - 1);
  });

  test('a script in an effect is drawn as text and does not run', async ({ page }) => {
    const dialogs = [];
    page.on('dialog', (dialog) => {
      dialogs.push(dialog.message());
      dialog.dismiss();
    });
    const stage = await open(page, 'magic', 'stress');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    // The spell whose effect is '<script>alert(1)</script>', and whose name has an image that would run one.
    await goTo(page, stage, '<b>Bold</b> & <i>italic</i> <img src=x onerror=alert(1)>');
    await expect(card.locator('.prose')).toHaveText('alert(1)');
    await expect(card.locator('h2')).toContainText('<img src=x onerror=alert(1)>');
    await expect(card.locator('script, img[src="x"], b, i')).toHaveCount(0);
    expect(dialogs).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('an item the game has no card for shows its heading, weight and value, and no more', async ({ page }) => {
    const stage = await open(page, 'inventory', 'stress');
    const card = stage.frame.locator('.itemcard:not(.brief)');

    await goTo(page, stage, 'Has no card');
    await expect(card.locator('h2')).toHaveText('Has no card');
    await expect(card.locator('.fact')).toHaveText([/^\s*4\s*Weight\s*$/, /^\s*4\s*Value\s*$/]);
    await expect(card.locator('.part')).toHaveCount(1);
  });

  test('the heading stays where it is while the card of the next item is on its way', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const card = stage.frame.locator('.itemcard:not(.brief)');
    await goTo(page, stage, 'Steel Plate Boots');
    await expect(card.locator('.lead')).toHaveText(/14\s*Heavy Armor/);

    // Where the heading is after every change to the page, between one piece of armor and the next: their
    // cards are as tall as each other.
    await card.evaluate((shown) => {
      const page = shown.ownerDocument;
      const tops = (page.defaultView.__tops = []);
      const note = () => {
        const heading = page.querySelector('.itemcard:not(.brief) h2');
        if (heading) tops.push(Math.round(heading.getBoundingClientRect().top));
      };
      note();
      new MutationObserver(note).observe(page.body, { childList: true, subtree: true, attributes: true, characterData: true });
    });
    await page.keyboard.press('KeyS');
    await expect(card.locator('h2')).toHaveText('Steel Plate Gauntlets');
    await expect(card.locator('.lead')).toHaveText(/14\s*Heavy Armor/);
    const tops = await card.evaluate((shown) => shown.ownerDocument.defaultView.__tops);
    expect(tops.length).toBeGreaterThan(1);
    expect([...new Set(tops)]).toHaveLength(1);
  });

  test('quest items show quest-marker badge in the inventory list and Quest Item tag on the item card', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const items = [
      { index: 0, text: 'Dragonstone', count: 1, equipState: 0, favorite: false, enabled: true, filter: 512, type: 32, value: 0, weight: 25, mine: true, stolen: false, quest: true },
      { index: 1, text: 'Iron Ingot', count: 3, equipState: 0, favorite: false, enabled: true, filter: 512, type: 32, value: 7, weight: 1, mine: true, stolen: false },
    ];
    await stage.harness((h, payload) => h.deliver('update', payload), { items, rev: 99 });
    await stage.harness((h) => h.deliver('update', { of: 0, card: { name: 'Dragonstone', value: 0, weight: 25 } }));

    const questRow = stage.frame.getByRole('option', { name: /Dragonstone/ });
    const plainRow = stage.frame.getByRole('option', { name: /Iron Ingot/ });
    await expect(questRow.locator('img[src*="quest-marker.png"]')).toBeVisible();
    await expect(plainRow.locator('img[src*="quest-marker.png"]')).toHaveCount(0);

    const card = stage.frame.locator('.itemcard:not(.brief)');
    await expect(card.locator('.marks')).toContainText('Quest Item');
    await expect(card.locator('.marks img[src*="quest-marker.png"]')).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('enchanted gear shows known vs learnable badges/tags and skill books show the skill taught', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const items = [
      { index: 0, text: 'Blade of Fiery Souls', count: 1, equipState: 0, favorite: false, enabled: true, filter: 2, type: 41, value: 450, weight: 9, mine: true, stolen: false, tint: 'enchanted', enchantStatus: 'learnable' },
      { index: 1, text: 'Ring of Minor Health', count: 1, equipState: 0, favorite: false, enabled: true, filter: 4, type: 26, value: 220, weight: 0.3, mine: true, stolen: false, tint: 'enchanted', enchantStatus: 'known' },
      { index: 2, text: 'Cherim\'s Heart of Anequina', count: 1, equipState: 0, favorite: false, enabled: true, filter: 64, type: 27, value: 55, weight: 1, mine: true, stolen: false, tint: 'consumable', read: true, teachesSkill: 'Smithing', skillArt: 'skill-smithing' },
    ];
    await stage.harness((h, payload) => h.deliver('update', payload), { items, rev: 100 });
    await stage.harness((h) => h.deliver('update', { of: 0, card: { type: 2, name: 'Blade of Fiery Souls', damage: 12, value: 450, weight: 9, effects: 'Burns target for 10 points.' } }));

    const learnRow = stage.frame.getByRole('option', { name: /Blade of Fiery Souls/ });
    const knownRow = stage.frame.getByRole('option', { name: /Ring of Minor Health/ });
    const bookRow = stage.frame.getByRole('option', { name: /Cherim's Heart/ });

    await expect(learnRow.locator('img[src*="disenchant.png"]')).toBeVisible();
    await expect(knownRow.locator('img[src*="enchanted.png"]')).toBeVisible();
    await expect(bookRow.locator('img[src*="skill-smithing.png"]')).toBeVisible();
    await expect(bookRow).toContainText('Teaches Smithing');
    await expect(bookRow.locator('[data-part="read"]')).toBeVisible();

    const card = stage.frame.locator('.itemcard:not(.brief)');
    await expect(card.locator('.marks')).toContainText('Enchanted · Learnable');

    await page.keyboard.press('KeyS');
    await stage.harness((h) => h.deliver('update', { of: 2, card: { type: 4, name: 'Cherim\'s Heart of Anequina', value: 55, weight: 1 } }));
    await expect(card.locator('.marks')).toContainText('Teaches Smithing');
    await expect(card.locator('.marks')).toContainText('Read');

    await page.keyboard.press('KeyS');
    await stage.harness((h) => h.deliver('update', { of: 1, card: { type: 1, name: 'Ring of Minor Health', armor: 0, value: 220, weight: 0.3, effects: 'Increases Health by 20 points.' } }));
    await expect(card.locator('.marks')).toContainText('Enchanted · Known');
    expect(stage.errors).toEqual([]);
  });

  test('3D item preview supports mouse drag rotation, scroll/Z zoom, WASD rotate while zoomed, and Esc exits zoom', async ({ page }) => {
    const stage = await open(page, 'inventory', 'typical');
    const preview = stage.frame.locator('.preview');
    await expect(preview).toBeVisible();

    // Drag across the 3D preview area -> sends previewRotate|<dx>|<dy>.
    const box = await preview.boundingBox();
    expect(box).not.toBeNull();
    const cx = box.x + box.width / 2;
    const cy = box.y + box.height / 2;
    await page.mouse.move(cx, cy);
    await page.mouse.down();
    await page.mouse.move(cx + 45, cy - 20, { steps: 3 });
    await page.mouse.up();
    await expect.poll(async () => (await said(stage)).some((m) => /^previewRotate\|-?\d+\|-?\d+$/.test(m))).toBe(true);

    // Press Z to zoom in -> sends previewZoom, fades panels, keeps menu open.
    await page.keyboard.press('KeyZ');
    await expect(preview).toHaveClass(/zoomed/);
    await expect(stage.frame.locator('.menu')).toHaveClass(/zoomed/);

    // WASD rotates while zoomed.
    await page.keyboard.press('KeyD');
    await expect.poll(async () => (await said(stage)).includes('previewRotate|24|0')).toBe(true);

    // Escape exits zoom without closing Inventory.
    await page.keyboard.press('Escape');
    await expect(preview).not.toHaveClass(/zoomed/);
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    // Magic menu has no 3D preview hit zone.
    const magic = await open(page, 'magic', 'typical');
    await expect(magic.frame.locator('.preview')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
    expect(magic.errors).toEqual([]);
  });
});
