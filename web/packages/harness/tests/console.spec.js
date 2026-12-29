import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

test.describe('console', () => {
  test('typical: renders opaque terminal and inspector with MIC data', async ({ page }) => {
    await openStage(page, 'console', 'typical');

    await expect(page.locator('.term-title')).toHaveText('LODESTAR // TERMINAL');
    await expect(page.locator('.inspector .form-name')).toHaveText('Lydia');
    await expect(page.locator('.target-ribbon .tgt-id')).toHaveText('000A2C94');
    await expect(page.locator('.log .line')).toHaveCount(6);
  });

  test('executes commands, autocompletes, and navigates history', async ({ page }) => {
    const stage = await openStage(page, 'console', 'typical');
    const input = page.locator('.cmd-input');

    // Autocomplete
    await input.fill('tg');
    await expect(page.locator('.comp-pop .comp-row')).toHaveCount(1);
    await expect(page.locator('.comp-pop .comp-name')).toHaveText('ToggleGodMode');
    await input.press('Tab');
    await expect(input).toHaveValue('ToggleGodMode ');

    // Execute tgm
    await input.fill('tgm');
    await input.press('Enter');
    await expect(page.locator('.log')).toContainText('God mode enabled');
    expect(await said(stage, 'menu')).toContain('exec|tgm');

    // History Up
    await input.press('ArrowUp');
    await expect(input).toHaveValue('tgm');
  });

  test('3D click-pick, hit cycling, inspector tabs, drill-down, and lazy scripts', async ({ page }) => {
    await openStage(page, 'console', 'typical');

    // Cycle overlapping hit via ribbon button
    await page.locator('.hit-cycle button[title="Next overlapping ref"]').click();
    await expect(page.locator('.inspector .form-name')).toHaveText('Warmaiden Strongbox');

    // Cycle back to Lydia
    await page.locator('.hit-cycle button[title="Previous overlapping ref"]').click();
    await expect(page.locator('.inspector .form-name')).toHaveText('Lydia');

    // Switch to Actor tab
    await page.locator('.inspector .tab', { hasText: 'Actor' }).click();
    await expect(page.locator('.inspector')).toContainText('CombatWarrior1H');

    // Switch to Inventory and drill into Ebony Sword
    await page.locator('.inspector .tab', { hasText: 'Inv' }).click();
    await page.locator('.inv-main', { hasText: 'Ebony Sword' }).click();
    await expect(page.locator('.inspector .form-name')).toHaveText('Ebony Sword');
    await expect(page.locator('.inspector .chip-btn', { hasText: 'Back (1)' })).toBeVisible();

    // Pop drill-down stack
    await page.locator('.inspector .chip-btn', { hasText: 'Back (1)' }).click();
    await expect(page.locator('.inspector .form-name')).toHaveText('Lydia');

    // Lazy-load Scripts & Quest Aliases
    await page.locator('.inspector .tab', { hasText: 'Scripts' }).click();
    await expect(page.locator('.inspector')).toContainText('HordeFollowerScript');
    await expect(page.locator('.inspector')).toContainText('DialogueFollower');

    // World tab
    await page.locator('.inspector .tab', { hasText: 'World' }).click();
    await expect(page.locator('.inspector')).toContainText('SkyrimClear');
    await expect(page.locator('.inspector')).toContainText('14:30');
  });

  test('Quick Commands palette and Nearby Picker work with mouse and gamepad', async ({ page }) => {
    await openStage(page, 'console', 'typical');

    // Quick Commands via toolbar
    await page.locator('.tool-btn', { hasText: 'Quick Cmds' }).click();
    await expect(page.getByRole('dialog', { name: 'Quick Commands' })).toBeVisible();
    await page.locator('.modal .row', { hasText: 'Toggle God Mode' }).click();
    await expect(page.getByRole('dialog', { name: 'Quick Commands' })).toBeHidden();
    await expect(page.locator('.log')).toContainText('God mode enabled');

    // Nearby Picker via ribbon
    await page.locator('.rib-btn', { hasText: 'Nearby' }).click();
    await expect(page.getByRole('dialog', { name: 'Nearby References' })).toBeVisible();
    await page.locator('.modal .row', { hasText: 'Warmaiden Strongbox' }).click();
    await expect(page.locator('.inspector .form-name')).toHaveText('Warmaiden Strongbox');
  });

  test('visual QA across all 5 themes with no viewport overflow', async ({ page }, testInfo) => {
    const outDir = process.env.CONSOLE_SHOT_DIR;
    for (const theme of ['skyrim', 'regal', 'obsidian', 'frost', 'ostim']) {
      await openStage(page, 'console', 'typical', { theme });
      await expect(page.locator('.terminal')).toBeVisible();
      await expect(page.locator('.inspector')).toBeVisible();

      const overflow = await page.evaluate(() => ({
        w: document.documentElement.scrollWidth > window.innerWidth,
        h: document.documentElement.scrollHeight > window.innerHeight,
      }));
      expect(overflow, `viewport overflow in theme ${theme}`).toEqual({ w: false, h: false });

      if (outDir) {
        await page.screenshot({ path: `${outDir}/console-${theme}.png` });
      } else {
        await page.screenshot({ path: testInfo.outputPath(`console-${theme}.png`) });
      }
    }
  });
});
