// The centre banners on the stage: each banner the game hands over is drawn, the page answers with 'cue' and
// 'idle', and the next banner comes only after that.
// The page holds each part of a banner for seconds of its own, so the tests move the page's clock on.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/banners.json', import.meta.url), 'utf8'));

const TITLE = 3500; // the page's own times
const LEVEL = 2500;
const LINES = 4000;

// The banners sent so far, without the empty messages that go with hiding the view.
const banners = (stage) => stage.harness((h) => h.received('banner').filter(Boolean).map((text) => JSON.parse(text)));
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));

// The page's clock stands still from the start, and moves only as a test runs it on.
async function open(page, scenario) {
  await page.clock.install({ time: 0 });
  await page.clock.pauseAt(1000);
  return openStage(page, 'banners', scenario);
}

test.describe('banners', () => {
  test('a quest started: its name and status, then its objectives, then the view goes', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(page.getByText('Bleak Falls Barrow', { exact: true })).toBeVisible();
    await expect(page.getByText('Started', { exact: true })).toBeVisible();
    expect(await banners(stage)).toEqual([
      {
        seq: 1,
        text: 'Bleak Falls Barrow',
        status: 'Started',
        sound: 'UIQuestStart',
        objectives: [
          { text: 'Retrieve the Dragonstone', status: '' },
          { text: 'Talk to Farengar', status: '' },
        ],
        type: 0,
        level: 0,
        from: 0,
        to: 0,
        dragon: '',
        levelUp: '',
      },
    ]);
    expect(await notes(stage)).toContainEqual(expect.stringContaining('UIQuestStart'));

    await page.clock.runFor(TITLE + 100);
    await expect(page.getByText('Retrieve the Dragonstone', { exact: true })).toBeVisible();
    await expect(page.getByText('Talk to Farengar', { exact: true })).toBeVisible();
    await expect.poll(() => stage.harness((h) => h.sent('cue')), 'objectives are up: the plugin plays their sound').toEqual(['1']);
    await expect.poll(() => notes(stage)).toContainEqual(expect.stringContaining('UIObjectiveNew'));
    expect(await stage.harness((h) => h.sent('idle'))).toEqual([]);

    await page.clock.runFor(LINES + 100);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('banner').at(-1)), 'an empty message goes with hiding').toBe('');
  });

  test('queued banners are handed over one at a time, each after the page is done with the last', async ({ page }) => {
    const stage = await open(page, 'queue');
    await expect(page.getByText('Riverwood', { exact: true })).toBeVisible();
    await expect(page.getByText('Discovered', { exact: true })).toBeVisible();
    expect((await banners(stage)).length, 'the other four wait in the game').toBe(1);

    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Before the Storm', { exact: true })).toBeVisible();
    await expect(page.getByText('Completed', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.sent('idle'))).toEqual(['1']);

    // Objectives alone, with no title: the cue comes at once.
    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Talk to the Jarl of Whiterun', { exact: true })).toBeVisible();
    await expect(page.getByText('Completed', { exact: true }), 'what became of an objective stands before it').toBeVisible();
    await expect(page.getByText('Talk to Farengar', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.sent('cue'))).toEqual(['3']);

    await page.clock.runFor(LINES + 200);
    await expect(page.getByText('Speech Increased to 21', { exact: true })).toBeVisible();
    await expect(page.getByText('Level 4', { exact: true })).toBeVisible();

    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Dragon Soul Absorbed', { exact: true })).toBeVisible();

    await page.clock.runFor(TITLE + 200);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1', '2', '3', '4', '5']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
    expect((await banners(stage)).map((banner) => banner.seq)).toEqual([1, 2, 3, 4, 5]);
  });

  test('a skill increase that fills the meter is followed by the level gained', async ({ page }) => {
    const stage = await open(page, 'skill');
    await expect(page.getByText('One-Handed Increased to 46', { exact: true })).toBeVisible();
    await expect(page.getByText('Level 23', { exact: true })).toBeVisible();
    expect((await banners(stage))[0]).toMatchObject({ type: 1, level: 23, from: 0.86, to: 1.02, levelUp: 'LEVEL UP' });

    await page.clock.runFor(TITLE + 100);
    await expect(page.getByText('LEVEL UP', { exact: true })).toBeVisible();
    await expect(page.getByText('Level 24', { exact: true })).toBeVisible();

    await page.clock.runFor(LEVEL + 100);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1']);
    expect(await stage.harness((h) => h.sent('cue')), 'no objectives, no cue').toEqual([]);
  });

  test('a word of power comes with the word in the dragon tongue', async ({ page }) => {
    const stage = await open(page, 'word');
    await expect(page.getByText('Word of Power Learned', { exact: true })).toBeVisible();
    await expect(page.getByText('Fus - Force, Unrelenting Force', { exact: true })).toBeVisible();
    await expect(page.getByText('FUS', { exact: true })).toBeVisible();
    expect((await banners(stage))[0]).toMatchObject({ type: 3, dragon: 'FUS' });
  });

  test('empty: a banner with nothing in it is over at once, and game events bring the next', async ({ page }) => {
    const stage = await open(page, 'empty');
    expect(await banners(stage)).toEqual([
      { seq: 1, text: '', status: '', sound: '', objectives: [], type: 0, level: 0, from: 0, to: 0, dragon: '', levelUp: '' },
    ]);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('questFailed'));
    await expect(page.getByText('Bound Until Death', { exact: true })).toBeVisible();
    await expect(page.getByText('Failed', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    // Four more while that one is up: none is sent until the page says it is done.
    await stage.harness((h) => h.event('several'));
    await page.clock.runFor(1000);
    expect((await banners(stage)).length).toBe(2);

    await page.clock.runFor(TITLE + LINES);
    await expect(page.getByText('Ustengrav', { exact: true })).toBeVisible();
    expect((await banners(stage)).at(-1)).toMatchObject({ seq: 3, text: 'Ustengrav', status: 'Discovered' });
  });

  test('each kind of banner reaches the page as the game hands it over', async ({ page }) => {
    const stage = await open(page, 'empty');
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('skill'));
    await expect(page.getByText('Sneak Increased to 32', { exact: true })).toBeVisible();
    await page.clock.runFor(TITLE + 200);

    await stage.harness((h) => h.event('word'));
    await expect(page.getByText('YOL', { exact: true })).toBeVisible();
    await page.clock.runFor(TITLE + 200);

    await stage.harness((h) => h.event('soul'));
    await expect(page.getByText('Dragon Soul Absorbed', { exact: true })).toBeVisible();
    await page.clock.runFor(TITLE + 200);

    await stage.harness((h) => h.event('questCompleted'));
    await expect(page.getByText('The Golden Claw', { exact: true })).toBeVisible();
    await expect(page.getByText('Completed', { exact: true })).toBeVisible();
    await page.clock.runFor(TITLE + 200);

    await stage.harness((h) => h.event('objectiveCompleted'));
    await expect(page.getByText('Retrieve the Golden Claw', { exact: true })).toBeVisible();
    await expect(page.getByText('Completed', { exact: true })).toBeVisible();
    await expect(page.getByText('Bring the claw to Lucan', { exact: true })).toBeVisible();

    expect((await banners(stage)).map((banner) => banner.type)).toEqual([0, 1, 3, 0, 0, 0]);
  });

  test('stress: twelve objectives come three at a time, with one cue, and the next banner waits for them', async ({ page }) => {
    const stage = await open(page, 'stress');
    const first = fixture.scenarios.stress.data.banners[0];
    await expect(page.getByText(first.text, { exact: true })).toBeVisible();

    const named = first.objectives.map((line) => line.text).filter(Boolean);
    const up = async () => {
      const text = await page.locator('body').innerText();
      return named.filter((line) => text.includes(line));
    };
    const seen = [];
    await page.clock.runFor(TITLE + 100);
    for (let screen = 0; screen < 4; screen++) {
      await expect.poll(async () => (await up()).length, `screen ${screen + 1} has objectives`).toBeGreaterThan(0);
      const lines = await up();
      expect(lines.length).toBeLessThanOrEqual(3);
      seen.push(...lines);
      expect((await banners(stage)).length, 'the next banner is still the game\'s').toBe(1);
      await page.clock.runFor(LINES);
    }
    expect(seen).toEqual(named);
    await page.clock.runFor(300);
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['1']);
    expect(await stage.harness((h) => h.sent('cue'))).toEqual(['1']);

    await expect(page.getByText('Sneak Increased to 100', { exact: true })).toBeVisible();
    expect((await banners(stage))[1]).toMatchObject({ seq: 2, level: 81, levelUp: fixture.scenarios.stress.data.levelUpText });
  });

  test('each banner is drawn with the icon of its kind', async ({ page }) => {
    const stage = await open(page, 'queue');
    const icon = () => page.locator('.banner img').first().getAttribute('src');
    await expect(page.getByText('Riverwood', { exact: true })).toBeVisible();
    expect(await icon()).toContain('/location-discovered.png');

    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Before the Storm', { exact: true })).toBeVisible();
    expect(await icon()).toContain('/quest-completed.png');

    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Talk to Farengar', { exact: true })).toBeVisible();
    expect(await page.locator('.banner img').count(), "each objective has the quest's mark").toBe(2);
    expect(await icon()).toContain('/quest-marker.png');

    await page.clock.runFor(LINES + 200);
    await expect(page.getByText('Speech Increased to 21', { exact: true })).toBeVisible();
    expect(await icon()).toContain('/skill-up.png');

    await page.clock.runFor(TITLE + 200);
    await expect(page.getByText('Dragon Soul Absorbed', { exact: true })).toBeVisible();
    expect(await icon()).toContain('/dragon-soul.png');
  });

  test('switched off, the banner goes and the game keeps the rest for its own movie', async ({ page }) => {
    const stage = await open(page, 'queue');
    await expect(page.getByText('Riverwood', { exact: true })).toBeVisible();
    await stage.harness((h) => h.event('off'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('skill'));
    await page.clock.runFor(1000);
    expect((await banners(stage)).length).toBe(1);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  // The UI scale (the theme's scale, ?scale= on the stage): where the banner stands and how wide it may run stay, in full units of a 1080-line screen at
  // any scale; what is in it is drawn at the scale.
  test('at a smaller UI scale the banner stands where it did, and what is in it is smaller', async ({ page }) => {
    const measure = async (scale) => {
      await openStage(page, 'banners', 'typical', { scale });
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
      expect(at.top).toBeCloseTo(236 * at.unit, 1);
      expect(at.wide).toBeCloseTo(1400 * at.unit, 1);
    }
    expect(small.title / full.title).toBeCloseTo(0.8, 2);
  });
});
