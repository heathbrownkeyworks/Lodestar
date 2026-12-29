// The arrange view on the stage (docs/contracts/widgets.md, the view `widgetarrange`): Lodestar's parts as
// labelled outlines, the widgets as they look, and the player moving both with the mouse, the keys and the pad.
// One put down is sent clear of every other part and widget and on the grid; Reset, Reset all, Done and Cancel
// are sent as the contract has them. The crosshair stays where it is. The keys are the game's defaults: W S A D, E to accept, Tab to cancel.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';
import { GAP, GRID, settle } from '../../widgetarrange/src/place.js';

const FERTILITY = '_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf';
const EXPOSURE = '_Frost_ExposureMeter|frostfall/exposure_meter.swf';
const B612 = 'B612_Announcement|B612/announcement.swf';

const press = async (page, ...codes) => {
  for (const code of codes) await page.keyboard.press(code);
};
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const broken = async (stage) => (await notes(stage)).filter((note) => note.includes('promised not to'));
const chosenName = (page) => page.locator('.tag-name');
const shown = (stage) => stage.harness((h) => JSON.parse(h.received('show').at(-1)).state);

// 'place|<key>|<x>|<y>' read from its ends, as the plugin reads it: the key holds a bar of its own.
const places = async (stage) =>
  (await said(stage))
    .filter((text) => text.startsWith('place|'))
    .map((text) => {
      const parts = text.split('|');
      return { key: parts.slice(1, -2).join('|'), x: Number(parts.at(-2)), y: Number(parts.at(-1)) };
    });

const overlaps = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;

// The parts that can be moved (all but the crosshair), as the state has them.
const movableParts = (state) => state.zones.filter((zone) => !zone.fixed);

// A place the page sent keeps the contract's promise against the state it was shown with.
function keepsClear(place, state) {
  const me = state.widgets.find((w) => w.key === place.key) ?? state.zones.find((z) => z.name === place.key);
  const box = { x: place.x, y: place.y, w: me.w, h: me.h };
  expect(place.x % GRID, 'on the grid').toBe(0);
  expect(place.y % GRID, 'on the grid').toBe(0);
  expect(place.x).toBeGreaterThanOrEqual(0);
  expect(place.y).toBeGreaterThanOrEqual(0);
  expect(place.x + me.w).toBeLessThanOrEqual(state.screen.w);
  expect(place.y + me.h).toBeLessThanOrEqual(state.screen.h);
  // A part may stand over another part, but not over the crosshair.
  const isPart = state.zones.some((zone) => zone.name === place.key);
  for (const zone of state.zones) if (zone.name !== place.key && (!isPart || zone.fixed)) expect(overlaps(box, zone), `over ${zone.name}`).toBe(false);
  for (const widget of state.widgets) if (widget.key !== place.key) expect(overlaps(box, widget), `over ${widget.name}`).toBe(false);
}

test.describe('widgetarrange', () => {
  test("Lodestar's parts are named outlines, skinned widgets are drawn as they look and a Flash one as its outline", async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    for (const name of ['Vitals', 'Target', 'Crosshair', 'Active effects', 'Quest tracker', 'Compass', 'Notifications', 'Banners', 'Subtitles']) {
      await expect(page.locator('.zone', { hasText: name })).toBeVisible();
    }
    await expect(page.locator('.zone', { hasText: 'Prompt' })).toHaveCount(0);
    await expect(page.locator('[role="meter"]', { hasText: 'Ovulation' })).toBeVisible();
    await expect(page.locator('[role="meter"]', { hasText: 'Exposure' })).toBeAttached();
    await expect(page.getByText('B612_Announcement', { exact: true }).first()).toBeVisible();
    await expect(page.getByText('Flash widget · 320 × 80')).toBeVisible();
    await expect(chosenName(page)).toHaveText('Fertility');
    // Three widgets and every part but the crosshair (Prompt is locked below the crosshair, not arranged).
    const state = await shown(stage);
    expect(movableParts(state)).toHaveLength(9);
    await expect(page.getByText(`1 of ${3 + 9}`)).toBeVisible();
    await expect(page.locator('.zone', { hasText: 'Crosshair' })).toContainText('Fixed');
    for (const label of ['Move', 'Choose next', 'Next', 'Reset', 'Reset all', 'Done', 'Cancel']) await expect(page.getByText(label, { exact: true })).toBeVisible();
    await expect(page.getByText('Arrange HUD and widgets')).toBeVisible();
    expect(await said(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('Tab chooses the next one, widgets then parts, and Shift+Tab the one before; Accept on one that is down goes on too', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const parts = movableParts(await shown(stage)).map((zone) => zone.name);
    await press(page, 'Tab');
    await expect(chosenName(page)).toHaveText('Exposure');
    await press(page, 'Tab');
    await expect(chosenName(page)).toHaveText('B612_Announcement');
    await press(page, 'Tab');
    await expect(chosenName(page)).toHaveText(parts[0]);
    await press(page, 'Shift+Tab');
    await expect(chosenName(page)).toHaveText('B612_Announcement');
    await press(page, 'KeyE');
    await expect(chosenName(page)).toHaveText(parts[0]);
    // Round the end, back to the first widget, and never onto the crosshair.
    const seen = [];
    for (let i = 0; i < parts.length; i += 1) {
      await press(page, 'Tab');
      seen.push(await chosenName(page).textContent());
    }
    expect(seen.at(-1)).toBe('Fertility');
    expect(seen).not.toContain('Crosshair');
  });

  test('a part moves as a widget does: the keys move it and Accept puts it down clear of the rest, by its name', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    const parts = movableParts(state);
    const index = parts.findIndex((zone) => zone.name === 'Quest tracker');
    await press(page, ...Array(3 + index).fill('Tab'));
    await expect(chosenName(page)).toHaveText('Quest tracker');
    await expect(page.locator('.tag-place')).toContainText("Lodestar's place");
    await press(page, ...Array(6).fill('KeyA'));
    await expect(page.getByText('Put down', { exact: true })).toBeVisible();
    // Over Subtitles, which it may stay over: Subtitles lights as a warning, not as a place it may not stay.
    await expect(page.locator('.zone.warned', { hasText: 'Subtitles' })).toBeVisible();
    await expect(page.locator('.zone.crossed')).toHaveCount(0);
    await press(page, 'KeyE');
    await expect.poll(() => places(stage)).toHaveLength(1);
    const [place] = await places(stage);
    expect(place.key).toBe('Quest tracker');
    keepsClear(place, state);
    await expect(page.locator('.tag-place')).toContainText('Placed');
    await expect(chosenName(page)).toHaveText('Quest tracker');
    // The widgets keep clear of the part where it stands now.
    const now = await stage.harness((h) => JSON.parse(h.received('update').at(-1)));
    const tracker = now.zones.find((zone) => zone.name === 'Quest tracker');
    expect(tracker).toMatchObject({ x: place.x, y: place.y, placed: true });
    for (const widget of now.widgets) expect(overlaps(widget, tracker), `${widget.name} over the tracker`).toBe(false);
    expect(await broken(stage)).toEqual([]);
  });

  test('the mouse drags a part; the crosshair does not move', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    const crosshair = await page.locator('.item.fixed').boundingBox();
    await page.mouse.move(crosshair.x + crosshair.width / 2, crosshair.y + crosshair.height / 2);
    await page.mouse.down();
    await page.mouse.move(300, 300, { steps: 4 });
    await page.mouse.up();
    await expect(page.locator('.item.dragged')).toHaveCount(0);
    expect(await places(stage)).toEqual([]);

    const banners = await page.locator('.item.part', { hasText: 'Banners' }).boundingBox();
    await page.mouse.move(banners.x + 40, banners.y + 30);
    await page.mouse.down();
    await page.mouse.move(banners.x + 40, banners.y + 30 + 120, { steps: 4 });
    await expect(page.locator('.item.part.dragged')).toHaveCount(1);
    await page.mouse.up();
    await expect.poll(() => places(stage)).toHaveLength(1);
    const [place] = await places(stage);
    expect(place.key).toBe('Banners');
    keepsClear(place, state);
    expect(await broken(stage)).toEqual([]);
  });

  test('T, or its hint, sends every part and widget back', async ({ page }) => {
    let stage = await openStage(page, 'widgetarrange', 'placed');
    await press(page, 'KeyT');
    await expect.poll(() => said(stage)).toEqual(['resetall']);
    await expect(page.locator('.tag-place')).toContainText('In the widget column');
    stage = await openStage(page, 'widgetarrange', 'typical');
    await page.getByText('Reset all', { exact: true }).click();
    await expect.poll(() => said(stage)).toEqual(['resetall']);
  });

  test('the keys move the chosen widget a step of the grid, and Accept puts it down clear of the parts and the other widgets', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    const start = state.widgets.find((w) => w.key === FERTILITY);
    await press(page, 'KeyW', 'KeyW', 'KeyA');
    await expect(page.getByText('Put down', { exact: true })).toBeVisible();
    expect(await places(stage), 'nothing is sent while it moves').toEqual([]);
    await press(page, 'KeyE');
    await expect.poll(() => places(stage)).toHaveLength(1);
    const [place] = await places(stage);
    expect(place.key).toBe(FERTILITY);
    keepsClear(place, state);
    // The nearest free place to where it was put: the right side of the screen is all parts at 16:9.
    const others = state.widgets.filter((w) => w.key !== FERTILITY);
    expect(place).toMatchObject(settle(start.x - GRID, start.y - 2 * GRID, start.w, start.h, state.screen, [...state.zones, ...others]));
    // The plugin answers with the state again: the widget is placed, and still the chosen one.
    await expect.poll(() => stage.harness((h) => h.received('update').length)).toBe(1);
    await expect(page.locator('.tag-place')).toContainText('Placed');
    await expect(chosenName(page)).toHaveText('Fertility');
    expect(await broken(stage)).toEqual([]);
  });

  test('a widget put down over one of the parts slides to the nearest free place, and the parts it crosses light up', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    await press(page, 'Tab', 'Tab');
    await expect(chosenName(page)).toHaveText('B612_Announcement');
    // B612 stands over the banners at its mod's place: one step puts it on the grid, still over them.
    await press(page, 'KeyS');
    await expect(page.locator('.zone.crossed', { hasText: 'Banners' })).toBeVisible();
    await expect(page.getByText('Lands here')).toBeVisible();
    await press(page, 'Enter');
    await expect.poll(() => places(stage)).toHaveLength(1);
    const [place] = await places(stage);
    expect(place.key).toBe(B612);
    keepsClear(place, state);
    await expect(page.locator('.zone.crossed')).toHaveCount(0);
    expect(await broken(stage)).toEqual([]);
  });

  test('the mouse drags a widget and lets it go: it is put down there, on the grid', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    const u = 1080 / 1080; // the stage is 1920 by 1080: a unit is a pixel
    const fertility = page.locator('.widget', { hasText: 'Ovulation' });
    const from = await fertility.boundingBox();
    await page.mouse.move(from.x + 40, from.y + 30);
    await page.mouse.down();
    // To the open ground left of the middle, under the banners.
    for (const [x, y] of [[1200, 800], [900, 700], [640, 600]]) await page.mouse.move(x * u, y * u, { steps: 4 });
    await expect(page.locator('.widget.dragged')).toHaveCount(1);
    await page.mouse.up();
    await expect.poll(() => places(stage)).toHaveLength(1);
    const [place] = await places(stage);
    expect(place.key).toBe(FERTILITY);
    keepsClear(place, state);
    expect(Math.abs(place.x - (640 - 40))).toBeLessThanOrEqual(GRID);
    expect(Math.abs(place.y - (600 - 30))).toBeLessThanOrEqual(GRID);
    expect(await broken(stage)).toEqual([]);
  });

  test('a held key moves it further with each repeat', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    await press(page, 'Tab', 'Tab');
    const before = await page.locator('.widget.chosen').boundingBox();
    await press(page, 'KeyS');
    // The host types a held key again and again, as repeats.
    await page.evaluate(() => {
      for (let i = 0; i < 20; i += 1) window.dispatchEvent(new KeyboardEvent('keydown', { code: 'KeyS', key: 's', repeat: true }));
    });
    await page.waitForTimeout(400);
    const after = await page.locator('.widget.chosen').boundingBox();
    expect(after.y - before.y, 'more than a step of the grid for each press').toBeGreaterThan(21 * GRID * 1.5);
    expect(await places(stage)).toEqual([]);
  });

  test('R resets the chosen widget, F is done (a moving widget is put down first), and Escape cancels', async ({ page }) => {
    let stage = await openStage(page, 'widgetarrange', 'placed');
    await expect(page.locator('.tag-place')).toContainText('Placed');
    await press(page, 'KeyR');
    await expect.poll(() => said(stage)).toEqual([`reset|${FERTILITY}`]);
    await expect(page.locator('.tag-place')).toContainText('In the widget column');

    stage = await openStage(page, 'widgetarrange', 'typical');
    await press(page, 'KeyA', 'KeyF');
    await expect.poll(() => said(stage)).toHaveLength(2);
    const [first, second] = await said(stage);
    expect(first.startsWith(`place|${FERTILITY}|`)).toBe(true);
    expect(second).toBe('done');
    expect(await stage.harness((h) => h.isUp()), 'the plugin closes the view').toBe(false);

    stage = await openStage(page, 'widgetarrange', 'typical');
    await press(page, 'KeyA', 'Escape');
    await expect.poll(() => said(stage)).toEqual(['cancel']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('the hints at the foot are the mouse’s way to Reset, Done and Cancel', async ({ page }) => {
    let stage = await openStage(page, 'widgetarrange', 'placed');
    await page.getByText('Reset', { exact: true }).click();
    await expect.poll(() => said(stage)).toEqual([`reset|${FERTILITY}`]);
    await page.getByText('Done', { exact: true }).click();
    await expect.poll(() => said(stage)).toEqual([`reset|${FERTILITY}`, 'done']);

    stage = await openStage(page, 'widgetarrange', 'typical');
    await page.getByText('Cancel', { exact: true }).click();
    await expect.poll(() => said(stage)).toEqual(['cancel']);
  });

  test('the pad, typed as keys: the d-pad moves, A puts down and then goes on, B cancels', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'typical');
    const state = await shown(stage);
    await stage.harness((h) => h.input.tap('dpadUp'));
    await stage.harness((h) => h.input.tap('dpadUp'));
    await stage.harness((h) => h.input.tap('south'));
    await expect.poll(() => places(stage)).toHaveLength(1);
    keepsClear((await places(stage))[0], state);
    await stage.harness((h) => h.input.tap('south'));
    await expect(chosenName(page)).toHaveText('Exposure');
    await stage.harness((h) => h.input.tap('east'));
    await expect.poll(() => said(stage)).toContain('cancel');
  });

  test('the bar of hints keeps out of the way: at the top while the chosen widget is at the foot, and back while one is at the top', async ({ page }) => {
    // With the follower frame off, so the column stands at the vitals' left edge, clear of the subtitles' room.
    await openStage(page, 'widgetarrange', 'frameOff');
    // The chosen widget (the first in the column, above the vitals) is moved down to the foot of the screen.
    const foot = page.locator('.foot');
    await expect(foot).not.toHaveClass(/up/);
    await press(page, ...Array(20).fill('KeyS'));
    await expect(foot).toHaveClass(/up/);
    // And back up, well clear of the foot.
    await press(page, ...Array(40).fill('KeyW'));
    await expect(foot).not.toHaveClass(/up/);
  });

  test('an ultrawide screen: the parts stand where its pages measure them, the column above the vitals', async ({ page }) => {
    await page.setViewportSize({ width: 3440, height: 1440 });
    const stage = await openStage(page, 'widgetarrange', 'ultrawide');
    const state = await shown(stage);
    expect(state.screen).toEqual({ w: 2580, h: 1080 });
    const effects = await page.locator('.zone', { hasText: 'Active effects' }).boundingBox();
    const u = 1440 / 1080;
    expect(Math.round((effects.x + effects.width) / u)).toBe(2096 + 428);
    const vitals = await page.locator('.zone', { hasText: 'Vitals' }).boundingBox();
    const fertility = await page.locator('.widget', { hasText: 'Ovulation' }).boundingBox();
    // The follower frame has its room here, so the column's left edge is 16 units past it.
    expect(Math.round(fertility.x / u)).toBe(48 + 128 + 16);
    expect(fertility.y + fertility.height).toBeLessThan(vitals.y);
    await press(page, 'KeyA', 'KeyE');
    await expect.poll(() => places(stage)).toHaveLength(1);
    keepsClear((await places(stage))[0], state);
  });

  test('with no widget the parts are still there to arrange, and Done closes it', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'empty');
    const state = await shown(stage);
    expect(state.widgets).toEqual([]);
    await expect(page.getByText('Nothing to arrange')).toHaveCount(0);
    await expect(page.getByText(`1 of ${movableParts(state).length}`)).toBeVisible();
    await expect(chosenName(page)).toHaveText(movableParts(state)[0].name);
    await press(page, 'KeyF');
    await expect.poll(() => said(stage)).toEqual(['done']);
  });

  test('the unkind case: a large Flash widget and one off the screen are put down on it, clear of the rest', async ({ page }) => {
    const stage = await openStage(page, 'widgetarrange', 'stress');
    const state = await shown(stage);
    await expect(page.getByText(`1 of ${7 + movableParts(state).length}`)).toBeVisible();
    for (const key of ['Test_FlashWithAVeryLongScriptNameIndeed_Quest|test/big.swf', 'Test_Offscreen|test/off.swf']) {
      const at = state.widgets.findIndex((w) => w.key === key);
      await press(page, ...Array(at).fill('Tab'), 'KeyD', 'KeyE');
      await press(page, ...Array(at).fill('Shift+Tab'));
    }
    await expect.poll(() => places(stage)).toHaveLength(2);
    for (const place of await places(stage)) keepsClear(place, state);
    expect(stage.errors).toEqual([]);
  });
});

// The HUD pages put their parts where the player moved them: Core sends each part's shift with the theme
// (docs/contracts/widgets.md, "Parts"), and the page moves the part by it, in full units.
test.describe('parts moved', () => {
  const cases = [
    { menu: 'effects', scenario: 'typical', part: 'Active effects', selector: '.list' },
    { menu: 'tracker', scenario: 'typical', part: 'Quest tracker', selector: '.tracker' },
    { menu: 'hud', scenario: 'typical', part: 'Vitals', selector: '.unit' },
    { menu: 'notifications', scenario: 'typical', part: 'Notifications', selector: '.window' },
    { menu: 'subtitles', scenario: 'typical', part: 'Subtitles', selector: '.speech' },
  ];
  for (const { menu, scenario, part, selector } of cases) {
    test(`${menu}: ${part} stands where the player put it`, async ({ page }) => {
      // Where the part stands once its page has settled (its rows may still be coming in).
      const settled = async (stage) => {
        const element = stage.frame.locator(selector).first();
        await expect(element).toBeVisible();
        await page.waitForTimeout(1200);
        return element.boundingBox();
      };
      const u = (page.viewportSize()?.height ?? 1080) / 1080;
      const at = await settled(await openStage(page, menu, scenario));
      const moved = await openStage(page, menu, scenario, { shift: JSON.stringify({ [part]: [-240, 120], Elsewhere: [500, 500] }) });
      const now = await settled(moved);
      expect(Math.round((now.x - at.x) / u)).toBe(-240);
      expect(Math.round((now.y - at.y) / u)).toBe(120);
      expect(moved.errors).toEqual([]);
    });
  }
});

// place.js on its own: where a dropped box comes to rest.
test.describe('widgetarrange place.js', () => {
  const screen = { w: 1920, h: 1080 };
  test('a free place on the grid stays where it is', () => {
    expect(settle(400, 600, 320, 64, screen, [])).toEqual({ x: 400, y: 600 });
    expect(settle(403, 597, 320, 64, screen, [])).toEqual({ x: 400, y: 600 });
  });
  test('it is kept on the screen', () => {
    expect(settle(1800, 1050, 320, 64, screen, [])).toEqual({ x: 1600, y: 1016 });
    expect(settle(-50, -20, 320, 64, screen, [])).toEqual({ x: 0, y: 0 });
  });
  test('over a block it goes to the nearest place that keeps the gap', () => {
    const block = { name: 'Part', x: 400, y: 400, w: 400, h: 100 };
    const rest = settle(420, 420, 100, 40, screen, [block]);
    expect(overlaps({ ...rest, w: 100, h: 40 }, { x: block.x - GAP, y: block.y - GAP, w: block.w + 2 * GAP, h: block.h + 2 * GAP })).toBe(false);
    expect(rest).toEqual({ x: 416, y: 352 }); // up past the part: the nearest way out
  });
});
