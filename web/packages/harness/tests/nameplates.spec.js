// The nameplates on the stage: who gets a plate, where it stands, that it follows its actor frame by frame
// with no lag and leaves nothing behind, and that the view goes with the HUD.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

// The lists sent so far, without the empty messages that go with hiding the view.
const lists = (stage) => stage.harness((h) => h.received('plates').filter(Boolean).map((text) => JSON.parse(text)));
const last = async (stage) => (await lists(stage)).at(-1) ?? [];
const ids = async (stage) => (await last(stage)).map((plate) => plate.i);
const isUp = (stage) => stage.harness((h) => h.isUp());

// A plate's point on the page, and the plate that stands on it.
const point = (page, id) => page.locator(`[data-plate="${id}"]`);
const plate = (page, id) => point(page, id).locator('> div');
const named = (page, name) => page.getByText(name, { exact: true });

// Opens a scenario and waits until every plate it comes to has been sent: the game is asked about two
// actors a frame, so the list fills over the first few frames.
async function open(page, scenario, count) {
  const stage = await openStage(page, 'nameplates', scenario);
  await expect.poll(async () => (await last(stage)).length).toBe(count);
  return stage;
}

test.describe('nameplates', () => {
  test('one enemy: its plate is sent whole and drawn with its name and level', async ({ page }) => {
    const stage = await open(page, 'oneFoe', 1);
    expect(await last(stage)).toEqual([{ h: 1, i: 4201, l: 6, n: 'Restless Draugr', s: 0.956, t: 'foe', x: 0.5, y: 0.4 }]);
    await expect(named(page, 'Restless Draugr')).toBeVisible();
    await expect(point(page, 4201).getByText('6', { exact: true })).toBeVisible();
    expect(await isUp(stage)).toBe(true);
    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core')), 'the page sends nothing').toEqual([]);
  });

  test('a fight: the six in view have plates, in the order of their ids, the far ones as the bar alone', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    expect(await last(stage)).toEqual([
      { h: 0.773, i: 4101, l: 9, n: 'Bandit Outlaw', s: 0.92, t: 'foe', x: 0.31, y: 0.42 },
      { a: 1, h: 0.48, i: 4102, l: 24, n: 'Bandit Chief', s: 1.15, t: 'foe', x: 0.5, y: 0.34 },
      { h: 1, i: 4103, l: 14, n: 'Bandit Marauder', s: 0.776, t: 'foe', x: 0.68, y: 0.44 },
      { f: 1, h: 0.632, i: 4104, s: 0.646, t: 'foe', x: 0.76, y: 0.4 },
      { f: 1, h: 1, i: 4105, s: 0.6, t: 'foe', x: 0.83, y: 0.415 },
      { h: 0.75, i: 4106, l: 18, n: 'Lydia', s: 1.15, t: 'friend', x: 0.86, y: 0.26 },
    ]);
    for (const name of ['Bandit Outlaw', 'Bandit Chief', 'Bandit Marauder', 'Lydia']) await expect(named(page, name)).toBeVisible();
    // Too far off to read: the bar, with no name. Behind a wall, behind the camera, dead, a bystander,
    // an enemy not yet in combat, out of reach, not loaded: no plate.
    for (const name of ['Bandit Archer', 'Bandit', 'Bandit Scout', 'Bandit Thug', 'Bandit Plunderer', 'Hunter', 'Bandit Highwayman', 'Wolf']) {
      await expect(named(page, name)).toHaveCount(0);
    }
    await expect(page.locator('[data-plate]')).toHaveCount(6);
    await expect(point(page, 4102).getByRole('meter')).toHaveAttribute('aria-valuenow', '0.48');
  });

  test('a plate stands on the point it was sent: the middle of its foot is there', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    for (const sent of await last(stage)) {
      const at = await point(page, sent.i).boundingBox();
      expect(at.x, `${sent.i} across`).toBeCloseTo(sent.x * 1920, 0);
      expect(at.y, `${sent.i} down`).toBeCloseTo(sent.y * 1080, 0);
      const box = await plate(page, sent.i).boundingBox();
      expect(Math.abs(box.x + box.width / 2 - sent.x * 1920), `${sent.i} is centred on its point`).toBeLessThan(1);
      expect(Math.abs(box.y + box.height - sent.y * 1080), `${sent.i} stands on its point`).toBeLessThan(1);
      // Its size is the size sent: a whole plate is 176 units wide, the bar alone 96, at the UI's scale (a
      // plate is what is drawn, not a frame: Core::kUiScale, sent with the theme).
      expect(Math.abs(box.width - (sent.f ? 96 : 176) * 0.8 * sent.s), `${sent.i} is the size sent`).toBeLessThan(1);
    }
  });

  test('the places are shares of the page, whatever its size', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    const messages = (await lists(stage)).length;
    await page.setViewportSize({ width: 2560, height: 1440 });
    for (const sent of await last(stage)) {
      await expect.poll(async () => (await point(page, sent.i).boundingBox()).x).toBeCloseTo(sent.x * 2560, 0);
      expect((await point(page, sent.i).boundingBox()).y).toBeCloseTo(sent.y * 1440, 0);
    }
    expect((await lists(stage)).length, 'nothing new was sent for it').toBe(messages);
  });

  test('nothing is sent while nothing moves', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    const messages = (await lists(stage)).length;
    await page.waitForTimeout(400);
    expect((await lists(stage)).length).toBe(messages);
  });

  test('plates follow their actors frame by frame, with no lag and nothing left behind', async ({ page }) => {
    // The page's clock stands still, and moves only as the test runs it on: a frame at a time.
    await page.clock.install({ time: 0 });
    await page.clock.pauseAt(1000);
    const stage = await openStage(page, 'nameplates', 'moving');

    const seenAt = {}; // id: every x it was drawn at
    let most = 0;
    let fewest = 99;
    for (let frame = 0; frame < 300; frame++) {
      await page.clock.runFor(16);
      // What the page was last sent, and where each of those plates is now, read in one go.
      const now = await page.evaluate(() => {
        const text = window.__harness.received('plates').filter(Boolean).at(-1);
        return (text ? JSON.parse(text) : []).map((sent) => {
          const at = document.querySelector(`[data-plate="${sent.i}"]`)?.getBoundingClientRect();
          return { ...sent, left: at?.left, top: at?.top };
        });
      });
      for (const sent of now) {
        expect(Math.abs(sent.left - sent.x * 1920), `frame ${frame}: ${sent.i} is where it was sent, across`).toBeLessThan(0.6);
        expect(Math.abs(sent.top - sent.y * 1080), `frame ${frame}: ${sent.i} is where it was sent, down`).toBeLessThan(0.6);
        (seenAt[sent.i] ??= new Set()).add(sent.left);
      }
      most = Math.max(most, now.length);
      fewest = Math.min(fewest, now.length);
    }
    // They did move (the one that walks from side to side passes some places twice), one of them went off the
    // screen or behind the pillar, and one message a frame came while they moved.
    expect(seenAt[4701].size).toBeGreaterThan(120);
    expect(most).toBe(6);
    expect(fewest).toBeLessThan(6);
    expect((await lists(stage)).length).toBeGreaterThan(280);
    expect((await lists(stage)).length, 'never two messages in a frame: the first frame, and 300 more').toBeLessThanOrEqual(301);

    // The world stands still: once the last fade is over, the page holds the plates of the last message and
    // no others.
    await stage.harness((h) => h.event('still'));
    await page.clock.runFor(500);
    const held = await page.evaluate(() => [...document.querySelectorAll('[data-plate]')].map((el) => Number(el.dataset.plate)).sort());
    expect(held).toEqual((await ids(stage)).sort());
    expect(stage.errors).toEqual([]);
  });

  test('a plate that goes fades and is then taken out, and one that comes back is the same plate again', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    await stage.harness((h) => h.event('kill'));
    await expect.poll(() => ids(stage)).toEqual([4101, 4103, 4104, 4105, 4106]);
    await expect(point(page, 4102)).toHaveCount(0);
    await expect(named(page, 'Bandit Chief')).toHaveCount(0);
    await expect(page.locator('[data-plate]')).toHaveCount(5);
  });

  test('a hit lowers the bar', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    await stage.harness((h) => h.event('hit'));
    await expect.poll(async () => (await last(stage)).find((sent) => sent.i === 4102).h).toBe(0.28);
    await expect(point(page, 4102).getByRole('meter')).toHaveAttribute('aria-valuenow', '0.28');
  });

  test('behind a wall a plate goes after two looks, and comes back when the actor is seen again', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    await stage.harness((h) => h.event('wall'));
    await expect.poll(() => ids(stage)).toEqual([4102, 4103, 4104, 4105, 4106]);
    await expect(named(page, 'Bandit Outlaw')).toHaveCount(0);

    // Everyone steps out: the one who was behind a wall from the start as well.
    await stage.harness((h) => h.event('clear'));
    await expect.poll(() => ids(stage)).toEqual([4101, 4102, 4103, 4104, 4105, 4106, 4107]);
    await expect(named(page, 'Bandit Outlaw')).toBeVisible();
    await expect(named(page, 'Bandit Thug')).toBeVisible();
  });

  test('with "Hide behind walls" off, the one behind the wall has a plate too', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    await stage.harness((h) => h.event('setting'));
    await expect.poll(() => ids(stage)).toEqual([4101, 4102, 4103, 4104, 4105, 4106, 4107]);
  });

  test('a friend, bystander, or non-aggressive animal has a plate only while aimed at; deer gets gray passive tone', async ({ page }) => {
    const stage = await open(page, 'friend', 1);
    expect(await last(stage)).toEqual([{ a: 1, h: 0.75, i: 4301, l: 18, n: 'Lydia', s: 1.15, t: 'friend', x: 0.5, y: 0.28 }]);
    await expect(named(page, 'Whiterun Guard')).toHaveCount(0);
    await expect(named(page, 'Deer')).toHaveCount(0);

    await stage.harness((h) => h.event('aimNext'));
    await expect.poll(() => ids(stage)).toEqual([4302]);
    expect(await last(stage)).toEqual([{ a: 1, h: 1, i: 4302, l: 20, n: 'Whiterun Guard', s: 1.053, t: 'friend', x: 0.3, y: 0.38 }]);
    await expect(named(page, 'Whiterun Guard')).toBeVisible();
    await expect(named(page, 'Lydia')).toHaveCount(0);

    await stage.harness((h) => h.event('aimNext'));
    await expect.poll(() => ids(stage)).toEqual([4303]);
    expect(await last(stage)).toEqual([{ a: 1, h: 1, i: 4303, l: 1, n: 'Deer', s: 0.977, t: 'passive', x: 0.68, y: 0.42 }]);
    await expect(named(page, 'Deer')).toBeVisible();
    await expect(point(page, 4303).locator('.nameplate.passive')).toBeVisible();
    await expect(point(page, 4303).locator('.gauge.passive')).toBeVisible();

    await stage.harness((h) => h.event('aimNone'));
    await expect.poll(() => isUp(stage)).toBe(false);
    expect(await stage.harness((h) => h.received('plates').at(-1)), 'an empty message goes with hiding').toBe('');
    await expect(page.locator('[data-plate]')).toHaveCount(0);
  });

  test('the view goes while a menu is open, the game is paused or the HUD is off, and comes back with the same plates', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    const first = await last(stage);
    for (const [away, back] of [
      ['menuOpens', 'menuCloses'],
      ['dialogue', 'dialogueEnds'],
      ['pause', 'resume'],
      ['hudOff', 'hudOn'],
    ]) {
      await stage.harness((h, id) => h.event(id), away);
      await expect.poll(() => isUp(stage), away).toBe(false);
      await expect(page.locator('[data-plate]')).toHaveCount(0);
      await stage.harness((h, id) => h.event(id), back);
      await expect.poll(() => isUp(stage), back).toBe(true);
      expect(await last(stage)).toEqual(first);
      await expect(page.locator('[data-plate]')).toHaveCount(6);
    }
  });

  test('a very long name is cut, and one far off is not drawn', async ({ page }) => {
    const stage = await open(page, 'longName', 4);
    const sent = await last(stage);
    for (const id of [4401, 4402, 4404]) {
      const row = sent.find((one) => one.i === id);
      const name = await named(page, row.n).boundingBox();
      // A name has 250 units at the most, at the plate's size.
      expect(name.width, row.n).toBeLessThanOrEqual(250 * row.s + 1);
    }
    expect(sent.find((one) => one.i === 4403)).toEqual({ f: 1, h: 0.476, i: 4403, s: 0.654, t: 'foe', x: 0.78, y: 0.43 });
    await expect(named(page, 'Corrupted Shade of the Fallen Companion Harbinger')).toHaveCount(0);
  });

  test('health is a share of the most: none, all, and never past either end', async ({ page }) => {
    const stage = await open(page, 'health', 7);
    expect((await last(stage)).map((sent) => sent.h)).toEqual([1, 0.5, 0.01, 0, 1, 0, 0.25]);
  });

  test('stress: twelve plates at the most, the aimed one among them though it is the farthest', async ({ page }) => {
    const stage = await open(page, 'stress', 12);
    for (const list of await lists(stage)) expect(list.length).toBeLessThanOrEqual(12);
    expect(await ids(stage)).toEqual([4601, 4602, 4603, 4604, 4605, 4606, 4607, 4608, 4609, 4610, 4611, 4620]);
    await expect(page.locator('[data-plate]')).toHaveCount(12);
    // Markup in a name is drawn as written, and an actor with no name still has a plate.
    await expect(named(page, `<b>Bold</b> & "Quoted" 'Bandit'`)).toBeVisible();
    await expect(named(page, 'Großer Bär — Ælfríc')).toBeVisible();
    expect((await last(stage)).find((sent) => sent.i === 4605).n).toBe('');
    await expect(point(page, 4605).getByRole('meter')).toBeVisible();
  });

  test('plates on top of each other: the aimed one is over the rest, then the nearer', async ({ page }) => {
    await open(page, 'overlap', 6);
    const order = (id) => point(page, id).evaluate((el) => Number(getComputedStyle(el).zIndex));
    expect(await order(4803)).toBeGreaterThan(await order(4806));
    expect(await order(4806)).toBeGreaterThanOrEqual(await order(4801));
    expect(await order(4801)).toBeGreaterThan(await order(4802));
  });

  test('edges: a plate whose point is a little past a side or the foot is still sent, one past the top is not', async ({ page }) => {
    const stage = await open(page, 'edges', 5);
    expect(await ids(stage)).toEqual([4901, 4902, 4903, 4904, 4905]);
  });

  test('empty: nobody has a plate, so the view never shows', async ({ page }) => {
    const stage = await openStage(page, 'nameplates', 'empty');
    await page.waitForTimeout(300);
    expect(await isUp(stage)).toBe(false);
    expect(await stage.harness((h) => h.received('plates'))).toEqual([]);

    // The crosshair on a bystander brings one up.
    await stage.harness((h) => h.event('aimNext'));
    await expect.poll(() => ids(stage)).toEqual([5001]);
    expect(await isUp(stage)).toBe(true);
  });

  test('TrueHUD special bar renders below health bar with color override and flash pulse', async ({ page }) => {
    const stage = await open(page, 'typical', 6);
    await expect(point(page, 4102).locator('.special-bar')).toHaveCount(0);

    await stage.harness((h) => h.event('specialBuild'));
    const specialMeter = point(page, 4102).locator('.special-bar [role=meter]');
    await expect(specialMeter).toBeVisible();
    await expect(specialMeter).toHaveAttribute('aria-label', 'Special');
    await expect(specialMeter).toHaveAttribute('aria-valuenow', '0.72');
    await expect(specialMeter).toHaveAttribute('aria-valuemax', '1');

    await stage.harness((h) => h.event('specialColor'));
    await expect(specialMeter.locator('.fill')).toHaveCSS('background-image', /rgb\(255,\s*51,\s*0\)/);

    await stage.harness((h) => h.event('specialFlash'));
    await expect(specialMeter.locator('.flash-pulse')).toHaveCount(1);
    expect(stage.errors).toEqual([]);
  });
});
