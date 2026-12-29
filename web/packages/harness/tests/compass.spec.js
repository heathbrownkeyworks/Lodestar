// The compass on the stage: the strip follows the player's angle at once and the short way round, each kind
// of marker is drawn as what it is, the shout's line follows its meter, and the view goes when the game
// would draw no compass.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/compass.json', import.meta.url), 'utf8'));

// What the page was sent so far, without the empty messages that go with hiding the view.
const readings = (stage) => stage.harness((h) => h.received('compass').filter(Boolean).map((text) => JSON.parse(text)));
const last = async (stage) => (await readings(stage)).at(-1);

// The middle of a letter of the strip, in the screen's pixels. 1920 by 1080: a full unit is a pixel.
async function middle(locator) {
  const box = await locator.boundingBox();
  return { x: box.x + box.width / 2, y: box.y + box.height / 2 };
}
const letter = (stage, name) => stage.frame.getByText(name, { exact: true });

// Where every painted icon of the strip stands on the screen: [{ art, x, y, size, opacity }], x and y its
// middle. Opacity is all that fades it, from the point it stands on down to the icon.
async function icons(page, stage) {
  const view = await page.locator('iframe.harness-view').boundingBox();
  return stage.frame.locator('img').evaluateAll(
    (images, origin) =>
      images.map((image) => {
        const box = image.getBoundingClientRect();
        let opacity = 1;
        for (let at = image; at; at = at.parentElement) opacity *= Number(getComputedStyle(at).opacity);
        return {
          art: image.getAttribute('src').split('/').pop().replace('.png', ''),
          x: origin.x + box.left + box.width / 2,
          y: origin.y + box.top + box.height / 2,
          size: box.width,
          opacity: Math.round(opacity * 100) / 100,
        };
      }),
    view,
  );
}

// The UI's scale (Core::kUiScale, sent with the theme): what is drawn on the strip, and its height, are at
// it; where the strip stands and its length are in full units.
const scale = 0.8;
// The strip's middle line without Split Wings: 18 full units down, plus half the strip's height (44u).
const midline = 18 + 22 * scale;
// With Split Wings (32u header) at 14 full units down: 14 + (32 + 22) * scale.
const datedMidline = 14 + 54 * scale;

// The strip's middle is the screen's, and it shows 180 degrees in 760 pixels.
const across = (degrees) => 960 + (degrees / 180) * 760;
const near = (x, where) => Math.abs(x - where) <= 1;

// A frame of the browser, so what a message changed is on screen.
const drawn = (page) => page.evaluate(() => new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done))));

test.describe('compass', () => {
  test('on the road: the page is sent the heading, the shout and each marker as what it is', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    expect(await readings(stage)).toEqual([
      {
        heading: 24,
        strip: true,
        shout: 0.62,
        flash: 0,
        marks: [
          { bearing: 320, alpha: 1, kind: 'place', type: 6 },
          { bearing: 350, alpha: 1, kind: 'place', type: 4 },
          { bearing: 40, alpha: 1, kind: 'quest' },
          { bearing: 72, alpha: 1, kind: 'place', type: 2 },
          { bearing: 104, alpha: 1, kind: 'place', type: 12 },
        ],
        clock: {
          gameTime: '9:42 AM',
          date: 'Morndas, 17 Evening Star, 4E 201',
          season: 'winter',
          realTime: '9:33 AM',
          night: false,
        },
      },
    ]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core' && message.channel !== 'layout')), 'the page sends nothing but its room (layout.spec.js)').toEqual([]);
  });

  test('the strip stands 760 wide in the middle of the screen, 18 down', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'empty');
    await stage.harness((h) => {
      for (let i = 0; i < 15; i++) h.event('right'); // 135 and 225 more: north
    });
    expect((await last(stage)).heading).toBe(0);
    const north = await middle(letter(stage, 'N'));
    expect(north.x).toBeCloseTo(960, 0);
    expect(north.y).toBeGreaterThan(midline - 3);
    expect(north.y).toBeLessThan(midline + 3);

    // East and west are a quarter turn off: half of what the strip shows, so at its ends and faded out.
    await stage.harness((h) => {
      h.event('right');
      h.event('right');
      h.event('right');
    });
    await drawn(page);
    expect((await middle(letter(stage, 'N'))).x).toBeCloseTo(960 - (45 / 180) * 760, 0);
    expect((await middle(letter(stage, 'E'))).x).toBeCloseTo(960 + (45 / 180) * 760, 0);
  });

  test('the view is as large as the compass and no larger, at the top of the screen and in its middle', async ({ page }) => {
    await openStage(page, 'compass', 'typical');
    const view = await page.locator('iframe.harness-view').boundingBox();
    expect(view).toEqual({ x: 540, y: 0, width: 840, height: 168 });
  });

  test('a larger screen has a larger view, and the compass grows with it', async ({ page }) => {
    await page.setViewportSize({ width: 2560, height: 1440 });
    const stage = await openStage(page, 'compass', 'empty');
    const view = await page.locator('iframe.harness-view').boundingBox();
    expect(view).toEqual({ x: 720, y: 0, width: 1120, height: 224 });
    // South-east is ahead; east is 45 degrees to the left: a quarter of a strip 760 units wide, a unit 4/3 pixels.
    const east = await middle(letter(stage, 'E'));
    expect(east.x).toBeCloseTo(1280 - (45 / 180) * 760 * (4 / 3), 0);
    expect(east.y).toBeGreaterThan((midline - 3) * (4 / 3));
    expect(east.y).toBeLessThan((midline + 3) * (4 / 3));
  });

  test('each kind of marker is drawn as what it is', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    const road = await icons(page, stage);
    expect(road.map((icon) => icon.art)).toEqual(['map-fort', 'map-cave', 'map-town', 'map-dragon-lair', 'quest-marker']);
    // The quest is ahead and to the right, larger than a place, and drawn last so it lies on top.
    const quest = road.find((icon) => icon.art === 'quest-marker');
    const town = road.find((icon) => icon.art === 'map-town');
    expect(near(quest.x, across(16)), `the quest at ${quest.x}`).toBe(true);
    expect(near(town.x, across(48)), `the town at ${town.x}`).toBe(true);
    expect(quest.size).toBeGreaterThan(town.size);
    expect(near(quest.y, datedMidline), `the quest ${quest.y} down`).toBe(true);

    const places = await openStage(page, 'compass', 'places');
    expect((await icons(page, places)).map((icon) => icon.art)).toEqual([
      'map-dwarven', // undiscovered ones first: found places lie over them
      'map-giant-camp',
      'map-cave',
      'map-dragon-lair',
      'map-mine',
      'map-ruin',
      'map-city',
      'map-standing-stone',
      'map-city-whiterun', // Whiterun's capitol
      'map-farm',
      'map-giant-camp',
      'map-daedric-shrine',
      'map-lighthouse',
      'map-dock',
    ]);
  });

  test('a place the game has faded is drawn that faint, and one not yet found fainter still', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'places');
    const sent = (await last(stage)).marks;
    expect(sent.find((mark) => mark.bearing === 224)).toEqual({ bearing: 224, alpha: 0.85, kind: 'place', type: 27 });
    expect(sent.find((mark) => mark.bearing === 200)).toEqual({ bearing: 200, alpha: 0.45, kind: 'undiscovered', type: 12 });

    const drawnIcons = await icons(page, stage);
    const at = (bearing) => drawnIcons.find((icon) => near(icon.x, across(bearing - 180)));
    expect(at(188).opacity).toBe(1);
    expect(at(224).opacity).toBe(0.85);
    expect(at(200).opacity).toBeLessThan(0.45);
    expect(at(200).opacity).toBeGreaterThan(0.2);
  });

  test('an enemy is a red stone with no icon, and comes and goes with the game', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'fight');
    expect((await last(stage)).marks.filter((mark) => mark.kind === 'foe').map((mark) => mark.bearing)).toEqual([192, 207, 231]);
    expect((await icons(page, stage)).map((icon) => icon.art)).toEqual(['map-camp', 'quest-marker']);

    await stage.harness((h) => h.event('foe'));
    expect((await last(stage)).marks.filter((mark) => mark.kind === 'foe').map((mark) => mark.bearing)).toEqual([192, 207, 231, 214]);
    await stage.harness((h) => h.event('foesGone'));
    expect((await last(stage)).marks.map((mark) => mark.kind)).toEqual(['quest', 'place']);
  });

  test('a quest outside what the strip shows is held at the nearer end, and a place there is not drawn', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'aside');
    const all = await icons(page, stage);
    const quest = all.find((icon) => icon.art === 'quest-marker'); // 150 degrees to the left
    const door = all.find((icon) => icon.art === 'map-door'); // 125 to the right
    expect(near(quest.x, 960 - 342), `the quest at ${quest.x}`).toBe(true);
    expect(near(door.x, 960 + 342), `the door at ${door.x}`).toBe(true);
    expect(quest.opacity).toBe(1);
    expect(door.opacity).toBe(1);
    expect(near(all.find((icon) => icon.art === 'map-custom').x, across(30))).toBe(true);

    // Turned half round, the quest is ahead and the mine behind: the mine is gone.
    await stage.harness((h) => {
      for (let i = 0; i < 12; i++) h.event('left');
    });
    await drawn(page);
    const turned = await icons(page, stage);
    expect(near(turned.find((icon) => icon.art === 'quest-marker').x, across(30))).toBe(true);
    expect(turned.find((icon) => icon.art === 'map-mine')).toBeUndefined();
  });

  test('a turn from 359 to 1 moves the strip a short way, at once', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'north');
    expect((await last(stage)).heading).toBe(359);
    const before = { north: await middle(letter(stage, 'N')), icons: await icons(page, stage) };
    expect(before.north.x).toBeCloseTo(960 + (1 / 180) * 760, 0);

    // Measured in the very frame the message is drawn in: anything gliding to its place, or going the long
    // way round, would be caught on its way.
    await stage.harness((h) => h.event('step'));
    await drawn(page);
    expect((await last(stage)).heading).toBe(1);
    const after = { north: await middle(letter(stage, 'N')), icons: await icons(page, stage) };
    const moved = (2 / 180) * 760; // 8.4 pixels
    expect(before.north.x - after.north.x).toBeCloseTo(moved, 0);
    expect(after.north.y).toBeCloseTo(before.north.y, 1);
    for (const art of ['map-cave', 'map-town', 'quest-marker']) {
      const was = before.icons.find((icon) => icon.art === art);
      const is = after.icons.find((icon) => icon.art === art);
      expect(Math.abs(was.x - is.x - moved), art).toBeLessThanOrEqual(1);
    }

    // And back the other way.
    await stage.harness((h) => {
      h.event('left');
      h.event('right');
      h.event('left');
    });
    await drawn(page);
    expect((await last(stage)).heading).toBe(346);
    expect((await middle(letter(stage, 'N'))).x).toBeCloseTo(960 + (14 / 180) * 760, 0);
  });

  test('nothing is sent while nothing changes, and an angle that only trembles is not a change', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    await stage.harness((h) => {
      h.event('tremble');
      h.event('hudOn');
      h.event('compassOn');
    });
    expect((await readings(stage)).length).toBe(1);
    await stage.harness((h) => h.event('step'));
    expect((await readings(stage)).map((reading) => reading.heading)).toEqual([24, 26]);
  });

  test('a steady turn sends one message a frame and the strip keeps up', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'fight');
    await stage.harness((h) => h.event('spin'));
    await page.waitForTimeout(500);
    await stage.harness((h) => h.event('spin'));
    await drawn(page);
    const sent = await readings(stage);
    expect(sent.length).toBeGreaterThan(5);
    // Each a degree on from the one before, through 360 if it came to that.
    for (let i = 1; i < sent.length; i++) expect((sent[i].heading - sent[i - 1].heading + 360) % 360).toBe(1);
    const south = await middle(letter(stage, 'S'));
    const off = (((180 - sent.at(-1).heading + 540) % 360) - 180) / 180;
    expect(south.x).toBeCloseTo(960 + off * 760, 0);
    expect(stage.errors).toEqual([]);
  });

  test('the shout: the line under the strip is as full as the meter, and gone when the shout is back', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'shout');
    expect((await last(stage)).shout).toBe(0);
    await stage.harness((h) => h.event('recovers'));
    expect((await last(stage)).shout).toBe(0.25);
    await stage.harness((h) => {
      h.event('recovers');
      h.event('recovers');
      h.event('recovers');
      h.event('recovers');
    });
    expect((await readings(stage)).map((reading) => reading.shout)).toEqual([0, 0.25, 0.5, 0.75, 1]);
    expect(await stage.harness((h) => h.isUp()), 'the strip stays').toBe(true);

    await stage.harness((h) => h.event('shouts'));
    expect((await last(stage)).shout).toBe(0);
  });

  test("with the HUD's shout cooldown gauge on, no line under the strip and no blink; off, the line is back", async ({ page }) => {
    const stage = await openStage(page, 'compass', 'gauge');
    const line = stage.frame.locator('.voice');
    expect((await last(stage)).shout).toBe(1);
    await expect(line).toHaveClass(/back/);
    await stage.harness((h) => h.event('tooSoon'));
    expect((await last(stage)).flash).toBe(0);
    await expect(line).not.toHaveClass(/flash/);
    await stage.harness((h) => h.event('gaugeOff'));
    expect((await last(stage)).shout).toBe(0);
    await expect(line).not.toHaveClass(/back/);
    await stage.harness((h) => h.event('gaugeOn'));
    expect((await last(stage)).shout).toBe(1);
  });

  test('a shout called on too soon is counted, so the page can blink', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'shout');
    // Keyframe animations at work in the page: a transition has no name.
    const blinking = () => stage.frame.locator('body').evaluate(() => document.getAnimations().filter((animation) => animation.animationName).length);
    expect(await blinking()).toBe(0);
    await stage.harness((h) => h.event('tooSoon'));
    await drawn(page);
    expect(await blinking(), 'the line blinks').toBeGreaterThan(0);
    await stage.harness((h) => h.event('tooSoon'));
    expect((await readings(stage)).map((reading) => reading.flash)).toEqual([0, 1, 2]);

    // Taken down and brought back, the compass does not blink again for a call that is over.
    await page.waitForTimeout(900);
    expect(await blinking()).toBe(0);
    await stage.harness((h) => {
      h.event('menuOpens');
      h.event('menuCloses');
    });
    await drawn(page);
    expect((await last(stage)).flash).toBe(2);
    expect(await blinking()).toBe(0);
    await stage.harness((h) => h.event('tooSoon'));
    await drawn(page);
    expect(await blinking(), 'a new call blinks').toBeGreaterThan(0);
    expect(stage.errors).toEqual([]);
  });

  test('with no compass shown by the game only the shout is drawn, and nothing once it is back', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'voice');
    expect(await last(stage)).toEqual({ heading: 24, strip: false, shout: 0.4, flash: 0, marks: [] });
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(letter(stage, 'N')).toHaveCount(0);
    expect(await icons(page, stage)).toEqual([]);

    await stage.harness((h) => {
      h.event('recovers');
      h.event('recovers');
      h.event('recovers');
    });
    expect(await stage.harness((h) => h.isUp()), 'nothing left to draw').toBe(false);
    expect(await stage.harness((h) => h.received('compass').at(-1)), 'an empty message goes with hiding').toBe('');

    await stage.harness((h) => h.event('compassOn'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(letter(stage, 'N')).toBeVisible();
  });

  test('the view goes while a menu is open or the HUD is off, and stays through dialogue', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    const first = (await readings(stage))[0];

    await stage.harness((h) => h.event('menuOpens'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => h.event('menuCloses'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(letter(stage, 'N')).toBeVisible();

    await stage.harness((h) => h.event('hudOff'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => h.event('hudOn'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    await stage.harness((h) => h.event('dialogue'));
    expect(await stage.harness((h) => h.isUp()), 'the game keeps its compass in dialogue').toBe(true);
    expect(await readings(stage)).toEqual([first, first, first]);
  });

  test('menu: with a menu open from the start nothing is sent until it closes', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'menu');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('compass'))).toEqual([]);
    await stage.harness((h) => h.event('menuCloses'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(letter(stage, 'N')).toBeVisible();
  });

  test('silent: when the game never calls, the page stays empty and the log says so once', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'silent');
    const notes = () => stage.harness((h) => h.log.filter((entry) => entry.way === 'note').map((entry) => entry.text));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => {
      h.event('tenSeconds');
      h.event('tenSeconds');
    });
    expect(await stage.harness((h) => h.received('compass'))).toEqual([]);
    expect((await notes()).filter((note) => note.includes('has not called SetCompassAngle')).length).toBe(1);
    expect((await notes()).filter((note) => note.includes('made clear')), "the game's own compass is left alone").toEqual([]);

    // The calls come after all: the compass is drawn from then on.
    await stage.harness((h) => h.event('calls'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect((await notes()).filter((note) => note.includes('made clear')).length).toBe(1);
  });

  test('empty: no markers, the strip alone', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'empty');
    expect(await last(stage)).toEqual({ heading: 135, strip: true, shout: 1, flash: 0, marks: [] });
    await expect(letter(stage, 'E')).toBeVisible();
    await expect(letter(stage, 'S')).toBeVisible();
    expect(await icons(page, stage)).toEqual([]);
  });

  test('standing still: the compass lifts and fades slowly, and the first turn brings it back at once', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    const north = stage.frame.locator('div.north');
    // The opacity, the lift in pixels and the time of the transition as they stand once it is over.
    const settledStyle = () =>
      north.evaluate(async (element) => {
        await Promise.all(element.getAnimations().map((animation) => animation.finished));
        const style = getComputedStyle(element);
        return { opacity: Number(style.opacity), lift: new DOMMatrix(style.transform).m42, time: style.transitionDuration };
      });
    expect((await last(stage)).still, 'the player has just come into the world').toBeUndefined();
    expect(await settledStyle()).toMatchObject({ opacity: 1, lift: 0 });

    await stage.harness((h) => h.event('still'));
    expect((await last(stage)).still).toBe(true);
    await expect(north).toHaveClass(/resting/);
    const resting = await settledStyle();
    expect(resting.opacity).toBe(0);
    expect(resting.lift, '10 units up').toBeCloseTo(-10, 0);
    expect(resting.time, 'a slow fade').toBe('1.6s, 1.6s');
    expect(await stage.harness((h) => h.isUp()), 'the view stays up: only the page fades it').toBe(true);

    // A tremble of the angle is no turn.
    await stage.harness((h) => h.event('tremble'));
    expect((await last(stage)).still).toBe(true);

    await stage.harness((h) => h.event('step'));
    expect((await last(stage)).still).toBeUndefined();
    await expect(north).not.toHaveClass(/resting/);
    const back = await settledStyle();
    expect(back).toMatchObject({ opacity: 1, lift: 0 });
    expect(back.time, 'back quickly, settling').toBe('0.34s, 0.62s');
    expect(stage.errors).toEqual([]);
  });

  test('ready for a fight, the player is never still, and the hold starts over after', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    await stage.harness((h) => {
      h.event('engage');
      h.event('still');
    });
    expect((await last(stage)).still).toBeUndefined();
    await stage.harness((h) => h.event('disengage'));
    expect((await last(stage)).still, 'the fight is over, but the quiet seconds start then').toBeUndefined();
    await stage.harness((h) => h.event('still'));
    expect((await last(stage)).still).toBe(true);
    await stage.harness((h) => h.event('engage'));
    expect((await last(stage)).still).toBeUndefined();
    await expect(stage.frame.locator('div.north')).not.toHaveClass(/resting/);
  });

  test('stress: fifty markers, values out of range and broken rows are sent as what can be drawn', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'stress');
    const { heading, shout, marks } = await last(stage);
    expect(heading).toBe(8.3); // 728.31, twice round
    expect(shout).toBe(0.13);

    const rows = fixture.scenarios.stress.data.markers;
    const whole = rows.filter((row) => row.length >= 4 && row.every((value) => typeof value === 'number'));
    const faded = whole.filter(([, alpha]) => Math.round(Math.min(Math.max(alpha, 0), 100) / 5) === 0);
    expect(whole.length).toBe(rows.length - 3);
    expect(marks.length).toBe(whole.length - faded.length);
    expect(marks.length).toBeGreaterThanOrEqual(40);

    for (const mark of marks) {
      expect(mark.bearing).toBeGreaterThanOrEqual(0);
      expect(mark.bearing).toBeLessThan(360);
      expect(mark.alpha).toBeGreaterThan(0);
      expect(mark.alpha).toBeLessThanOrEqual(1);
      expect(['quest', 'door', 'player', 'foe', 'place', 'undiscovered', 'other']).toContain(mark.kind);
    }
    // The two angles are 3 degrees apart: a marker at the player's 12 stands at the strip's 15.
    expect(marks.filter((mark) => mark.bearing === 15).map((mark) => mark.kind)).toEqual(['foe', 'foe', 'quest']);
    // No frame is known for a quest's door, so frame 2 fits nothing; frame 0 never does; 999 is a place of no known type.
    expect(marks.find((mark) => mark.bearing === 25)).toEqual({ bearing: 25, alpha: 1, kind: 'other' });
    expect(marks.find((mark) => mark.bearing === 21)).toEqual({ bearing: 21, alpha: 1, kind: 'other' });
    expect(marks.find((mark) => mark.bearing === 23)).toEqual({ bearing: 23, alpha: 1, kind: 'undiscovered', type: 929 });
    // Headings outside 0 to 360 are brought inside it.
    expect(marks.find((mark) => mark.kind === 'place' && mark.type === 4 && mark.bearing === 23)).toBeDefined(); // -340
    expect(marks.find((mark) => mark.kind === 'place' && mark.type === 2 && mark.bearing === 9)).toBeDefined(); // 1086

    // Everything drawn is inside the view, so nothing is cut at its edge.
    for (const icon of await icons(page, stage)) {
      expect(icon.x - icon.size / 2, icon.art).toBeGreaterThanOrEqual(540);
      expect(icon.x + icon.size / 2, icon.art).toBeLessThanOrEqual(1380);
    }
    expect(stage.errors).toEqual([]);
  });
  // ---- The marker the player faces ----
  // The plugin pairs each marker with what its hooks learned of it, picks the one nearest the strip's middle
  // and sends its name, its distance in feet and its height on 'focus'. A harness frame takes no time; the
  // 'moment' event lets a tenth of a second pass, which a new marker needs before its name shows.
  const focus = async (stage) => (await last(stage)).focus;

  test('facing a place: its name and feet', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    const reading = await last(stage);
    const at = reading.marks.findIndex((mark) => mark.bearing === 26);
    expect(reading.focus).toEqual({ mark: at, name: 'Fort Greymoor', feet: 1240 });
    expect(stage.errors).toEqual([]);
  });

  test('a quest shows its objective, or who or where by the setting', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'quest');
    expect((await focus(stage)).name).toBe('Retrieve the Dragonstone');
    const other = await openStage(page, 'compass', 'questTarget');
    expect((await focus(other)).name).toBe('Bleak Falls Barrow');
  });

  test('a height of 30 ft or more is sent, up and down', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'rise');
    expect(await focus(stage)).toMatchObject({ feet: 190, rise: 60 });
    await stage.harness((h) => {
      for (let i = 0; i < 4; i++) h.event('right');
      h.event('moment');
    });
    expect(await focus(stage)).toMatchObject({ rise: -35 });
  });

  test('an undiscovered place shows its feet, never its name', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'undiscovered');
    const shown = await focus(stage);
    expect(shown.feet).toBe(375);
    expect(shown).not.toHaveProperty('name');
  });

  test('undiscovered places as "?" or hidden', async ({ page }) => {
    const unknown = await last(await openStage(page, 'compass', 'unknown'));
    const unfound = unknown.marks.filter((mark) => mark.kind === 'undiscovered');
    expect(unfound.length).toBeGreaterThan(0);
    expect(unfound.every((mark) => mark.unknown === true)).toBe(true);
    expect(unknown.marks.filter((mark) => mark.kind !== 'undiscovered').some((mark) => 'unknown' in mark)).toBe(false);

    const hidden = await last(await openStage(page, 'compass', 'hiddenPlaces'));
    expect(hidden.marks.some((mark) => mark.kind === 'undiscovered')).toBe(false);
    expect(hidden.marks.length).toBeGreaterThan(0);
  });

  test('enemy markers hidden', async ({ page }) => {
    const reading = await last(await openStage(page, 'compass', 'nofoes'));
    expect(reading.marks.some((mark) => mark.kind === 'foe')).toBe(false);
    expect(reading.marks.map((mark) => mark.kind)).toEqual(['quest', 'place']);
  });

  test('a neighbour a degree away does not take the label', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'neighbours');
    expect((await focus(stage)).name).toBe('Lost Echo Cave');
    // Two degrees to the right the other is nearer the middle, but by less than a degree.
    await stage.harness((h) => {
      h.event('step');
      h.event('moment');
    });
    expect((await focus(stage)).name).toBe('Lost Echo Cave');
  });

  test('turning away: the label holds to 35 degrees', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    await stage.harness((h) => {
      h.event('right');
      h.event('right');
    });
    expect((await focus(stage)).name, 'the fort is 28 degrees off').toBe('Fort Greymoor');
    await stage.harness((h) => h.event('right'));
    expect(await focus(stage), 'the fort is 43 degrees off').toBeUndefined();
  });

  test('foesGone clears the label', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'foes');
    expect((await focus(stage)).name).toBe('Bandit Chief');
    await stage.harness((h) => h.event('foesGone'));
    expect(await focus(stage)).toBeUndefined();
  });

  test('without details there is no label', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    await stage.harness((h) => h.event('moment'));
    expect((await readings(stage)).some((reading) => 'focus' in reading)).toBe(false);
  });

  test('a new marker waits a moment', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    // A turn of 15 to the right puts the quest (40) a degree off the middle, the fort 13 off.
    await stage.harness((h) => h.event('right'));
    expect((await focus(stage)).name).toBe('Fort Greymoor');
    await stage.harness((h) => h.event('moment'));
    expect((await focus(stage)).name).toBe('Retrieve the Dragonstone');
  });
  // ---- The label under the strip: what the faced marker is, how far, and how far up or down ----
  // The label's box on the screen, and its opacity with every fade above it.
  async function label(page, stage) {
    const view = await page.locator('iframe.harness-view').boundingBox();
    return stage.frame.locator('.label').evaluate(async (element, origin) => {
      // Once its fade in is over.
      await Promise.all(element.getAnimations().map((animation) => animation.finished));
      const box = element.getBoundingClientRect();
      const name = element.querySelector('.name');
      let opacity = 1;
      for (let at = element; at; at = at.parentElement) opacity *= Number(getComputedStyle(at).opacity);
      return {
        x: origin.x + box.left + box.width / 2,
        left: origin.x + box.left,
        right: origin.x + box.right,
        text: element.textContent.replace(/\s+/g, ' ').trim(),
        nameHeight: name ? name.getBoundingClientRect().height : 0,
        nameFont: name ? parseFloat(getComputedStyle(name).fontSize) : 0,
        opacity: Math.round(opacity * 100) / 100,
      };
    }, view);
  }

  test('the label stands under the faced marker', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    await drawn(page);
    const shown = await label(page, stage);
    expect(shown.text).toContain('Fort Greymoor');
    expect(shown.text).toContain('1,240 ft');
    // The fort stands two degrees right of the middle.
    expect(near(shown.x, across(2)), `the label at ${shown.x}`).toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('a long name stays on one line inside the strip', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'long');
    await drawn(page);
    const shown = await label(page, stage);
    expect(shown.nameHeight, 'one line').toBeLessThanOrEqual(shown.nameFont * 1.5);
    expect(shown.left).toBeGreaterThanOrEqual(across(-90) - 1);
    expect(shown.right).toBeLessThanOrEqual(across(90) + 1);
  });

  test('the height arrow points the way', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'rise');
    await expect(stage.frame.locator('[data-rise="up"]')).toBeVisible();
    expect((await label(page, stage)).text).toContain('60 ft');
    await stage.harness((h) => {
      for (let i = 0; i < 4; i++) h.event('right');
      h.event('moment');
    });
    await expect(stage.frame.locator('[data-rise="down"]')).toBeVisible();
    expect((await label(page, stage)).text).toContain('35 ft');
  });

  test('"?" in place of an undiscovered icon', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'unknown');
    await drawn(page);
    await expect(stage.frame.locator('.unknown')).toHaveCount(2);
    await expect(stage.frame.locator('.unknown').first()).toHaveText('?');
    // Only the mine, which has been found, keeps its icon.
    expect((await icons(page, stage)).length).toBe(1);
  });

  test('the label fades with the compass while still', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    await drawn(page);
    expect((await label(page, stage)).opacity).toBe(1);
    await stage.harness((h) => h.event('still'));
    await stage.frame.locator('div.north').evaluate((element) => Promise.all(element.getAnimations({ subtree: true }).map((animation) => animation.finished)));
    expect((await label(page, stage)).opacity).toBe(0);
  });

  test('Split Wings shows season, date, game time and real-world time above the strip', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'typical');
    await drawn(page);
    const wings = stage.frame.locator('.wings');
    await expect(wings).toBeVisible();
    await expect(wings).toHaveAttribute('data-season', 'winter');
    await expect(wings.locator('.season')).toContainText('Winter');
    await expect(wings.locator('.date')).toHaveText('Morndas, 17 Evening Star, 4E 201');
    await expect(wings.locator('.game-time')).toContainText('9:42');
    await expect(wings.locator('.game-time')).toContainText('AM');
    await expect(wings.locator('.game-time')).not.toHaveClass(/night/);
    await expect(wings.locator('.real-time')).toContainText('9:33 AM');

    // Hiding the strip hides Split Wings as well.
    await stage.harness((h) => h.event('compassOff'));
    await drawn(page);
    await expect(stage.frame.locator('.wings')).toHaveCount(0);
  });

  test('Split Wings shows autumn night state and respects the clock setting', async ({ page }) => {
    const night = await openStage(page, 'compass', 'night');
    await drawn(page);
    await expect(night.frame.locator('.wings')).toHaveAttribute('data-season', 'autumn');
    await expect(night.frame.locator('.wings .game-time')).toHaveClass(/night/);
    await expect(night.frame.locator('.wings .date')).toHaveText('Loredas, 9 Frostfall, 4E 201');

    const hidden = await openStage(page, 'compass', 'noClock');
    await drawn(page);
    expect((await last(hidden)).clock).toBeUndefined();
    await expect(hidden.frame.locator('.wings')).toHaveCount(0);
  });

  test('quest markers show beacon highlight and marker distances follow mode and unit settings', async ({ page }) => {
    const stage = await openStage(page, 'compass', 'facing');
    await drawn(page);
    // Quest markers get a distinct beacon halo and top diamond pip.
    await expect(stage.frame.locator('.quest-mark .quest-halo')).toHaveCount(1);
    await expect(stage.frame.locator('.quest-mark .quest-pip')).toHaveCount(1);

    // Default mode ("quest"): the non-focused quest marker off to the side shows its distance in feet.
    const questDist = stage.frame.locator('.mark-dist.quest');
    await expect(questDist).toHaveCount(1);
    await expect(questDist).toContainText('ft');
    // Non-quest markers do not show strip distances in "quest" mode.
    await expect(stage.frame.locator('.mark-dist')).toHaveCount(1);

    // Switching to "all" shows distances under non-focused location markers as well.
    await stage.harness((h) => h.event('distAll'));
    await drawn(page);
    expect(await stage.frame.locator('.mark-dist').count()).toBeGreaterThan(1);

    // Switching distance units to meters formats both strip distances and the focused label in "m".
    await stage.harness((h) => h.event('unitsMeters'));
    await drawn(page);
    await expect(questDist).toContainText('m');
    expect((await label(page, stage)).text).toContain('m');

    // Switching marker distances to "off" hides all strip distance pills while keeping the focused label.
    await stage.harness((h) => h.event('distOff'));
    await drawn(page);
    await expect(stage.frame.locator('.mark-dist')).toHaveCount(0);
    expect((await label(page, stage)).text).toContain('m');
  });
});
