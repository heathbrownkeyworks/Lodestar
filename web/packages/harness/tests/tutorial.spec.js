import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('tutorial', () => {
  test('renders inline keycaps, quick-reference controls strip, and dismisses cleanly', async ({ page }) => {
    const stage = await openStage(page, 'tutorial', 'enchanting');
    await expect(page.getByRole('dialog', { name: 'Arcane Enchanter' })).toBeVisible();
    await expect(page.locator('.kicker')).toHaveText(/Tutorial · Enchanting/i);
    await expect(page.locator('.ctrl-chip')).toHaveCount(3);
    await page.keyboard.press('KeyE');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(stage.errors).toEqual([]);
  });

  test('renders long survival tutorial with scroll support and no controls strip', async ({ page }) => {
    const stage = await openStage(page, 'tutorial', 'survival');
    await expect(page.getByRole('dialog', { name: 'Survival Mode' })).toBeVisible();
    await expect(page.locator('.ctrl-chip')).toHaveCount(0);
    await expect(page.getByText('Scroll', { exact: true })).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('capture 4-theme design previews', async ({ page, browserName }, testInfo) => {
    test.skip(browserName !== 'chromium', 'Preview captures only need chromium');
    const shots = [
      { scenario: 'enchanting', theme: 'skyrim', backdrop: 'dungeon', file: 'tutorial-preview-skyrim.png' },
      { scenario: 'shouts', theme: 'regal', backdrop: 'tundra', input: 'pad', file: 'tutorial-preview-regal.png' },
      { scenario: 'survival', theme: 'obsidian', backdrop: 'snow', file: 'tutorial-preview-obsidian.png' },
      { scenario: 'favorites', theme: 'frost', backdrop: 'snow', file: 'tutorial-preview-frost.png' },
    ];
    for (const s of shots) {
      const opts = { theme: s.theme, backdrop: s.backdrop, ...(s.input ? { input: s.input } : {}) };
      await openStage(page, 'tutorial', s.scenario, opts);
      await page.evaluate(() => document.fonts?.ready);
      await page.waitForTimeout(350);
      await page.screenshot({ path: testInfo.outputPath(s.file) });
    }
  });
});
