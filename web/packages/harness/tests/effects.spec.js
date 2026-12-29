// The active effects on the stage: the timed effects on the player are drawn with the time each has left and
// the icon of their kind, the list follows the game, and the view goes with the HUD.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/effects.json', import.meta.url), 'utf8'));

// The lists sent so far, without the empty messages that go with hiding the view.
const lists = (stage) => stage.harness((h) => h.received('effects').filter(Boolean).map((text) => JSON.parse(text)));
const row = (page, name) => page.getByText(name, { exact: true });

// Six are drawn at most, the soonest to end first: the five soonest run out, so the long ones have room.
const soonestGo = (stage) => stage.harness((h) => {
  for (let i = 0; i < 5; i += 1) h.event('expire');
});

test.describe('effects', () => {
  test('the timed effects are drawn with the time left, the soonest to end first', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    expect(await lists(stage)).toEqual([
      [
        { id: 4101, name: 'Lingering Damage Health', left: 7, total: 10, harm: true, from: 5, arch: 0, resist: 40, av: 24, school: -1 },
        { id: 4102, name: 'Oakflesh', left: 19, total: 60, harm: false, from: 0, arch: 34, resist: -1, av: 39, school: 18 },
        { id: 4103, name: 'Fortify Health', left: 46, total: 60, harm: false, from: 7, arch: 34, resist: -1, av: 24, school: -1 },
        { id: 4104, name: 'Resist Frost', left: 58, total: 60, harm: false, from: 7, arch: 0, resist: -1, av: 43, school: -1 },
        { id: 4105, name: 'Candlelight', left: 60, total: 60, harm: false, from: 0, arch: 12, resist: -1, av: -1, school: 18 },
        { id: 4106, name: 'Fortify Carry Weight', left: 152, total: 300, harm: false, from: 7, arch: 0, resist: -1, av: 32, school: -1 },
      ],
    ]);
    for (const [name, left] of [
      ['Lingering Damage Health', '0:07'],
      ['Oakflesh', '0:19'],
      ['Fortify Health', '0:46'],
      ['Resist Frost', '0:58'],
      ['Candlelight', '1:00'],
      ['Fortify Carry Weight', '2:32'],
    ]) {
      await expect(row(page, name)).toBeVisible();
      await expect(row(page, left)).toBeVisible();
    }
    // Too long to go, with no time at all, hidden from the interface, switched off: none of these is sent.
    for (const name of ['Blessing of Talos', 'Well Rested', 'The Warrior Stone', 'Vampire Sunlight Damage', 'Fortify Sneak']) {
      await expect(row(page, name)).toHaveCount(0);
    }
    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core' && message.channel !== 'layout')), 'the page sends nothing but its room (layout.spec.js)').toEqual([]);
  });

  test("each effect has the icon the game's numbers for it name, and one they do not place a plain one", async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await expect(row(page, 'Oakflesh')).toBeVisible();
    const icons = () => page.locator('.list img').evaluateAll((images) => images.map((image) => image.getAttribute('src').split('/').pop()));
    expect(await icons()).toEqual(['poison.png', 'ward.png', 'health.png', 'frost.png', 'torch.png', 'carry.png']);

    await stage.harness((h) => h.event('setting'));
    await soonestGo(stage);
    await expect(row(page, 'Well Rested')).toBeVisible();
    const rested = await page.locator('.row', { hasText: 'Well Rested' }).locator('img').getAttribute('src');
    expect(rested.split('/').pop(), 'nothing places Well Rested').toBe('buff.png');
  });

  test('a time of an hour or more is drawn with its hours', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await stage.harness((h) => h.event('setting'));
    await soonestGo(stage);
    await expect(row(page, 'Well Rested')).toBeVisible();
    await expect(row(page, '7:40:00')).toBeVisible();
  });

  test('a second passing takes a second off every time', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await stage.harness((h) => h.event('second'));
    await expect(row(page, '0:06')).toBeVisible();
    await expect(row(page, '0:18')).toBeVisible();
    await expect(row(page, '2:31')).toBeVisible();
    await expect(row(page, '0:07')).toHaveCount(0);
  });

  test('the list is sent again each second while a time runs, and not at all while the game is paused', async ({ page }) => {
    // The page's clock stands still, and moves only as the test runs it on.
    await page.clock.install({ time: 0 });
    await page.clock.pauseAt(1000);
    const stage = await openStage(page, 'effects', 'typical');
    await page.clock.runFor(3100);
    const sent = await lists(stage);
    expect(sent.map((list) => list[0].left)).toEqual([7, 6, 5, 4]);
    await expect(row(page, '0:04')).toBeVisible();

    await stage.harness((h) => h.event('pause'));
    const paused = (await lists(stage)).length;
    await page.clock.runFor(3100);
    expect((await lists(stage)).length).toBe(paused);
  });

  test('an effect added joins the list where its time puts it, and one that runs out leaves', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await stage.harness((h) => h.event('added'));
    await expect(row(page, 'Invisibility')).toBeVisible();
    await expect(row(page, '0:30')).toBeVisible();
    expect((await lists(stage)).at(-1).map((effect) => effect.name).slice(0, 3)).toEqual(['Lingering Damage Health', 'Oakflesh', 'Invisibility']);

    await stage.harness((h) => h.event('poisoned'));
    await expect(row(page, 'Damage Stamina Regen')).toBeVisible();
    expect((await lists(stage)).at(-1).find((effect) => effect.name === 'Damage Stamina Regen')).toMatchObject({ left: 12, total: 12, harm: true });

    await stage.harness((h) => h.event('expire'));
    await expect(row(page, 'Lingering Damage Health')).toHaveCount(0);

    // A minute on, only the long potion is left.
    await stage.harness((h) => h.event('minute'));
    await expect(row(page, 'Fortify Carry Weight')).toBeVisible();
    await expect(row(page, '1:32')).toBeVisible();
    await expect(row(page, 'Oakflesh')).toHaveCount(0);
    expect((await lists(stage)).at(-1).length).toBe(1);
  });

  test('with nothing left to draw the view is hidden', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await stage.harness((h) => h.event('dispel'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('effects').at(-1)), 'an empty message goes with hiding').toBe('');

    await stage.harness((h) => h.event('added'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(row(page, 'Invisibility')).toBeVisible();
  });

  test('the view goes while a menu is open or the HUD is off, and comes back with the same list', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    const first = (await lists(stage))[0];

    await stage.harness((h) => h.event('menuOpens'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => h.event('menuCloses'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(row(page, 'Oakflesh')).toBeVisible();

    await stage.harness((h) => h.event('hudOff'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    await stage.harness((h) => h.event('hudOn'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);

    expect(await lists(stage)).toEqual([first, first, first]);
  });

  test('in dialogue the list is down until the dialogue ends', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'dialogue');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('effects'))).toEqual([]);

    await stage.harness((h) => h.event('dialogueEnds'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(row(page, 'Oakflesh')).toBeVisible();
  });

  test('the setting decides how little must be left before an effect is drawn', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'paused');
    await stage.harness((h) => h.event('setting'));
    await soonestGo(stage);
    await expect(row(page, 'Blessing of Talos')).toBeVisible();
    await expect(row(page, 'Well Rested')).toBeVisible();
    await expect(row(page, 'The Warrior Stone'), 'an effect with no time is never drawn').toHaveCount(0);
    expect((await lists(stage)).at(-1).find((effect) => effect.name === 'Well Rested')).toMatchObject({ left: 27600, total: 28800 });
  });

  test('empty: nothing with a time running, so the view never shows', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'empty');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('effects'))).toEqual([]);

    await stage.harness((h) => h.event('added'));
    expect(await lists(stage)).toEqual([[{ id: 4112, name: '?', left: 1, total: 1, harm: false, from: -1, arch: -1, resist: -1, av: -1, school: -1 }]]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('stress: of 40 effects no more than six are sent or drawn, and they end above the quest tracker', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'stress');
    await stage.harness((h) => h.event('pause'));
    const sent = await lists(stage);
    expect(sent[0].length).toBe(6);
    for (const list of sent) expect(list.length).toBeLessThanOrEqual(6);

    const names = new Set(fixture.scenarios.stress.data.effects.map((effect) => effect.name || effect.spell).filter(Boolean));
    const drawn = (await page.locator('body').innerText()).split('\n').filter((line) => names.has(line.trim()));
    expect(drawn.length).toBeGreaterThan(0);
    expect(drawn.length).toBeLessThanOrEqual(6);
    // 1920 by 1080: the tracker stands 400 down (tracker.spec.js).
    const list = await stage.frame.locator('.list').boundingBox();
    expect(list.y + list.height).toBeLessThan(400);

    // What the game would never have drawn stays out: no time, over already, dispelled, hidden, switched off.
    const never = ['The Lord Stone', 'Agent of Mara', 'Ancient Knowledge', 'Resist Poison', 'Muffle', 'Ebonyflesh', 'Werewolf Feeding', 'Nightingale Strife'];
    for (const list of sent) expect(list.filter((effect) => never.includes(effect.name))).toEqual([]);
  });

  // The UI scale (the theme's scale, ?scale= on the stage): where the column stands and how wide a name may run stay, in full units of a 1080-line screen at
  // any scale; what is in it is drawn at the scale.
  test('at a smaller UI scale the column stands where it did, and what is in it is smaller', async ({ page }) => {
    const measure = async (scale) => {
      await openStage(page, 'effects', 'typical', { scale });
      await expect(page.locator('.seal').first()).toBeVisible();
      return page.evaluate(() => {
        const list = getComputedStyle(document.querySelector('.list'));
        const name = getComputedStyle(document.querySelector('.row .name'));
        const seal = document.querySelector('.seal').getBoundingClientRect().width;
        return { unit: innerHeight / 1080, top: parseFloat(list.top), right: parseFloat(list.right), name: parseFloat(name.maxWidth), seal };
      });
    };
    const full = await measure('1');
    const small = await measure('0.8');
    for (const at of [full, small]) {
      expect(at.top).toBeCloseTo(56 * at.unit, 1);
      expect(at.right).toBeCloseTo(56 * at.unit, 1);
      expect(at.name).toBeCloseTo(380 * at.unit, 1);
    }
    expect(small.seal / full.seal).toBeCloseTo(0.8, 2);
  });
});

// Survival: while Survival Mode is on, the needs that hold the player back are drawn above the
// timed effects, worst first, with no time: their need's word in its place and a line for how near the next stage
// is. A disease is drawn whatever Survival Mode says. The setting "survival" takes them all away.
test.describe('effects: survival', () => {
  const thirst = { id: 0xfe001801, name: 'Thirst: Parched', need: 'thirst', stage: 4, part: -1 };
  const hungry = { id: 0x05000881, name: 'Hungry', need: 'hunger', stage: 3, part: 0.4 };
  const cold = { id: 0x0500086d, name: 'Very Cold', need: 'cold', stage: 3, part: 0.25 };
  const rockjoint = { id: 0x000b877a, name: 'Rockjoint', need: 'disease', stage: 0, part: -1 };
  const poison = { id: 4101, name: 'Lingering Damage Health', left: 7, total: 10, harm: true, from: 5, arch: 0, resist: 40, av: 24, school: -1 };
  const oakflesh = { id: 4102, name: 'Oakflesh', left: 19, total: 60, harm: false, from: 0, arch: 34, resist: -1, av: 39, school: 18 };
  const survivalRow = (page, name) => page.locator('.row.need', { hasText: name });

  test('the needs come first, worst first, each once, then a disease, then the timed effects', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    expect(await lists(stage)).toEqual([[thirst, hungry, cold, rockjoint, poison, oakflesh]]);
    // The stage without its need's word, which is drawn under it.
    for (const [name, word] of [['Parched', 'Thirst'], ['Hungry', 'Hunger'], ['Very Cold', 'Cold'], ['Rockjoint', 'Disease']]) {
      await expect(survivalRow(page, name).locator('.name')).toHaveText(name);
      await expect(survivalRow(page, name).locator('.time')).toHaveText(word);
    }
    // Good, hidden or no survival spell at all: none is drawn.
    for (const name of ['Well Fed', 'Neutral State', 'The Warrior Stone']) await expect(row(page, name)).toHaveCount(0);
    // The icons by need, and a line only for a need with a value.
    const icons = await page.locator('.row.need img').evaluateAll((images) => images.map((image) => image.getAttribute('src').split('/').pop()));
    expect(icons).toEqual(['drink.png', 'food-meat.png', 'frost.png', 'disease.png']);
    await expect(survivalRow(page, 'Parched')).toHaveClass(/bare/);
    await expect(survivalRow(page, 'Hungry')).not.toHaveClass(/bare/);
    const scale = await survivalRow(page, 'Hungry').locator('.run span').evaluate((span) => span.style.transform);
    expect(scale).toBe('scaleX(0.4)');
  });

  test('with Survival Mode off only the disease stays, and the needs come back with it on', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    await stage.harness((h) => h.event('survivalOff'));
    expect((await lists(stage)).at(-1)).toEqual([rockjoint, poison, oakflesh]);
    await expect(survivalRow(page, 'Hungry')).toHaveCount(0);
    await expect(survivalRow(page, 'Rockjoint')).toBeVisible();

    await stage.harness((h) => h.event('survivalOn'));
    expect((await lists(stage)).at(-1)).toEqual([thirst, hungry, cold, rockjoint, poison, oakflesh]);
  });

  test('the setting takes every survival row away, the disease too', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    await stage.harness((h) => h.event('noSurvival'));
    expect((await lists(stage)).at(-1)).toEqual([poison, oakflesh]);
    await expect(page.locator('.row.need')).toHaveCount(0);
  });

  test('a need a stage worse keeps its place and flares once; one better does not', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    await expect(survivalRow(page, 'Hungry')).toBeVisible();
    await expect(page.locator('.worse')).toHaveCount(0);

    await stage.harness((h) => h.event('hungrier'));
    const famished = { id: 0x05000886, name: 'Famished', need: 'hunger', stage: 4, part: 0.08 };
    expect((await lists(stage)).at(-1)).toEqual([famished, thirst, cold, rockjoint, poison, oakflesh]);
    await expect(survivalRow(page, 'Famished')).toBeVisible();
    await expect(survivalRow(page, 'Famished').locator('.worse')).toHaveCount(1);
    await expect(survivalRow(page, 'Parched').locator('.worse')).toHaveCount(0);
  });

  test('by a fire the cold row says it is warming up, and out in the snow it says cold again', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    await stage.harness((h) => h.event('warming'));
    expect((await lists(stage)).at(-1)[2]).toEqual({ ...cold, part: 0.15, warming: true });
    await expect(survivalRow(page, 'Very Cold').locator('.time')).toHaveText('Warming up');
    await expect(survivalRow(page, 'Very Cold')).toHaveClass(/warming/);

    await stage.harness((h) => h.event('chilling'));
    await expect(survivalRow(page, 'Very Cold').locator('.time')).toHaveText('Cold');
  });

  test('an affliction joins the survival rows, and the list keeps to six: the longest timed effect gives way', async ({ page }) => {
    const stage = await openStage(page, 'effects', 'survival');
    await stage.harness((h) => h.event('afflicted'));
    const weakened = { id: 0x05000910, name: 'Weakened', need: 'affliction', stage: 0, part: -1 };
    expect((await lists(stage)).at(-1)).toEqual([thirst, hungry, cold, weakened, rockjoint, poison]);
    await expect(row(page, 'Oakflesh')).toHaveCount(0);
    await expect(survivalRow(page, 'Weakened').locator('.time')).toHaveText('Affliction');
  });
});
