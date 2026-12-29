import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('read books indicator', () => {
  test('inventory: read books show dimmed label and small eye icon while unread books stay bright', async ({ page }, testInfo) => {
    const stage = await openStage(page, 'inventory', 'typical');

    const items = [
      { index: 0, text: 'The Book of the Dragonborn', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 12, weight: 1, mine: true, stolen: false, read: true },
      { index: 1, text: 'The Lusty Argonian Maid, v1', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 15, weight: 1, mine: true, stolen: false },
      { index: 2, text: 'Mystery of Talara, v 3', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 50, weight: 1, mine: true, stolen: false, tint: 'consumable', read: true },
      { index: 3, text: 'Spell Tome: Ice Spike', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 96, weight: 1, mine: true, stolen: false, art: 'spell-tome', tint: 'consumable' },
      { index: 4, text: 'Biography of Barenziah, v1', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 20, weight: 1, mine: true, stolen: false, read: true },
      { index: 5, text: 'Letter from a Friend', count: 1, equipState: 0, favorite: false, enabled: true, filter: 128, type: 27, value: 0, weight: 0, mine: true, stolen: false, art: 'note' },
    ];
    await stage.harness((h, payload) => h.deliver('update', payload), { items, rev: 99 });

    const readSelected = page.getByRole('option', { name: /Biography of Barenziah, v1/ });
    const readUnselected = page.getByRole('option', { name: /The Book of the Dragonborn/ });
    const unread = page.getByRole('option', { name: /The Lusty Argonian Maid, v1/ });

    await expect(readSelected.locator('[data-part="read"]')).toBeVisible();
    await expect(readUnselected.locator('[data-part="read"]')).toBeVisible();
    await expect(unread.locator('[data-part="read"]')).toHaveCount(0);

    await expect.poll(() => readUnselected.locator('[data-part="label"]').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(0.62, 2);
    await expect.poll(() => readSelected.locator('[data-part="label"]').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(0.82, 2);
    await expect.poll(() => unread.locator('[data-part="label"]').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(1, 2);

    await page.screenshot({ path: testInfo.outputPath('read-books-inventory.png'), clip: { x: 40, y: 40, width: 860, height: 640 } });
    expect(stage.errors).toEqual([]);
  });

  test('quickloot: read books show dimmed label + eye icon without duplicate read art badge; unread keeps new badge', async ({ page }, testInfo) => {
    const stage = await openStage(page, 'quickloot', 'typical');

    const payload = {
      id: 42,
      title: 'Bookshelf',
      steal: false,
      empty: false,
      carry: { now: 132, most: 300 },
      keys: { take: ['KeyE'], takeAll: ['KeyR'], search: ['KeyQ'] },
      pad: { take: 'A', takeAll: 'X', search: 'Back' },
      device: 'keys',
      settings: { columns: 'vw', maxRows: 7, minRows: 0, sort: 'name', anchor: 'center', opacity: 100, emptyOpacity: 30, scale: 1, offsetX: 0, offsetY: 0 },
      items: [
        { index: 0, text: 'A Brief History of the Empire, v1', count: 1, type: 27, value: 15, weight: 1, stolen: false, enchanted: 0, book: 'read', quest: false, gold: false, art: 'cat-books' },
        { index: 1, text: 'Songs of the Return, v2', count: 1, type: 27, value: 15, weight: 1, stolen: false, enchanted: 0, book: 'unread', quest: false, gold: false, art: 'cat-books' },
        { index: 2, text: 'Spell Tome: Oakflesh', count: 1, type: 27, value: 90, weight: 1, stolen: false, enchanted: 0, book: 'read', quest: false, gold: false, art: 'spell-tome', tint: 'consumable' },
        { index: 3, text: 'Spell Tome: Firebolt', count: 1, type: 27, value: 110, weight: 1, stolen: false, enchanted: 0, book: 'unread', quest: false, gold: false, art: 'spell-tome', tint: 'consumable' },
      ],
    };
    await stage.harness((h, p) => h.deliver('quickloot', p), payload);

    const readRow = stage.frame.getByRole('listitem').filter({ hasText: 'Spell Tome: Oakflesh' });
    const unreadRow = stage.frame.getByRole('listitem').filter({ hasText: 'Songs of the Return, v2' });

    await expect(readRow.locator('[data-part="read"]')).toBeVisible();
    await expect(readRow.locator('img[src*="read.png"]')).toHaveCount(0);
    await expect(unreadRow.locator('[data-part="read"]')).toHaveCount(0);
    await expect(unreadRow.locator('img[src*="new.png"]')).toBeVisible();

    await expect.poll(() => readRow.locator('[data-part="label"]').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(0.62, 2);
    await expect.poll(() => unreadRow.locator('[data-part="label"]').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(1, 2);

    const box = await stage.frame.getByRole('region', { name: 'Bookshelf' }).boundingBox();
    await page.screenshot({ path: testInfo.outputPath('read-books-quickloot.png'), clip: { x: Math.max(0, box.x - 20), y: Math.max(0, box.y - 20), width: box.width + 40, height: box.height + 40 } });
    expect(stage.errors).toEqual([]);
  });

  test('cheats: read books in item list show dimmed label and eye icon', async ({ page }) => {
    const stage = await openStage(page, 'cheats', 'typical');

    await page.keyboard.press('KeyE');
    await expect(page.getByRole('option').first()).toBeVisible();
    const items = [
      { formId: 0x0001ad11, name: 'The Argonian Account, Book 1', text: 'The Argonian Account, Book 1', category: 'books', type: 27, filter: 128, weight: 1, value: 15, read: true },
      { formId: 0x0001ad12, name: 'The Argonian Account, Book 2', text: 'The Argonian Account, Book 2', category: 'books', type: 27, filter: 128, weight: 1, value: 15 },
    ];
    await stage.harness((h, list) => h.deliver('update', { items: { entry: '0:weapons', list } }), items);

    const readRow = page.getByRole('option', { name: /The Argonian Account, Book 1/ });
    const unreadRow = page.getByRole('option', { name: /The Argonian Account, Book 2/ });
    await expect(readRow.locator('[data-part="read"]')).toBeVisible();
    await expect(unreadRow.locator('[data-part="read"]')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('console inspector: read books in Inv tab show dimmed label and eye icon', async ({ page }) => {
    const stage = await openStage(page, 'console', 'typical');
    await stage.harness((h) => {
      h.deliver('update', {
        inspectedForm: {
          isRef: false,
          id: '000A2C94',
          baseId: '000A2C8E',
          name: 'Lydia',
          formType: 'NPC_',
          isContainer: true,
          inventory: [
            { id: '0001B001', name: 'Kolb & the Dragon', type: 'BOOK', count: 1, value: 10, weight: 1, equipped: false, enchanted: false, read: true, mod: 'Skyrim.esm' },
            { id: '0001B002', name: 'Ahzirr Traajijazeri', type: 'BOOK', count: 1, value: 12, weight: 1, equipped: false, enchanted: false, read: false, mod: 'Skyrim.esm' },
          ],
        },
      });
    });

    await page.locator('.inspector .tab', { hasText: 'Inv' }).click();
    const readRow = page.locator('.inv-row', { hasText: 'Kolb & the Dragon' });
    const unreadRow = page.locator('.inv-row', { hasText: 'Ahzirr Traajijazeri' });
    await expect(readRow.locator('[data-part="read"]')).toBeVisible();
    await expect(unreadRow.locator('[data-part="read"]')).toHaveCount(0);
    await expect.poll(() => readRow.locator('.item-label').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(0.62, 2);
    await expect.poll(() => unreadRow.locator('.item-label').evaluate((el) => Number(getComputedStyle(el).opacity))).toBeCloseTo(1, 2);
    expect(stage.errors).toEqual([]);
  });
});
