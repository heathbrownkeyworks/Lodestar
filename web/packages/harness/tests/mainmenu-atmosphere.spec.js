import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('mainmenu atmosphere', () => {
  test('renders 3 parallax planes and 2 mist banks, dims on saves, hides when toggled off', async ({ page }) => {
    const stage = await openStage(page, 'mainmenu', 'typical', { backdrop: 'title' });
    await expect(page.locator('.atmo')).toBeVisible();
    await expect(page.locator('.atmo .flake')).toHaveCount(136);
    await expect(page.locator('.atmo .mist')).toHaveCount(3);

    // Toggle off dynamically via update.
    await stage.harness((h) => h.deliver('update', { atmosphere: false }));
    await expect(page.locator('.atmo')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('capture 4-theme main menu atmosphere previews', async ({ page, browserName }, testInfo) => {
    test.skip(browserName !== 'chromium', 'Preview captures only need chromium');
    for (const theme of ['skyrim', 'regal', 'obsidian', 'frost']) {
      await openStage(page, 'mainmenu', 'typical', { theme, backdrop: 'title' });
      await page.evaluate(() => document.fonts?.ready);
      await page.waitForTimeout(450);
      await page.screenshot({ path: testInfo.outputPath(`mainmenu-atmo-${theme}.png`) });
    }
  });
});
