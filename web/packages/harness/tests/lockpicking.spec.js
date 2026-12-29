import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('lockpicking', () => {
  test('typical: renders forged Astral Tumbler, telemetry cards, and live events', async ({ page }) => {
    const stage = await openStage(page, 'lockpicking', 'typical');

    await expect(page.locator('.diff-label')).toHaveText('Expert Lock');
    await expect(page.locator('.target-name')).toHaveText('Dwarven Chest');
    await expect(page.locator('.big-stat .num')).toHaveText('14');
    await expect(page.locator('.skill-num')).toHaveText('64');
    await expect(page.locator('.deg-arc')).toBeVisible();

    // Resting fresh pick must NOT shake at all
    const pick = page.locator('.pick-pivot');
    await expect(pick).not.toHaveClass(/straining/);
    const restRot1 = await pick.evaluate((el) => el.style.transform);
    await page.waitForTimeout(120);
    const restRot2 = await pick.evaluate((el) => el.style.transform);
    expect(restRot1).toBe('rotate(-58deg)');
    expect(restRot2).toBe('rotate(-58deg)');

    // Active straining activates tremor
    await stage.harness((h) => h.event('strain'));
    await expect(pick).toHaveClass(/straining/);
    const strainSamples = new Set();
    for (let i = 0; i < 6; i++) {
      strainSamples.add(await pick.evaluate((el) => el.style.transform));
      await page.waitForTimeout(30);
    }
    expect(strainSamples.size).toBeGreaterThan(1);

    // Releasing Turn Lock stops tremor immediately even when pick is worn (52%)
    await stage.harness((h) => h.event('release'));
    await expect(pick).not.toHaveClass(/straining/);
    await expect(page.locator('.stress-caption')).toHaveText('Worn');
    await page.waitForTimeout(50);
    const wornRot1 = await pick.evaluate((el) => el.style.transform);
    await page.waitForTimeout(100);
    const wornRot2 = await pick.evaluate((el) => el.style.transform);
    expect(wornRot1).toBe('rotate(-58deg)');
    expect(wornRot2).toBe('rotate(-58deg)');

    // Snap a pick
    await stage.harness((h) => h.event('snap'));
    await expect(page.locator('.big-stat .num')).toHaveText('13');
    await expect(page.locator('.status-pop.broken')).toBeVisible();

    // Toggle degree markings off
    await stage.harness((h) => h.event('toggleDegrees'));
    await expect(page.locator('.deg-arc')).toHaveCount(0);

    // Unlock
    await stage.harness((h) => h.event('unlock'));
    await expect(page.locator('.status-pop.opened')).toBeVisible();
  });

  test('skeleton key and master crime variants render cleanly', async ({ page }) => {
    await openStage(page, 'lockpicking', 'skeleton');
    await expect(page.locator('.big-stat.unbreakable')).toHaveText('UNBREAKABLE');
    await expect(page.locator('.pick-img')).toHaveAttribute('src', /skeleton-key\.png$/);
    await expect(page.locator('.bottom-bar')).toContainText('Move Pick');

    await openStage(page, 'lockpicking', 'master');
    await expect(page.locator('.crime-badge')).toHaveText('TRESPASS / CRIME');
    await expect(page.locator('.stress-caption.danger')).toContainText('Critical');
  });

  test('visual QA across all 4 themes with zero viewport overflow', async ({ page }, testInfo) => {
    for (const theme of ['skyrim', 'regal', 'obsidian', 'frost']) {
      await openStage(page, 'lockpicking', 'typical', { theme });
      await expect(page.locator('.door-bg')).toBeVisible();
      await expect(page.locator('.door-bg')).toHaveAttribute('src', /door-bg\.png$/);
      await expect(page.locator('.bezel-img')).toBeVisible();
      await expect(page.locator('.bezel-img')).toHaveAttribute('src', /lockplate\.png$/);
      await expect(page.locator('.cylinder-img')).toHaveAttribute('src', /cylinder\.png$/);

      // Wait for painted images to decode and entrance animations to settle
      await page.evaluate(async () => {
        const imgs = [...document.querySelectorAll('img')];
        await Promise.all(imgs.map((img) => img.decode().catch(() => {})));
      });
      await page.waitForTimeout(380);

      const overflow = await page.evaluate(() => ({
        w: document.documentElement.scrollWidth > window.innerWidth,
        h: document.documentElement.scrollHeight > window.innerHeight,
      }));
      expect(overflow, `viewport overflow in ${theme}`).toEqual({ w: false, h: false });

      await page.screenshot({ path: testInfo.outputPath(`lockpick-built-${theme}.png`) });
    }

    // Also capture Skeleton Key and Master Crime + High Strain variants for visual QA
    for (const scenario of ['skeleton', 'master']) {
      await openStage(page, 'lockpicking', scenario, { theme: 'skyrim' });
      await page.evaluate(async () => {
        const imgs = [...document.querySelectorAll('img')];
        await Promise.all(imgs.map((img) => img.decode().catch(() => {})));
      });
      await page.waitForTimeout(380);
      await page.screenshot({ path: testInfo.outputPath(`lockpick-built-${scenario}.png`) });
    }
  });
});
