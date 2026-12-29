// Skinned SkyUI widgets on the stage (docs/contracts/widgets.md, the view `widgets`): each drawn with the shared
// meter where the plugin puts it, with the mod's label, icon, colour, fill and side, flashing when the mod flashes
// it, fading with its alpha and its HUD modes, and the view hidden while there is none.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const meters = (page) => page.locator('.widget [role="meter"]');
const meter = (page, label) => page.locator('.widget [role="meter"]', { hasText: label });
const icon = (locator) => locator.locator('img').getAttribute('src').then((src) => src.split('/').pop());
const sentLists = (stage) => stage.harness((h) => h.received('widgets').filter(Boolean).map((text) => JSON.parse(text)));

// What is drawn of one meter: its box in full units, its fill, the side it grows from, its opacity and colours.
const looks = (locator) =>
  locator.evaluate((node) => {
    const u = window.innerHeight / 1080;
    const box = node.parentElement.getBoundingClientRect();
    const fill = node.querySelector('.fill');
    const style = getComputedStyle(node);
    return {
      x: Math.round(box.x / u),
      y: Math.round(box.y / u),
      w: Math.round(box.width / u),
      h: Math.round(box.height / u),
      fill: Number(node.getAttribute('aria-valuenow')),
      from: parseFloat(getComputedStyle(fill).transformOrigin.split(' ')[0]),
      fillWidth: fill.getBoundingClientRect().width / fill.parentElement.getBoundingClientRect().width,
      opacity: Number(style.opacity),
      own: node.classList.contains('own'),
      base: style.getPropertyValue('--base').trim(),
    };
  });

const rgb = (css) => css.match(/\d+(\.\d+)?/g).map(Number);
const lightness = ([r, g, b]) => (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255;

test.describe('widgets', () => {
  test("Fertility Mode and a second meter stand in the column where the plugin puts them, each with its label and icon", async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'typical');
    await expect(meters(page)).toHaveCount(2);
    const [list] = await sentLists(stage);
    expect(list.map((w) => w.key)).toEqual(['_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf', '_Frost_ExposureMeter|frostfall/exposure_meter.swf']);
    expect(list.map((w) => w.icon)).toEqual(['cycle', 'frost']);

    const fertility = meter(page, 'Ovulation');
    await expect(fertility).toBeVisible();
    expect(await icon(fertility), 'its cycle is drawn with the moons until it has a painting').toBe('moons.png');
    const drawn = await looks(fertility);
    expect({ x: drawn.x, y: drawn.y, w: drawn.w, h: drawn.h }).toEqual({ x: list[0].x, y: list[0].y, w: 304, h: 64 });
    expect(drawn.fill).toBeCloseTo(0.42);

    // A meter with no label of its own shows its skin's name.
    const exposure = meter(page, 'Exposure');
    await expect(exposure).toBeVisible();
    expect(await icon(exposure)).toBe('frost.png');
    expect((await looks(exposure)).y).toBe(list[1].y);
    // The column is left-aligned above the vitals' room, stacked upward.
    expect(list[0].x).toBe(56);
    expect(list[0].y + list[0].h).toBe(953 - 8);
    expect(list[1].y + list[1].h).toBe(list[0].y - 8);

    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core')), 'the page sends nothing').toEqual([]);
  });

  test("beside the follower frame the column's left edge is 16 units past the frame's room, still stacked up from the vitals", async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'frame');
    await expect(meters(page)).toHaveCount(2);
    const [list] = await sentLists(stage);
    expect(list.map((w) => w.x)).toEqual([48 + 128 + 16, 48 + 128 + 16]);
    // Stacked up from the vitals, past the subtitles' room (370..1550), which a meter 192 in would have covered.
    expect(list[0].y + list[0].h).toBe(748 - 8);
    expect(list[1].y + list[1].h).toBe(list[0].y - 8);
  });

  test("with the follower frame off its room is still sent but the column stands at the vitals' left edge, above the vitals", async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'frameOff');
    await expect(meters(page)).toHaveCount(2);
    const [list] = await sentLists(stage);
    expect(list.map((w) => w.x)).toEqual([56, 56]);
    // Stacked up from the vitals (y 953), clear of the frame's room and nowhere near the top of the screen.
    expect(list[0].y + list[0].h).toBe(953 - 8);
    expect(list[1].y + list[1].h).toBe(list[0].y - 8);
    expect(list[1].y).toBeGreaterThan(500);
  });

  for (const [scenario, label, art, fill] of [
    ['cycle', 'Follicular phase', 'moons.png', 0],
    ['pregnant', 'Pregnant: second trimester', 'child.png', 0.5],
    ['other', 'Recovery', 'heal.png', 0.3],
    ['full', 'Menstruation', 'moons.png', 1],
  ]) {
    test(`Fertility Mode's ${scenario} state: its label, the painted icon for its group, its fill`, async ({ page }) => {
      await openStage(page, 'widgets', scenario);
      const shown = meter(page, label);
      await expect(shown).toBeVisible();
      expect(await icon(shown)).toBe(art);
      await expect.poll(async () => (await looks(shown)).fillWidth).toBeCloseTo(fill, 1);
    });
  }

  test('the cycle moving on changes the label, the icon and the fill in place', async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'typical');
    await expect(meter(page, 'Ovulation')).toBeVisible();
    await stage.harness((h) => h.event('phase'));
    await expect(meter(page, 'Luteal phase')).toBeVisible();
    await expect(meter(page, 'Ovulation')).toHaveCount(0);
    for (let i = 0; i < 2; i += 1) await stage.harness((h) => h.event('phase'));
    await expect(meter(page, 'Pregnant: second trimester')).toBeVisible();
    expect(await icon(meter(page, 'Pregnant: second trimester'))).toBe('child.png');
  });

  test("the bar fills the way the mod names, like SkyUI's meter: right (the default) from the left end, left from the right end, both from its middle", async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'typical');
    const fertility = meter(page, 'Ovulation');
    await expect(fertility).toBeVisible();
    const origin = async () => (await looks(fertility)).from;
    const width = await fertility.locator('.groove').evaluate((node) => node.getBoundingClientRect().width);
    expect(await origin()).toBe(0);
    const exposure = meter(page, 'Exposure');
    const exposureWidth = await exposure.locator('.groove').evaluate((node) => node.getBoundingClientRect().width);
    expect((await looks(exposure)).from, 'the exposure meter (left) fills from the right end').toBeCloseTo(exposureWidth, 1);
    await stage.harness((h) => h.event('direction'));
    await expect.poll(origin).toBeCloseTo(width, 1);
    await stage.harness((h) => h.event('direction'));
    await expect.poll(origin).toBeCloseTo(width / 2, 1);
  });

  test('a flash lights the bar once each time the mod flashes it, and the count it comes with is no flash', async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'full');
    await expect(meters(page)).toHaveCount(2);
    await expect(page.locator('.flash'), 'the exposure meter came with two flashes already over').toHaveCount(0);
    await stage.harness((h) => h.event('flash'));
    await expect(meter(page, 'Menstruation').locator('.flash')).toHaveCount(1);
    await expect(meter(page, 'Exposure').locator('.flash')).toHaveCount(0);
    const first = await meter(page, 'Menstruation').locator('.flash').elementHandle();
    await stage.harness((h) => h.event('flash'));
    await expect.poll(() => first.evaluate((node) => node.isConnected), 'a second flash is drawn anew').toBe(false);
    await expect(meter(page, 'Menstruation').locator('.flash')).toHaveCount(1);
  });

  test("the mod's alpha, its fades and its HUD modes set how much of it shows", async ({ page }) => {
    let stage = await openStage(page, 'widgets', 'faded');
    await expect(meter(page, 'Ovulation')).toBeAttached();
    await expect.poll(async () => (await looks(meter(page, 'Ovulation'))).opacity).toBeCloseTo(0.4);
    expect((await looks(meter(page, 'Exposure'))).opacity).toBe(1);

    stage = await openStage(page, 'widgets', 'typical');
    await expect(meter(page, 'Ovulation')).toBeVisible();
    await stage.harness((h) => h.event('fadeOut'));
    await expect(meter(page, 'Ovulation')).toBeHidden();
    await stage.harness((h) => h.event('fadeIn'));
    await expect(meter(page, 'Ovulation')).toBeVisible();
    await expect.poll(async () => (await looks(meter(page, 'Ovulation'))).opacity).toBe(1);

    // In dialogue: Fertility Mode leaves the mode out, the exposure meter does not.
    stage = await openStage(page, 'widgets', 'dialogue');
    await expect(meter(page, 'Exposure')).toBeVisible();
    await expect(meter(page, 'Ovulation')).toBeHidden();
    await stage.harness((h) => h.event('dialogueEnds'));
    await expect(meter(page, 'Ovulation')).toBeVisible();
    await stage.harness((h) => h.event('hudOff'));
    await expect(meter(page, 'Ovulation')).toBeHidden();
    await expect(meter(page, 'Exposure')).toBeHidden();
  });

  test('standing still fades the widgets slowly, as the compass and the crosshair; moving brings them back', async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'typical');
    const box = page.locator('.widget').first();
    await expect(box).toBeVisible();
    await stage.harness((h) => h.event('still'));
    const list = (await sentLists(stage)).at(-1);
    expect(list.every((w) => w.still === true)).toBe(true);
    await expect(box).toHaveClass(/resting/);
    await expect.poll(() => box.evaluate((el) => Number(getComputedStyle(el).opacity)), { timeout: 4000 }).toBeLessThan(0.05);
    await stage.harness((h) => h.event('moves'));
    await expect(box).not.toHaveClass(/resting/);
    await expect.poll(() => box.evaluate((el) => Number(getComputedStyle(el).opacity)), { timeout: 2000 }).toBeGreaterThan(0.95);
  });

  test("the mod's colour is kept, one not set or white is Lodestar's own, and one too dark to read is lifted to read, keeping its hue", async ({ page }) => {
    await openStage(page, 'widgets', 'colours');
    await expect(meters(page)).toHaveCount(4);
    const ovulation = await looks(meter(page, 'Ovulation'));
    expect(rgb(ovulation.base), 'readable: kept as it is').toEqual([0xe0, 0x60, 0x9a]);
    expect((await looks(meter(page, 'Not set'))).own).toBe(true);
    expect((await looks(meter(page, 'White'))).own).toBe(true);
    const black = rgb((await looks(meter(page, 'Nearly black'))).base);
    expect(lightness(black)).toBeGreaterThanOrEqual(0.39);

    // The contract's example colour, 0x880044: lifted, still red over blue over green.
    await openStage(page, 'widgets', 'cycle');
    const [r, g, b] = rgb((await looks(meter(page, 'Follicular phase'))).base);
    expect(lightness([r, g, b])).toBeGreaterThanOrEqual(0.39);
    expect(r).toBeGreaterThan(b);
    expect(b).toBeGreaterThan(g);
  });

  test('the player placed it: it stands at their place, out of the column', async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'placed');
    await expect(meter(page, 'Ovulation')).toBeVisible();
    expect(await looks(meter(page, 'Ovulation'))).toMatchObject({ x: 56, y: 872 });
    const [list] = await sentLists(stage);
    expect(list[0]).toMatchObject({ x: 56, y: 872 });
  });

  test('with no skinned widget the view is hidden, and it goes when the last does', async ({ page }) => {
    let stage = await openStage(page, 'widgets', 'empty');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await expect(meters(page)).toHaveCount(0);

    stage = await openStage(page, 'widgets', 'typical');
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await stage.harness((h) => h.event('unload'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await expect(meters(page)).toHaveCount(0);
  });

  test('the unkind case: long labels stay in their box, fills out of range are held to it, unknown icons are no icon', async ({ page }) => {
    const stage = await openStage(page, 'widgets', 'stress');
    await expect(meters(page)).toHaveCount(6);
    for (const handle of await meters(page).all()) {
      const fit = await handle.evaluate((node) => {
        const box = node.parentElement.getBoundingClientRect();
        const label = node.querySelector('.label').getBoundingClientRect();
        return label.right <= box.right + 1 && label.left >= box.left - 1;
      });
      expect(fit).toBe(true);
    }
    expect((await looks(meter(page, 'Exposure'))).fill, 'a fill over 1 is full').toBe(1);
    const wet = meter(page, 'Soaked to the bone');
    expect((await looks(wet)).fill, 'a fill under 0 is empty').toBe(0);
    await expect(wet.locator('img'), 'an icon Lodestar has no painting for').toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });
});
