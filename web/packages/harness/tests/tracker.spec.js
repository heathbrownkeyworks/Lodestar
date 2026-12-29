// The quest tracker on the stage: the quests the player tracks, two at most, in the Journal's order, each with
// what is left to do; an objective done or failed stays its 3 seconds, struck out or red; the column fades away
// while the player stands still, comes back at the first step, and comes back for a while when a quest changes.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const readings = (stage) => stage.harness((h) => h.received('tracker').filter(Boolean).map((text) => JSON.parse(text)));
const last = async (stage) => (await readings(stage)).at(-1);
const event = (stage, ...ids) => stage.harness((h, list) => list.forEach((id) => h.event(id)), ids);
const up = (stage) => stage.harness((h) => h.isUp());

const names = (page) => page.locator('.head .name').allInnerTexts();

test.describe('quest tracker', () => {
  test('the tracked quests in the Journal order, with what is left to do; untracked and completed quests are not sent', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    expect(await readings(stage)).toEqual([
      {
        quests: [
          { id: 115123, name: 'Diplomatic Immunity', art: 'quest-main', objectives: [{ id: 0, text: 'Meet Malborn in Solitude' }] },
          {
            id: 136529,
            name: 'Loud and Clear',
            art: 'quest-thieves',
            objectives: [
              { id: 1, text: 'Burn three bee hives (1/3)' },
              { id: 2, text: "Find Aringoth's safe" },
            ],
          },
        ],
        more: 1,
      },
    ]);
    expect(await names(page)).toEqual(['DIPLOMATIC IMMUNITY', 'LOUD AND CLEAR']);
    expect(await page.locator('.objective .text').allInnerTexts()).toEqual([
      'Meet Malborn in Solitude',
      'Burn three bee hives (1/3)',
      "Find Aringoth's safe",
    ]);
    await expect(page.locator('.more')).toHaveText('+ 1 more tracked');
    expect(stage.errors).toEqual([]);
  });

  test('at the right under the active effects, held by its right edge, and on screen', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    const box = await page.locator('.tracker').boundingBox();
    // 1920 by 1080: a full unit is a pixel. 56 in from the right and 400 down, 440 wide.
    expect(Math.round(box.x + box.width)).toBe(1920 - 56);
    expect(Math.round(box.y)).toBe(400);
    expect(Math.round(box.width)).toBe(440);
    expect(stage.errors).toEqual([]);
  });

  test('two quests at most, Miscellaneous last (so the first left out), and how many more are tracked', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'many');
    const sent = await last(stage);
    expect(sent.quests.map((quest) => quest.name)).toEqual(['Diplomatic Immunity', 'Loud and Clear']);
    expect(sent.more).toBe(9);
    await expect(page.locator('.head')).toHaveCount(2);
    await expect(page.locator('.more')).toHaveText('+ 9 more tracked');

    const five = await openStage(page, 'tracker', 'five');
    const both = await last(five);
    expect(both.quests.map((quest) => quest.id)).not.toContain(0);
    expect(both.more).toBe(3);
    // With one quest left, Miscellaneous is drawn under it.
    await event(five, 'untrack', 'untrack', 'untrack');
    const one = await last(five);
    expect(one.quests.map((quest) => quest.name)).toEqual(['Diplomatic Immunity', 'Miscellaneous']);
    expect(one.quests.at(-1)).toMatchObject({ id: 0, art: 'quest-misc' });
    expect(one.quests.at(-1).objectives.map((objective) => objective.id)).toEqual([331100000, 331245001]);
    expect(one.more).toBeUndefined();
    await expect(page.locator('.more')).toHaveCount(0);
  });

  test('an objective done is struck out with a check, the next one comes, and the done one goes after 3 seconds', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    await event(stage, 'advance');
    expect((await last(stage)).quests[0].objectives).toEqual([
      { id: 0, text: 'Meet Malborn in Solitude', done: true },
      { id: 1, text: 'Give Malborn the gear you want smuggled in' },
    ]);
    await expect(page.locator('.objective.done .text')).toHaveText('Meet Malborn in Solitude');
    await expect(page.locator('.objective.done img')).toHaveAttribute('src', /objective-done\.png$/);

    await expect.poll(async () => (await last(stage)).quests[0].objectives, { timeout: 5000 }).toEqual([{ id: 1, text: 'Give Malborn the gear you want smuggled in' }]);
    await expect(page.locator('.objective.done')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('an objective failed is drawn red with the failed mark; a quest completed goes once its last objective has', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    await event(stage, 'untrack', 'fail');
    expect((await last(stage)).quests[1].objectives).toEqual([
      { id: 1, text: 'Burn three bee hives (1/3)', failed: true },
      { id: 2, text: "Find Aringoth's safe" },
    ]);
    await expect(page.locator('.objective.failed img')).toHaveAttribute('src', /objective-failed\.png$/);

    await event(stage, 'complete');
    expect((await last(stage)).quests[0].objectives).toEqual([{ id: 0, text: 'Meet Malborn in Solitude', done: true }]);
    await expect.poll(async () => (await last(stage)).quests.map((quest) => quest.name), { timeout: 5000 }).toEqual(['Loud and Clear']);
    await expect(page.locator('.head')).toHaveCount(1);
    expect(stage.errors).toEqual([]);
  });

  test('a new quest comes in first; untracking one takes it out; with nothing tracked the view is hidden', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    await event(stage, 'newQuest');
    expect((await last(stage)).quests[0]).toMatchObject({ id: 401977, name: 'The Golden Claw', art: 'quest-side' });
    expect((await last(stage)).more).toBe(2);
    await expect(page.locator('.head')).toHaveCount(2);

    await event(stage, 'untrack', 'untrack', 'untrack');
    expect((await last(stage)).quests.map((quest) => quest.name)).toEqual(['The Golden Claw']);
    await event(stage, 'untrack');
    expect(await up(stage)).toBe(false);
    expect(stage.errors).toEqual([]);
  });

  test('standing still: the column fades slowly as it drifts right, and the first step brings it back at once', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    const column = page.locator('.tracker');
    const settled = () =>
      column.evaluate(async (element) => {
        await Promise.all(element.getAnimations().map((animation) => animation.finished));
        const style = getComputedStyle(element);
        return { opacity: Number(style.opacity), x: new DOMMatrix(style.transform).e, time: style.transitionDuration };
      });

    await event(stage, 'still');
    expect((await last(stage)).still).toBe(true);
    await expect(column).toHaveClass(/resting/);
    expect(await settled()).toEqual({ opacity: 0, x: 10, time: '1.6s, 1.6s' });
    expect(await up(stage), 'the view stays up: only the page fades it').toBe(true);

    await event(stage, 'moves');
    expect((await last(stage)).still).toBeUndefined();
    await expect(column).not.toHaveClass(/resting/);
    expect(await settled()).toEqual({ opacity: 0.5, x: 0, time: '0.34s, 0.62s' });
    expect(stage.errors).toEqual([]);
  });

  test('tracker opacity defaults to 50%, covers the entire tracker, and still fades to 0 when resting', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'typical');
    const column = page.locator('.tracker');
    const settledOpacity = () =>
      column.evaluate(async (element) => {
        await Promise.all(element.getAnimations().map((animation) => animation.finished));
        return Number(getComputedStyle(element).opacity);
      });

    expect(await settledOpacity()).toBe(0.5);

    await event(stage, 'trackerDim');
    expect(await settledOpacity()).toBe(0.25);

    await event(stage, 'still');
    expect(await settledOpacity()).toBe(0);
    await event(stage, 'moves');
    expect(await settledOpacity()).toBe(0.25);

    await event(stage, 'trackerFull');
    expect(await settledOpacity()).toBe(1);
    expect(stage.errors).toEqual([]);
  });

  test('standing still: a change to the quests brings the column back for a while; a fight keeps it up', async ({ page }) => {
    await page.clock.install();
    const stage = await openStage(page, 'tracker', 'still');
    const column = page.locator('.tracker');
    await expect(column).toHaveClass(/resting/);

    await event(stage, 'advance');
    expect((await last(stage)).still).toBe(true);
    await expect(column).not.toHaveClass(/resting/);
    await page.clock.runFor(6100);
    await expect(column).toHaveClass(/resting/);

    await event(stage, 'engage');
    expect((await last(stage)).still).toBeUndefined();
    await event(stage, 'still');
    expect((await last(stage)).still, 'ready for a fight is never still').toBeUndefined();
    await expect(column).not.toHaveClass(/resting/);
    expect(stage.errors).toEqual([]);
  });

  test('hidden in a menu and in dialogue, and back when it closes', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'menu');
    expect(await up(stage)).toBe(false);
    expect(await readings(stage)).toEqual([]);
    await event(stage, 'menuCloses');
    expect(await up(stage)).toBe(true);
    await event(stage, 'dialogue');
    expect(await up(stage)).toBe(false);
    await event(stage, 'dialogueEnds');
    expect(await up(stage)).toBe(true);

    const empty = await openStage(page, 'tracker', 'empty');
    expect(await up(empty)).toBe(false);
  });

  test('unkind data: long names clipped to one line, three objectives a quest and "+ N more", empty words left out, all on screen', async ({ page }) => {
    const stage = await openStage(page, 'tracker', 'stress');
    const sent = await last(stage);
    expect(sent.quests).toHaveLength(2);
    expect(sent.more).toBe(6);

    // The lines in order: each quest's head, its objectives (the empty words of the second left out), and
    // "+ N more" under one with more than three.
    const kinds = await page.locator('.tracker > .line').evaluateAll((all) => all.map((line) => line.classList[1]));
    expect(kinds).toEqual(['head', 'objective', 'objective', 'objective', 'extra', 'head', 'objective', 'more']);
    await expect(page.locator('.extra')).toHaveText('+ 4 more');
    const first = page.locator('.head .name').first();
    expect((await first.innerText()).endsWith('…')).toBe(true);
    expect((await first.boundingBox()).height, 'one line').toBeLessThan(30);

    const outside = await page.locator('.tracker .text, .tracker .name').evaluateAll((all) =>
      all.map((element) => element.getBoundingClientRect()).filter((box) => box.right > 1920 || box.left < 0).length,
    );
    expect(outside).toBe(0);
    expect(stage.errors).toEqual([]);
  });
});
