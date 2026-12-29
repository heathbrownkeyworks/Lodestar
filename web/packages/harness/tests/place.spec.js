// The place name on the stage: the name the game sets is drawn, and the view goes when the page says the
// name has had its time.
// The page holds a name for four seconds of its own, so the tests move the page's clock on.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/place.json', import.meta.url), 'utf8'));

const HOLD = 4000; // the page's own time

// The page's clock stands still from the start, and moves only as a test runs it on.
async function open(page, scenario) {
  await page.clock.install({ time: 0 });
  await page.clock.pauseAt(1000);
  return openStage(page, 'place', scenario);
}

test.describe('place', () => {
  test('the name is drawn, and the view goes when the page says it is done', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(page.getByText('Riverwood', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.received('place'))).toEqual(['1|Riverwood']);
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    await page.clock.runFor(HOLD + 100);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('place').at(-1)), 'an empty message goes with hiding').toBe('');
  });

  test('coming to the next place shows its name, also after the view has gone', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('enter'));
    await expect(page.getByText('Sleeping Giant Inn', { exact: true })).toBeVisible();
    await expect(page.getByText('Riverwood', { exact: true })).toHaveCount(0);

    await page.clock.runFor(HOLD + 100);
    await expect.poll(() => stage.harness((h) => h.sent('idle')), 'only the newer name is answered for').toEqual(['2']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('enter'));
    await expect(page.getByText('Whiterun', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(await stage.harness((h) => h.received('place').at(-1))).toBe('3|Whiterun');
  });

  test('two places in a row: the second name takes the first one\'s place', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('through'));
    await expect(page.getByText('Whiterun', { exact: true })).toBeVisible();
    await expect(page.getByText('Sleeping Giant Inn', { exact: true })).toHaveCount(0);
    expect(await stage.harness((h) => h.received('place'))).toEqual(['1|Riverwood', '2|Sleeping Giant Inn', '3|Whiterun']);

    await page.clock.runFor(HOLD + 100);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['3']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
  });

  test('a place discovered shows its name here; the banner is not this view\'s', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('discover'));
    await expect(page.getByText('Embershard Mine', { exact: true })).toBeVisible();
    await expect(page.getByText('Discovered')).toHaveCount(0);
  });

  test('empty: no name is up, and a call with no name is not the page\'s', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('enter'));
    expect(await stage.harness((h) => h.received('place'))).toEqual([]);
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('enter'));
    expect(await stage.harness((h) => h.received('place'))).toEqual(['1|?']);
    await expect(page.getByText('?', { exact: true })).toBeVisible();
  });

  test('a name the game clears while one is up leaves the page as it is', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('cleared'));
    expect(await stage.harness((h) => h.received('place'))).toEqual(['1|Riverwood']);
    await expect(page.getByText('Riverwood', { exact: true })).toBeVisible();
  });

  test('stress: a very long name is drawn, and a pipe in a name is the name\'s own', async ({ page }) => {
    const stage = await open(page, 'stress');
    const names = fixture.scenarios.stress.data.names;
    await expect(page.getByText(names[0], { exact: true })).toBeVisible();

    for (let i = 1; i < 4; i++) await stage.harness((h) => h.event('enter'));
    expect(await stage.harness((h) => h.received('place').at(-1))).toBe(`4|${names[3]}`);
    await expect(page.getByText(names[3], { exact: true })).toBeVisible();
  });

  test('switched off, the name goes and later ones are the game\'s', async ({ page }) => {
    const stage = await open(page, 'typical');
    await stage.harness((h) => h.event('off'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => h.event('enter'));
    expect(await stage.harness((h) => h.received('place').filter(Boolean))).toEqual(['1|Riverwood']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  // The UI scale (the theme's scale, ?scale= on the stage): where the name stands and how wide it may run stay, in full units of a 1080-line screen at
  // any scale; what is in it is drawn at the scale.
  test('at a smaller UI scale the name stands where it did, and is smaller', async ({ page }) => {
    const measure = async (scale) => {
      await openStage(page, 'place', 'typical', { scale });
      await expect(page.locator('.banner .title')).toBeVisible();
      return page.evaluate(() => {
        const stage = getComputedStyle(document.querySelector('.stage'));
        const banner = getComputedStyle(document.querySelector('.banner'));
        const title = getComputedStyle(document.querySelector('.banner .title'));
        return { unit: innerHeight / 1080, top: parseFloat(stage.top), wide: parseFloat(banner.maxWidth), title: parseFloat(title.fontSize) };
      });
    };
    const full = await measure('1');
    const small = await measure('0.8');
    for (const at of [full, small]) {
      expect(at.top).toBeCloseTo(172 * at.unit, 1);
      expect(at.wide).toBeCloseTo(1400 * at.unit, 1);
    }
    expect(small.title / full.title).toBeCloseTo(0.8, 2);
  });
});
