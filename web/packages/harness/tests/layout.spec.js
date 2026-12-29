// Every HUD-layer page sends the room its parts take (docs/contracts/widgets.md, "layout"), so widgets are kept
// out of it and the arrange view can draw it: a list of named boxes in full units of a 1080-line screen, on the
// screen, the room at the part's largest whatever the page shows now, sent again when the UI scale changes.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

// Each page, the parts it names, and a scenario in which it draws nothing.
const pages = {
  hud: { parts: ['Vitals', 'Target', 'Crosshair', 'Follower frame', 'Shout'], quiet: 'empty' },
  effects: { parts: ['Active effects'], quiet: 'empty' },
  tracker: { parts: ['Quest tracker'], quiet: 'empty' },
  compass: { parts: ['Compass'], quiet: 'empty' },
  notifications: { parts: ['Notifications'], quiet: 'empty' },
  banners: { parts: ['Banners'], quiet: 'empty' },
  subtitles: { parts: ['Subtitles'], quiet: 'empty' },
};

const layouts = (stage) => stage.harness((h) => h.sent('layout').map((text) => JSON.parse(text)));
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const area = (boxes) => boxes.reduce((sum, box) => sum + box.w * box.h, 0);

for (const [menu, { parts, quiet }] of Object.entries(pages)) {
  test.describe(`${menu} layout`, () => {
    for (const [size, viewport] of Object.entries({ '16:9': { width: 1920, height: 1080 }, '21:9': { width: 3440, height: 1440 } })) {
      test(`sends its room once it is up, on a ${size} screen, as named boxes on the screen`, async ({ page }) => {
        await page.setViewportSize(viewport);
        const stage = await openStage(page, menu, 'typical');
        await expect.poll(() => layouts(stage)).toHaveLength(1);
        const [boxes] = await layouts(stage);
        const wide = (1080 * viewport.width) / viewport.height;
        expect(boxes.map((box) => box.name)).toEqual(parts);
        for (const box of boxes) {
          for (const field of ['x', 'y', 'w', 'h']) expect(Number.isInteger(box[field]), `${box.name}.${field}`).toBe(true);
          expect(box.w, box.name).toBeGreaterThan(20);
          expect(box.h, box.name).toBeGreaterThan(20);
          expect(box.x, box.name).toBeGreaterThanOrEqual(0);
          expect(box.y, box.name).toBeGreaterThanOrEqual(0);
          expect(box.x + box.w, box.name).toBeLessThanOrEqual(Math.ceil(wide));
          expect(box.y + box.h, box.name).toBeLessThanOrEqual(1080);
        }
        expect((await notes(stage)).some((note) => note.startsWith(`Core keeps the room of ${menu}:`))).toBe(true);
      });
    }

    test('sends the same room while it draws nothing, and a larger one at a larger UI scale', async ({ page }) => {
      const stage = await openStage(page, menu, quiet);
      await expect.poll(() => layouts(stage)).toHaveLength(1);
      const [first] = await layouts(stage);
      const busy = await openStage(await page.context().newPage(), menu, 'typical');
      await expect.poll(() => layouts(busy)).toHaveLength(1);
      expect((await layouts(busy))[0], 'the room at its largest, not what is drawn').toEqual(first);

      // The scale as connectCore sets it from Core's theme, in the page's own document (a view smaller than the
      // screen has a frame of its own).
      const own = page.frames().find((frame) => frame.url().includes('inner=1')) ?? page.mainFrame();
      await own.evaluate(() => document.documentElement.style.setProperty('--ls-scale', '1'));
      await expect.poll(() => layouts(stage)).toHaveLength(2);
      const [, bigger] = await layouts(stage);
      expect(bigger.map((box) => box.name)).toEqual(parts);
      expect(area(bigger)).toBeGreaterThan(area(first));
    });
  });
}

// What the pages measure is what they draw: each part as drawn in its largest scenario stands inside its box.
test('the parts as drawn in their fullest scenarios stand inside the room their pages send', async ({ page }) => {
  const checks = [
    ['effects', 'stress', '.list .row', 'Active effects'],
    ['notifications', 'stress', '.window li', 'Notifications'],
    ['tracker', 'stress', '.tracker', 'Quest tracker'],
    ['hud', 'stress', '.unit', 'Vitals'],
    ['hud', 'party-many', '.frame .unitframe', 'Follower frame'],
    ['subtitles', 'stress', '.card.subtitle', 'Subtitles'],
  ];
  for (const [menu, scenario, selector, name] of checks) {
    const stage = await openStage(page, menu, scenario);
    await expect.poll(() => layouts(stage)).toHaveLength(1);
    const box = (await layouts(stage))[0].find((b) => b.name === name);
    await page.waitForTimeout(900); // entrances
    // Every node the selector finds, as one box.
    const drawn = await stage.frame.locator(selector).evaluateAll((nodes) => {
      const rects = nodes.map((node) => node.getBoundingClientRect());
      const u = window.innerHeight / 1080;
      const x = Math.min(...rects.map((r) => r.left));
      const y = Math.min(...rects.map((r) => r.top));
      return { x: x / u, y: y / u, w: (Math.max(...rects.map((r) => r.right)) - x) / u, h: (Math.max(...rects.map((r) => r.bottom)) - y) / u };
    });
    const slack = 2;
    expect(drawn.x, `${name} left`).toBeGreaterThanOrEqual(box.x - slack);
    expect(drawn.y, `${name} top`).toBeGreaterThanOrEqual(box.y - slack);
    expect(drawn.x + drawn.w, `${name} right`).toBeLessThanOrEqual(box.x + box.w + slack);
    expect(drawn.y + drawn.h, `${name} foot`).toBeLessThanOrEqual(box.y + box.h + slack);
  }
});
