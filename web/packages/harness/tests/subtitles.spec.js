// The subtitle on the stage: the line the game sends is drawn with its speaker's name, the next line takes
// its place, and when the line is over the page lets it go with its own fade, says 'idle', and the view goes.
// '.subtitle' is the line now up; a line that is leaving is a '.card' without it.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/subtitles.json', import.meta.url), 'utf8'));
const lines = (scenario) => fixture.scenarios[scenario].data.lines;
const isUp = (stage) => stage.harness((h) => h.isUp());

test.describe('subtitles', () => {
  test("the line is drawn with the speaker's name over it, and the game's markup is not", async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    await expect(page.locator('.subtitle .speaker')).toHaveText('Lydia');
    await expect(page.locator('.subtitle .text')).toHaveText('I am sworn to carry your burdens.');
    expect(await stage.harness((h) => h.received('subtitle')), 'the text is sent as the game has it').toEqual([lines('typical')[0]]);
    expect(await isUp(stage)).toBe(true);
    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core' && message.channel !== 'layout')), 'the page sends nothing but its room while a line is up (layout.spec.js)').toEqual([]);
  });

  test("the same speaker's next line: the name stays, the words are the new ones", async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    const name = await page.locator('.subtitle .speaker').elementHandle();
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toHaveText('Honored to see you again, my Thane.');
    await expect(page.locator('.card')).toHaveCount(1);
    expect(await name.evaluate((element) => element.isConnected), 'the name was not drawn anew').toBe(true);
  });

  test("another speaker's line takes the place of the one that is up, which leaves", async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toHaveText('Honored to see you again, my Thane.');
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle')).toHaveCount(1);
    await expect(page.locator('.subtitle .speaker')).toHaveText('Whiterun Guard');
    await expect(page.locator('.subtitle .text')).toHaveText('Let me guess... someone stole your sweetroll.');
    await expect(page.locator('.card.gone .speaker'), 'the line before is leaving').toHaveText('Lydia');
    await expect(page.locator('.card'), 'and then it has gone').toHaveCount(1);
    expect(await isUp(stage)).toBe(true);
  });

  test("when the line is over it fades, the page says 'idle', and only then is the view hidden", async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    await stage.harness((h) => h.event('over'));
    await expect(page.locator('.subtitle'), 'no line is up').toHaveCount(0);
    expect(await isUp(stage), 'the view stays up while the line fades').toBe(true);
    await expect(page.locator('.card.gone .text'), 'the line fading is the one that was up').toHaveText('I am sworn to carry your burdens.');

    await expect.poll(() => isUp(stage)).toBe(false);
    await expect(page.locator('.card'), 'nothing is left to show when the view comes up again').toHaveCount(0);
    expect(await stage.harness((h) => h.sent('idle'))).toContain('');

    // The stand-in starts again from its first line.
    await stage.harness((h) => h.event('next'));
    expect(await isUp(stage)).toBe(true);
    await expect(page.locator('.subtitle .text')).toHaveText('I am sworn to carry your burdens.');
    await expect(page.locator('.card')).toHaveCount(1);
  });

  test('a line that comes while the last is fading is drawn, and the view stays up', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    await stage.harness((h) => h.event('over'));
    await page.waitForTimeout(200);
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toHaveText('I am sworn to carry your burdens.');
    await expect(page.locator('.card.gone'), 'the faded line is still leaving under it').toHaveCount(1);
    await expect(page.locator('.card')).toHaveCount(1);
    await page.waitForTimeout(400);
    expect(await isUp(stage), "an 'idle' about the faded line does not hide the new one").toBe(true);
    await expect(page.locator('.subtitle .text')).toHaveText('I am sworn to carry your burdens.');
  });

  test('quick: lines cut short by the next never show two at once, and the view goes after the last', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'quick');
    // Every frame of the run: how many lines are up, and the words of the one that is.
    const frames = await page.evaluate(
      () =>
        new Promise((resolve) => {
          const seen = [];
          const start = performance.now();
          const look = () => {
            seen.push({ live: document.querySelectorAll('.subtitle').length, text: document.querySelector('.subtitle .text')?.textContent ?? '' });
            if (performance.now() - start < 2400) requestAnimationFrame(look);
            else resolve(seen);
          };
          window.__harness.event('quick');
          look();
        }),
    );
    expect(Math.max(...frames.map((frame) => frame.live)), 'one line up at most').toBeLessThanOrEqual(1);
    const shown = [...new Set(frames.map((frame) => frame.text).filter(Boolean))];
    expect(shown, 'each line is drawn in turn').toEqual(expect.arrayContaining(["Mikael, hush.", 'Ah, a fine audience for a song!', 'You hear a distant roar.']));
    await expect.poll(() => isUp(stage)).toBe(false);
    await expect(page.locator('.card')).toHaveCount(0);
  });

  test('empty: no line is up; a line with no speaker has a mark and no name, and a line with no text draws nothing', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'empty');
    expect(await isUp(stage)).toBe(false);
    await expect(page.locator('.card')).toHaveCount(0);

    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toHaveText('You hear a distant roar.');
    await expect(page.locator('.subtitle .speaker')).toHaveCount(0);
    await expect(page.locator('.subtitle .star')).toHaveCount(1);

    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle')).toHaveCount(0);
    await expect.poll(() => isUp(stage), 'a line that says nothing is let go like any other').toBe(false);

    // What the game has escaped is drawn as the signs it stands for.
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toHaveText('<The door is barred from the other side>');
  });

  test('a line of three lines is set at full size and stays inside the shade', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    for (let i = 0; i < 4; i += 1) await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toContainText('and the current strong.');
    await expect(page.locator('.card')).toHaveCount(1);
    const text = page.locator('.subtitle .text');
    const rows = await text.evaluate((element) => Math.round(element.getBoundingClientRect().height / parseFloat(getComputedStyle(element).lineHeight)));
    expect(rows).toBe(3);
    expect(await page.locator('.subtitle').evaluate((card) => card.classList.contains('long'))).toBe(false);
  });

  test('stress: a very long name and line stay on the screen, and markup inside a line is left out', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'stress');
    await expect(page.locator('.subtitle .speaker')).toHaveText('Jarl Balgruuf the Greater, Lord of Whiterun Hold and Keeper of Dragonsreach');
    await expect(page.locator('.subtitle .text')).toContainText('before the sun is down on this city.');
    const fits = () =>
      page.locator('.subtitle').evaluate((box) => {
        const at = box.getBoundingClientRect();
        return at.left >= 0 && at.right <= window.innerWidth && at.top >= 0 && at.bottom <= window.innerHeight;
      });
    expect(await fits()).toBe(true);
    // A name too long for its line ends in an ellipsis, inside the wings.
    expect(await page.locator('.subtitle .speaker').evaluate((name) => name.scrollWidth > name.clientWidth)).toBe(true);

    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .speaker')).toHaveText("Ma'dran");
    await expect(page.locator('.subtitle .text')).toHaveText(/^Khajiit has wares, if you have coin & patience\s+for bold words\.$/);

    // A word longer than the line is broken, not run off the shade.
    await stage.harness((h) => h.event('next'));
    await expect(page.locator('.subtitle .text')).toContainText('Dovahzulaanvahlok');
    expect(await fits()).toBe(true);
    expect(await page.locator('.subtitle .text').evaluate((text) => text.scrollWidth <= text.clientWidth)).toBe(true);
  });

  // The UI scale (the theme's scale, ?scale= on the stage): where the line stands and how wide it may run stay, in full units of a 1080-line screen at
  // any scale; what is in it is drawn at the scale.
  test('at a smaller UI scale the line stands where it did, and is smaller', async ({ page }) => {
    const measure = async (scale) => {
      await openStage(page, 'subtitles', 'typical', { scale });
      await expect(page.locator('.subtitle .text')).toBeVisible();
      return page.evaluate(() => {
        const speech = getComputedStyle(document.querySelector('.speech'));
        const card = getComputedStyle(document.querySelector('.subtitle'));
        const text = getComputedStyle(document.querySelector('.subtitle .text'));
        return { unit: innerHeight / 1080, bottom: parseFloat(speech.bottom), wide: parseFloat(card.maxWidth), text: parseFloat(text.fontSize) };
      });
    };
    const full = await measure('1');
    const small = await measure('0.8');
    for (const at of [full, small]) {
      expect(at.bottom).toBeCloseTo(132 * at.unit, 1);
      expect(at.wide).toBeCloseTo(1180 * at.unit, 1);
    }
    expect(small.text / full.text).toBeCloseTo(0.8, 2);
  });

  test('cinematic letterbox bars lift the subtitle clear of the bottom bar and restore it when off', async ({ page }) => {
    const stage = await openStage(page, 'subtitles', 'typical');
    await expect(page.locator('.subtitle .text')).toBeVisible();
    const { height } = page.viewportSize();
    const full = height / 1080;
    const bottomOf = () => page.evaluate(() => parseFloat(getComputedStyle(document.querySelector('.speech')).bottom));

    expect(await bottomOf()).toBeCloseTo(132 * full, 1);

    await stage.harness((h) => h.event('letterbox12'));
    expect(await bottomOf()).toBeCloseTo((1080 * 0.12 + 24) * full, 1);
    const box12 = await page.locator('.subtitle').boundingBox();
    expect(box12.y + box12.height).toBeLessThanOrEqual(height * (1 - 0.12) + 1);

    await stage.harness((h) => h.event('letterbox18'));
    expect(await bottomOf()).toBeCloseTo((1080 * 0.18 + 24) * full, 1);
    const box18 = await page.locator('.subtitle').boundingBox();
    expect(box18.y + box18.height).toBeLessThanOrEqual(height * (1 - 0.18) + 1);

    await stage.harness((h) => h.event('letterbox0'));
    expect(await bottomOf()).toBeCloseTo(132 * full, 1);
  });
});
