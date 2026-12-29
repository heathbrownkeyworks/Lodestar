// The map's bar on the stage: which map is up, the date and the hints the plugin sends are drawn, the bar
// follows what the game tells its map, and the view goes with the map.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/map.json', import.meta.url), 'utf8'));

// The bars sent so far, without the empty messages that go with hiding the view.
const bars = (stage) => stage.harness((h) => h.received('map').filter(Boolean).map((text) => JSON.parse(text)));
// A hint is found by its words, and a cap by what is printed on it; both are looked for among the hints only,
// since the name of the map at the left end can be a hint's words too.
const hint = (page, text) => page.locator('.hints .label').filter({ hasText: new RegExp(`^${text}$`) });
const cap = (page, text) => page.locator('.hints .cap').filter({ hasText: new RegExp(`^${text}$`) });
// The caps of the keyboard, and of the pad, that are drawn.
const shown = (page, device) => page.locator(`.hints .caps.${device} .cap:visible`);

const date = 'Fredas, 8:17 PM, 21st of Last Seed, 4E 201';
const keys = { localMap: ['KeyL'], playerPosition: ['KeyE'], journal: ['KeyJ'] };
const sizes = [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }];

test.describe('map', () => {
  test('as the map opens the page draws the map\'s name, the date and the hints of the world map', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    expect(await bars(stage)).toEqual([{ date, mode: 0, pad: false, search: false, find: true, keys }]);
    await expect(page.locator('.mode')).toHaveText('World map');
    await expect(page.getByText(date, { exact: true })).toBeVisible();
    expect(await page.locator('.hints .label:visible').allTextContents(), 'the hints, in the order of the game\'s bar')
      .toEqual(['Local map', 'Journal', 'Zoom', 'Current location', 'Find location', 'Set destination']);
    expect(await shown(page, 'kb').allTextContents()).toEqual(['L', 'J', 'Wheel', 'E', 'F', 'Click']);
    await expect(shown(page, 'gp'), 'no button of a pad is drawn for the keyboard').toHaveCount(0);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core')), 'the page sends nothing').toEqual([]);
  });

  test("the game's own map movie also provides Lodestar's standalone location search", async ({ page }) => {
    const stage = await openStage(page, 'map', 'gameMovie');
    expect(await bars(stage)).toEqual([{ date, mode: 0, pad: false, search: false, find: true, keys }]);
    expect(await page.locator('.hints .label:visible').allTextContents())
      .toEqual(['Local map', 'Journal', 'Zoom', 'Current location', 'Find location', 'Set destination']);
    await stage.harness((h) => h.event('local'));
    await expect(page.locator('.mode')).toHaveText('Local map');
    await expect(hint(page, 'World map')).toBeVisible();
  });

  test('themed marker hover tooltip and local map frame render cleanly and respect viewport edges', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('hoverTip'));
    await expect(page.locator('.tip .title')).toHaveText('Bleak Falls Barrow');
    await expect(page.locator('.tip .meta')).toContainText('Nordic ruin');
    await expect(page.locator('.tip .cleared')).toHaveText('Cleared');
    await expect(page.locator('.tip .val')).toHaveText('Retrieve the Dragonstone');

    await stage.harness((h) => h.event('hoverRightTip'));
    await expect(page.locator('.tip .title')).toHaveText('Windhelm');
    await expect(page.locator('.tip .unfound-tag')).toHaveText('Undiscovered');
    const rightBox = await page.locator('.tip').boundingBox();
    expect(rightBox.x + rightBox.width).toBeLessThanOrEqual(page.viewportSize().width);

    await stage.harness((h) => h.event('clearTip'));
    await expect(page.locator('.tip')).toHaveCount(0);

    await stage.harness((h) => h.event('showLocalFrame'));
    await expect(page.locator('.local-frame .title')).toHaveText('Bleak Falls Temple');
    await expect(page.locator('.local-frame .cleared')).toHaveText('Cleared');
    expect(stage.errors).toEqual([]);
  });

  test('the local map and the location search change the name and the hints', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('local'));
    await expect(page.locator('.mode')).toHaveText('Local map');
    await expect(hint(page, 'World map')).toBeVisible();
    await expect(hint(page, 'Set destination')).toHaveCount(0);
    expect((await bars(stage)).at(-1).mode).toBe(1);

    await stage.harness((h) => h.event('search'));
    await expect(page.locator('.mode')).toHaveText('Find a location');
    expect(await page.locator('.hints .label:visible').allTextContents(), "Lodestar's search is up: the hints are its keys")
      .toEqual(['Choose', 'Show on map', 'Back']);
    expect(await shown(page, 'kb').allTextContents()).toEqual(['Up', 'Down', 'Enter', 'Esc']);
    expect((await bars(stage)).at(-1)).toMatchObject({ mode: 2, search: true });

    await stage.harness((h) => h.event('world'));
    await expect(page.locator('.mode')).toHaveText('World map');
    await expect(hint(page, 'Local map')).toBeVisible();
    await expect(hint(page, 'Set destination')).toBeVisible();

    // Told the same again, the plugin sends nothing.
    await stage.harness((h) => h.event('world'));
    expect((await bars(stage)).map((bar) => bar.mode)).toEqual([0, 1, 2, 0]);
  });

  test('a pad taken up changes the hints to its buttons, and to none of the keyboard\'s', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('pad'));
    expect((await bars(stage)).at(-1)).toEqual({ date, mode: 0, pad: true, search: false, find: true, keys });
    for (const control of ['LT', 'RT', 'Start']) await expect(cap(page, control)).toBeVisible();
    expect(await page.locator('.hints .label:visible').allTextContents())
      .toEqual(['Local map', 'Journal', 'Zoom', 'Current location', 'Set destination']);
    await expect(shown(page, 'kb')).toHaveCount(0);
    // Two triggers for the zoom, and one button for each of the rest.
    await expect(shown(page, 'gp')).toHaveCount(6);

    await stage.harness((h) => h.event('keyboard'));
    await expect(hint(page, 'Find location')).toBeVisible();
    await expect(shown(page, 'gp')).toHaveCount(0);
  });

  test('pad: the movie\'s own search has only the pad\'s two hints', async ({ page }) => {
    const stage = await openStage(page, 'map', 'movieSearch');
    await stage.harness((h) => h.event('pad'));
    await expect(page.locator('.mode')).toHaveText('Find a location');
    expect(await page.locator('.hints .label:visible').allTextContents()).toEqual(['World map', 'Journal']);
    await expect(page.locator('.hints .item').first().locator('.dot'), 'the bar does not open on a mark').toHaveCount(0);
  });

  test('the date the game sets again is drawn', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('date'));
    await expect(page.getByText('Fredas, 9:17 PM, 21st of Last Seed, 4E 201', { exact: true })).toBeVisible();
    await expect(page.getByText(date, { exact: true })).toHaveCount(0);
  });

  test('the Journal over the map takes the page down, and it comes back as the Journal closes', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('journal'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('map').at(-1)), 'an empty message goes with hiding').toBe('');
    await expect(page.locator('.bar'), 'nothing of the bar is left drawn').toHaveCount(0);

    await stage.harness((h) => h.event('journalCloses'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(page.getByText(date, { exact: true })).toBeVisible();
    expect((await bars(stage)).length).toBe(2);
  });

  test('the view goes as the map closes and comes back as it opens', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('close'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    // With the map closed nothing the game does reaches the page.
    await stage.harness((h) => h.event('local'));
    expect((await bars(stage)).length).toBe(1);

    await stage.harness((h) => h.event('open'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(hint(page, 'Local map')).toBeVisible();
  });

  test('closed: nothing is sent until the map opens', async ({ page }) => {
    const stage = await openStage(page, 'map', 'closed');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('map'))).toEqual([]);

    await stage.harness((h) => h.event('open'));
    expect(await bars(stage)).toEqual([{ date, mode: 0, pad: false, search: false, find: true, keys }]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('switched off with the map open, the page goes; switched on, it waits for the map to open again', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('off'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('on'));
    await stage.harness((h) => h.event('local'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('close'));
    await stage.harness((h) => h.event('open'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect((await bars(stage)).at(-1).mode, 'the movie is on its local map still').toBe(1);
  });

  test('empty: no date and no key bound leaves the map\'s name and the hints the game fixes', async ({ page }) => {
    const stage = await openStage(page, 'map', 'empty');
    expect(await bars(stage)).toEqual([{ date: '', mode: 0, pad: false, search: false, find: true, keys: { localMap: [], playerPosition: [], journal: [] } }]);
    await expect(page.locator('.mode')).toHaveText('World map');
    await expect(page.locator('.date')).toHaveCount(0);
    expect(await page.locator('.hints .label').allTextContents()).toEqual(['Zoom', 'Find location', 'Set destination']);
    await expect(page.locator('.hints .item').first().locator('.dot'), 'the bar does not open on a mark').toHaveCount(0);
  });

  test('stress: a very long date and odd keys reach the page as the game has them', async ({ page }) => {
    const stage = await openStage(page, 'map', 'stress');
    const data = fixture.scenarios.stress.data;
    expect(await bars(stage)).toEqual([{ date: data.movie.date, mode: 0, pad: false, search: false, find: true, keys: data.keys }]);
    await expect(page.getByText(data.movie.date, { exact: true })).toBeVisible();
    await expect(page.locator('.date *'), 'markup in a date is written out, not run').toHaveCount(0);
    // Of several keys on one action the first is the one hinted at, by its code where it has no short name.
    expect(await shown(page, 'kb').allTextContents()).toEqual(['BracketLeft', 'NumpadSubtract', 'Wheel', 'Backquote', 'F', 'Click']);
    await expect(hint(page, 'Local map')).toBeVisible();
    await expect(hint(page, 'Set destination')).toBeVisible();

    // A date in other letters is drawn as sent.
    await stage.harness((h) => h.event('date'));
    await expect(page.getByText(data.dates[0], { exact: true })).toBeVisible();
  });

  test('stress: the bar stays on the screen, the date is cut and no hint is pushed off, at three sizes', async ({ page }) => {
    for (const size of sizes) {
      await page.setViewportSize(size);
      await openStage(page, 'map', 'stress');
      await page.evaluate(() => document.fonts.ready);
      await page.waitForTimeout(700);
      const boxes = await page.evaluate(() => {
        const box = (element) => {
          const { left, top, right, bottom } = element.getBoundingClientRect();
          return { left, top, right, bottom };
        };
        const date = document.querySelector('.date');
        return {
          bar: box(document.querySelector('.bar')),
          where: box(document.querySelector('.where')),
          hints: box(document.querySelector('.hints')),
          each: [...document.querySelectorAll('.hints .hint')].filter((hint) => hint.offsetWidth).map(box),
          cut: date.scrollWidth > date.clientWidth,
        };
      });
      const at = `at ${size.width}x${size.height}`;
      expect(boxes.cut, `the date is longer than its place ${at}`).toBe(true);
      expect(boxes.bar.left, `the bar's left ${at}`).toBeGreaterThanOrEqual(0);
      expect(boxes.bar.right, `the bar's right ${at}`).toBeLessThanOrEqual(size.width);
      expect(boxes.bar.top, `the bar keeps to the foot of the map ${at}`).toBeGreaterThan(size.height * 0.8);
      expect(boxes.bar.bottom, `the bar's foot ${at}`).toBeLessThanOrEqual(size.height);
      expect(boxes.where.right, `the date ends before the hints ${at}`).toBeLessThanOrEqual(boxes.hints.left + 1);
      expect(boxes.each.length, `all six hints ${at}`).toBe(6);
      for (const hint of boxes.each) {
        expect(hint.left, `a hint's left ${at}`).toBeGreaterThanOrEqual(boxes.where.right - 1);
        expect(hint.right, `a hint's right ${at}`).toBeLessThanOrEqual(boxes.bar.right + 1);
        expect(hint.bottom, `a hint's foot ${at}`).toBeLessThanOrEqual(size.height);
      }
    }
  });
});

// Lodestar's location search, in place of the movie's: the places the plugin sends, filtered as the player
// types with the letters found lit, chosen with the keys, the pad or the mouse, and picked or left through
// the movie's own functions.
test.describe('map: the location search', () => {
  const markers = fixture.scenarios.typical.data.markers;
  const indexOf = (name) => markers.findIndex((marker) => marker.label === name);
  // What the search was last sent, or null when it was taken down.
  const found = async (stage) => {
    const text = (await stage.harness((h) => h.received('places'))).at(-1);
    return text ? JSON.parse(text) : null;
  };
  // What the field shows the player has typed: '' when nothing.
  const typed = async (page) => ((await page.locator('.finder .query').count()) ? page.locator('.finder .query').textContent() : '');
  const names = (page) => page.locator('.finder .place .name').allTextContents();
  const chosen = (page) => page.locator('.finder [role="option"][aria-selected="true"] .name');
  const finder = (stage) => stage.harness((h) => h.sent('finder'));

  test('the movie going into its search brings Lodestar\'s up with the map\'s places, by name, and the keys', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('search'));
    const sent = await found(stage);
    expect(sent.loading).toBe(false);
    const listed = markers.filter((m) => m.type > 0 && m.type < 60 && m.label.trim());
    expect(sent.places.length, 'doors, quest targets, the player, type 0 and nameless markers are left out').toBe(listed.length);
    const sorted = [...sent.places].sort((a, b) => a.name.toLowerCase().localeCompare(b.name.toLowerCase()) || a.index - b.index);
    expect(sent.places.map((p) => p.name)).toEqual(sorted.map((p) => p.name));
    expect(sent.places.find((p) => p.name === 'Alftand')).toEqual({ index: indexOf('Alftand'), name: 'Alftand', type: 8, found: false });
    expect(await stage.harness((h) => h.hasKeys()), 'the search has the keys and the mouse').toBe(true);
    expect(await stage.harness((h) => h.sent('__escapecapture')), 'Escape comes to the page while the search is up').toEqual(['1']);
    await expect(page.locator('.finder .hint')).toHaveText("Type a place's name");
    await expect(page.locator('.finder .count')).toHaveText(`${listed.length} places`);
    expect((await names(page)).slice(0, 3)).toEqual(['Abandoned Shack', 'Abandoned Shack', 'Alftand']);
    await expect(page.locator('.finder .place.unfound').first(), 'a place not yet discovered says so').toContainText('Not yet discovered');
    expect(stage.errors).toEqual([]);
  });

  // The host calls window[channel](text) when the page's window has a function by that name, and hands the text
  // to the page's listeners only when it has none. The search was once sent its places on 'find', and in the
  // game WebKit's own window.find ran in place of the page's listener: the search never came up.
  test('the plugin sends the map\'s views nothing on a channel the browser has a window function by', async ({ page }) => {
    const stage = await openStage(page, 'map', 'typical');
    await stage.harness((h) => h.event('search'));
    for (const channel of ['map', 'places', 'theme', 'markerTip', 'localFrame']) {
      if (['map', 'places', 'theme'].includes(channel)) {
        expect((await stage.harness((h, name) => h.received(name), channel)).length, `the page was sent '${channel}'`).toBeGreaterThan(0);
      }
      expect(await stage.harness((h, name) => typeof window[name], channel), `window.${channel} is the browser's own`).not.toBe('function');
    }
    expect(await stage.harness(() => typeof window.find), 'the browser has a window.find').toBe('function');
  });

  test('typing narrows the list at once, the best match first, with the letters found lit', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await page.keyboard.type('fa');
    expect(await names(page)).toEqual(['Falkreath', 'Battle-Born Farm', 'Bleak Falls Barrow', 'Brandy-Mug Farm', 'Pelagia Farm']);
    await expect(page.locator('.finder .count')).toHaveText(`5 of ${(await found(stage)).places.length}`);
    await expect(chosen(page), 'a name that begins with the search comes first, and is chosen').toHaveText('Falkreath');
    expect(await page.locator('.finder .place mark').allTextContents()).toEqual(['Fa', 'Fa', 'Fa', 'Fa', 'Fa']);
    expect(await page.locator('.finder .place').nth(2).locator('mark').textContent()).toBe('Fa');

    // Each word must be in the name, in any order, and each is lit.
    await page.keyboard.press('Escape');
    await page.keyboard.type('farm bat');
    expect(await typed(page)).toBe('farm bat');
    expect(await names(page)).toEqual(['Battle-Born Farm']);
    expect(await page.locator('.finder .place mark').allTextContents()).toEqual(['Bat', 'Farm']);
    // Backspace takes the last letter off; a key with Control types nothing.
    await page.keyboard.press('Backspace');
    await page.keyboard.press('Backspace');
    await page.keyboard.press('Backspace');
    await page.keyboard.press('Control+B');
    expect(await typed(page)).toBe('farm ');
    expect(await names(page)).toEqual(['Battle-Born Farm', 'Brandy-Mug Farm', 'Honningbrew Meadery', 'Pelagia Farm'].filter((name) => name.endsWith('Farm')));
    expect(await finder(stage), 'typing says nothing to the game').toEqual([]);
  });

  test('Up, Down and Enter: the movie\'s search picks the place, the game shows it on the map, and the search goes', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await page.keyboard.type('fa');
    await page.keyboard.press('ArrowDown');
    await expect(chosen(page)).toHaveText('Battle-Born Farm');
    await page.keyboard.press('ArrowUp');
    await page.keyboard.press('ArrowUp');
    await expect(chosen(page), 'up from the first row goes round to the last').toHaveText('Pelagia Farm');
    await page.keyboard.press('Enter');
    expect(await finder(stage)).toEqual([`pick|${indexOf('Pelagia Farm')}`]);
    expect(await found(stage), 'the search is taken down as the game leaves it').toBe(null);
    await expect(page.locator('.finder')).toHaveCount(0);
    expect(await stage.harness((h) => h.hasKeys()), 'the keys are given back').toBe(false);
    expect((await bars(stage)).at(-1)).toMatchObject({ mode: 0, search: false });
    await expect(page.locator('.mode')).toHaveText('World map');
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['1', '0']);
    const log = await stage.harness((h) => h.log.map((entry) => entry.text).join('\n'));
    expect(log).toContain(`skse.ShowOnMap(${indexOf('Pelagia Farm')})`);
  });

  test('Escape clears the field and keeps the place chosen; with nothing typed it goes back to the map', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    const all = (await found(stage)).places.length;
    await page.keyboard.type('riv');
    await expect(chosen(page)).toHaveText('Riverwood');
    await page.keyboard.press('Escape');
    expect(await typed(page)).toBe('');
    expect((await names(page)).length, 'the whole list is back (as many rows as fit)').toBeGreaterThan(5);
    await expect(page.locator('.finder .count')).toHaveText(`${all} places`);
    await expect(chosen(page), 'the place chosen before stays chosen').toHaveText('Riverwood');
    expect(await finder(stage)).toEqual([]);
    expect(await stage.harness((h) => h.hasKeys())).toBe(true);

    await page.keyboard.press('Escape');
    expect(await finder(stage)).toEqual(['close']);
    expect(await found(stage)).toBe(null);
    expect((await bars(stage)).at(-1)).toMatchObject({ mode: 0, search: false });
    expect(await stage.harness((h) => h.hasKeys())).toBe(false);
  });

  test('Tab goes back to the map, whatever is typed', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await page.keyboard.type('whit');
    await page.keyboard.press('Tab');
    expect(await finder(stage)).toEqual(['close']);
    await expect(page.locator('.finder')).toHaveCount(0);
  });

  test('the search opens again on the place picked last, with nothing typed', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await page.keyboard.type('bleak');
    await page.keyboard.press('Enter');
    await expect(page.locator('.finder')).toHaveCount(0);
    await stage.harness((h) => h.event('search'));
    expect(await typed(page)).toBe('');
    await expect(chosen(page)).toHaveText('Bleak Falls Barrow');
    await expect(chosen(page), 'and in view').toBeInViewport();
  });

  test('the mouse: the row under it is chosen, a click picks it, a click beside the plate goes back', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    const row = page.locator('.finder [role="option"]').filter({ hasText: 'Blue Palace' });
    await page.waitForTimeout(700); // the plate has risen into place
    await row.hover();
    await expect(chosen(page)).toHaveText('Blue Palace');
    await row.click();
    expect(await finder(stage)).toEqual([`pick|${indexOf('Blue Palace')}`]);

    await stage.harness((h) => h.event('search'));
    await page.mouse.click(1500, 500);
    expect(await finder(stage)).toEqual([`pick|${indexOf('Blue Palace')}`, 'close']);
    await expect(page.locator('.finder')).toHaveCount(0);
  });

  test('pad: the d-pad chooses, A picks, and B clears and goes back', async ({ page }) => {
    const stage = await openStage(page, 'map', 'searchPad');
    expect(await page.locator('.hints .label:visible').allTextContents()).toEqual(['Choose', 'Show on map', 'Back']);
    await expect(shown(page, 'gp')).toHaveCount(3);
    await expect(chosen(page)).toHaveText('Abandoned Shack');
    await stage.harness((h) => h.input.tap('dpadDown'));
    await stage.harness((h) => h.input.tap('dpadDown'));
    await expect(chosen(page)).toHaveText('Alftand');
    await stage.harness((h) => h.input.tap('east'));
    expect(await finder(stage), 'B with nothing typed goes back').toEqual(['close']);

    await stage.harness((h) => h.event('search'));
    await expect(chosen(page), 'the place chosen when the player went back').toHaveText('Alftand');
    await stage.harness((h) => h.input.tap('south'));
    expect(await finder(stage)).toEqual(['close', `pick|${indexOf('Alftand')}`]);
  });

  test('placing: more places come as the movie makes its markers, and the chosen one stays chosen', async ({ page }) => {
    const stage = await openStage(page, 'map', 'searchPlacing');
    const first = await found(stage);
    expect(first.loading).toBe(true);
    await expect(page.locator('.finder .loading')).toBeVisible();
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('ArrowDown');
    await expect(chosen(page)).toHaveText('Battle-Born Farm');

    await stage.harness((h) => h.event('placed'));
    const all = await found(stage);
    expect(all.loading).toBe(false);
    expect(all.places.length).toBeGreaterThan(first.places.length);
    await expect(page.locator('.finder .loading')).toHaveCount(0);
    await expect(page.locator('.finder .count')).toHaveText(`${all.places.length} places`);
    await expect(chosen(page)).toHaveText('Battle-Born Farm');
  });

  test('a search that finds nothing says so, and Enter picks nothing', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await page.keyboard.type('zzz');
    await expect(page.getByText('No place by that name')).toBeVisible();
    await expect(page.getByText('Nothing on the map is called “zzz”.')).toBeVisible();
    await page.keyboard.press('Enter');
    expect(await finder(stage)).toEqual([]);
  });

  test('empty: with no place on the map the search says so', async ({ page }) => {
    const stage = await openStage(page, 'map', 'searchEmpty');
    expect((await found(stage)).places).toEqual([]);
    await expect(page.getByText('No places yet')).toBeVisible();
    await page.keyboard.press('Enter');
    expect(await finder(stage)).toEqual([]);
  });

  test('stress: hundreds of places; a long name is cut, markup is written out, and two of one name are both there', async ({ page }) => {
    const stage = await openStage(page, 'map', 'searchStress');
    const sent = await found(stage);
    expect(sent.places.length).toBe(480);
    await expect(page.locator('.finder .count')).toHaveText('480 places');
    expect((await names(page)).length, 'only the rows in view are drawn').toBeLessThan(30);

    await page.keyboard.type('whiterun');
    expect(await names(page)).toEqual(['Whiterun', 'Whiterun']);

    await page.keyboard.press('Escape');
    await page.keyboard.type('bloody');
    await expect(page.locator('.finder .place .name')).toHaveText(["<font color='#FF0000'>Bloody</font> &amp; Broken Tower <b>East</b>"]);
    await expect(page.locator('.finder .place .name font'), 'markup in a name is written out, not run').toHaveCount(0);

    await page.keyboard.press('Escape');
    await page.keyboard.type('kagrenzel');
    const cut = await page.locator('.finder .place .name').evaluate((name) => name.scrollWidth > name.clientWidth);
    expect(cut, 'a name longer than the row ends in an ellipsis').toBe(true);

    await page.keyboard.press('Escape');
    // A key of another layout, as the host sends it: its letter is its key.
    await page.evaluate(() => {
      for (const key of 'Храм') document.body.dispatchEvent(new KeyboardEvent('keydown', { key, code: 'KeyQ', bubbles: true }));
    });
    expect(await page.locator('.finder .place mark').allTextContents(), 'other letters are found too').toEqual(['Храм']);
    expect(stage.errors).toEqual([]);
  });

  test('a movie whose search Lodestar does not know keeps its own, with the movie\'s hints', async ({ page }) => {
    const stage = await openStage(page, 'map', 'movieSearch');
    expect(await found(stage)).toBe(null);
    await expect(page.locator('.finder')).toHaveCount(0);
    expect(await stage.harness((h) => h.hasKeys())).toBe(false);
    expect((await bars(stage)).at(-1)).toMatchObject({ mode: 2, search: false });
    await expect(hint(page, 'Search')).toBeVisible();
    await expect(cap(page, 'Space')).toBeVisible();
  });

  test('the search losing the keys in the host gives the movie its own search back', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    // As if the page had not held Escape: the host ends UI mode on it.
    await page.evaluate(() => window.magelight.send('__escapecapture', '0'));
    await page.keyboard.press('Escape');
    expect(await stage.harness((h) => h.hasKeys())).toBe(false);
    expect(await found(stage)).toBe(null);
    expect((await bars(stage)).at(-1)).toMatchObject({ mode: 2, search: false });
    await expect(hint(page, 'Search'), "the movie's own search, with its hints").toBeVisible();
    expect(await finder(stage)).toEqual([]);

    // Not again until the movie has left its search.
    await stage.harness((h) => h.event('search'));
    expect(await found(stage)).toBe(null);
    await stage.harness((h) => h.event('world'));
    await stage.harness((h) => h.event('search'));
    expect((await found(stage)).places.length).toBeGreaterThan(0);
  });

  test('the map closing, or the overlay switched off, takes the search down and gives the keys back', async ({ page }) => {
    const stage = await openStage(page, 'map', 'search');
    await stage.harness((h) => h.event('close'));
    expect(await found(stage)).toBe(null);
    expect(await stage.harness((h) => h.hasKeys())).toBe(false);
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    const again = await openStage(page, 'map', 'search');
    await again.harness((h) => h.event('off'));
    expect(await again.harness((h) => h.hasKeys())).toBe(false);
    await expect(page.locator('.finder')).toHaveCount(0);
  });
});

// The UI scale (--ls-scale, which Core sends with the theme): the bar stands where the game's does and the
// search from near the top of the screen down to the bar, in full units of a 1080-line screen at any scale; the
// search's width and everything in it, the date and the hints are drawn at the scale.
test('map: the bar and the search stand where they do at any UI scale, and what is in them follows the scale', async ({ page }) => {
  for (const scale of [1, 0.8]) {
    await openStage(page, 'map', 'search', { scale });
    await expect(page.locator('.finder')).toBeVisible();
    await page.waitForTimeout(450); // the entrance
    const { width, height } = page.viewportSize();
    const full = height / 1080;
    const box = (selector) => page.locator(selector).first().evaluate((element) => element.getBoundingClientRect().toJSON());
    const [foot, column, art] = await Promise.all(['.foot', '.finder .column', '.where .art'].map(box));
    const near = (actual, expected, what) => expect(Math.abs(actual - expected), what).toBeLessThanOrEqual(1);
    near(foot.x, 64 * full, 'the bar\'s left end');
    near(foot.x + foot.width, width - 64 * full, 'the bar\'s right end');
    near(foot.y + foot.height, height - 18 * full, 'the bar\'s foot');
    near(column.x, 72 * full, 'the search\'s left edge');
    near(column.y, 72 * full, 'the search\'s top');
    near(column.y + column.height, height - 150 * full, 'the search\'s foot');
    near(column.width, 640 * full, 'the search\'s width');
    near(art.width, 46 * full * scale, 'the map\'s icon in the bar');
  }
});
