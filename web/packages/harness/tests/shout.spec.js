// The shout's cooldown gauge on the HUD page (ShoutGauge): the seconds until the voice is back,
// a gold bar draining into a dragon, in the middle of the screen at the height of the player's frame. The
// plugin sends { left, total, flash } on 'shout' while the player waits, left 0 for a moment once the voice is
// back, then nothing.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const event = (stage, ...ids) => stage.harness((h, list) => list.forEach((id) => h.event(id)), ids);
const last = (stage) =>
  stage.harness((h) => {
    const text = h.received('shout').at(-1);
    return text === undefined ? undefined : text ? JSON.parse(text) : null;
  });

test.describe('shout cooldown', () => {
  test('in the middle of the screen, its middle level with the player slab', async ({ page }) => {
    await openStage(page, 'hud', 'shout');
    const gauge = page.locator('.voice .shout');
    await expect(gauge).toBeVisible();
    // Once it has come up (it rises a little as it fades in).
    await page.evaluate(() => Promise.all(document.querySelector('.voice .shout').getAnimations().map((animation) => animation.finished)));
    const box = await gauge.boundingBox();
    const slab = await page.locator('.me .slab').boundingBox();
    const { width } = page.viewportSize();
    expect(box.x + box.width / 2).toBeCloseTo(width / 2, 0);
    expect(box.y + box.height / 2).toBeCloseTo(slab.y + slab.height / 2, 0);
    // The dragon stands over the slab's right end, taller than it.
    const dragon = await page.locator('.voice .dragon').boundingBox();
    const plate = await page.locator('.voice .slab').boundingBox();
    expect(dragon.height).toBeGreaterThan(plate.height);
    expect(dragon.x).toBeLessThan(plate.x + plate.width);
    expect(dragon.x + dragon.width).toBeGreaterThan(plate.x + plate.width);
  });

  test('counts down in whole seconds, the bar as the share of the wait left', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    expect(await last(stage)).toBeFalsy();
    await expect(page.locator('.voice')).toHaveCount(0);
    await event(stage, 'shoutFull');
    await expect(page.locator('.voice .count')).toHaveText('45');
    const sent = await last(stage);
    expect(sent.total).toBe(45);
    expect(sent.left).toBeGreaterThan(44);
    await expect(page.locator('.voice .count')).toHaveText('44', { timeout: 2500 });
    const fill = await page.locator('.voice .fill').evaluate((element) => element.style.transform);
    const part = Number(/scaleX\(([\d.]+)\)/.exec(fill)[1]);
    expect(part).toBeGreaterThan(0.95);
    expect(part).toBeLessThan(1);
  });

  test('the voice back: the dragon flares, the gauge fades, then it is gone', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'shoutEnding');
    await expect(page.locator('.voice .shout.ready')).toBeVisible({ timeout: 3000 });
    await expect(page.locator('.voice .count')).toHaveText('');
    expect((await last(stage)).left).toBe(0);
    await expect(page.locator('.voice')).toHaveCount(0, { timeout: 4000 });
    expect(await last(stage)).toBeNull();
  });

  test('called on too soon: the count rises and the slab shakes', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'shout');
    await expect(page.locator('.voice .slab')).not.toHaveClass(/shake/);
    await event(stage, 'shoutTooSoon');
    expect((await last(stage)).flash).toBe(1);
    await expect(page.locator('.voice .slab')).toHaveClass(/shake/);
    await expect(page.locator('.voice .count .red')).toHaveCount(1);
  });

  test('the switch off sends nothing more', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'shout');
    await expect(page.locator('.voice')).toBeVisible();
    await event(stage, 'shoutOff');
    await expect(page.locator('.voice')).toHaveCount(0);
  });
});
