// The sleep / wait menu on its stand-in: how many hours, by the keys, the pad and the mouse along the band of
// sky; the jumps to the parts of the day; the one answer; the hours running down; and what the game's own text
// and numbers may be at their worst.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const heading = (page, name) => page.getByRole('heading', { name });
const number = (page) => page.locator('.number');
const unit = (page) => page.locator('.unit');
const date = (page) => page.locator('.date');
const from = (page) => page.locator('.then .from');
const to = (page) => page.locator('.then .to');
const when = (page) => page.locator('.then .when');
const sun = (page) => page.locator('.sun img');
const slider = (page) => page.getByRole('slider');
const jump = (page, name) => page.locator('.jumps').getByRole('button', { name });
const meter = (page) => page.locator('[role="meter"]');
const answers = (page) => page.locator('.answers').getByRole('button');
const answer = (page, name) => page.locator('.answers').getByRole('button', { name });
const hint = (page, name) => page.locator('footer').getByRole('button', { name });
const fewer = (page) => page.getByRole('button', { name: 'An hour fewer' });
const more = (page) => page.getByRole('button', { name: 'An hour more' });
const dayFewer = (page) => page.getByRole('button', { name: 'A day fewer' });
const dayMore = (page) => page.getByRole('button', { name: 'A day more' });
const press = async (page, ...keys) => {
  for (const key of keys) await page.keyboard.press(key);
};
const isUp = (stage) => stage.harness((h) => h.isUp());
const updates = async (stage) => (await stage.harness((h) => h.received('update'))).map((text) => JSON.parse(text));

// What is cut off, over something else or off the screen, as a list of words.
const faults = (page) =>
  page.evaluate(() => {
    const found = [];
    const within = (inner, outer) => inner.left >= outer.left - 1 && inner.right <= outer.right + 1 && inner.top >= outer.top - 1 && inner.bottom <= outer.bottom + 1;
    const screen = { left: 0, top: 0, right: innerWidth, bottom: innerHeight };
    const bar = document.querySelector('footer').getBoundingClientRect();
    if (!within(bar, screen)) found.push('the hint bar leaves the screen');
    const parts = '.kicker, h1, .date, .stage, .sun, .band, .start, .tick .hour, .label, .readout, .number, .unit, .step, .then, .clocks, .when, .jumps, .jump, .answers, .button';
    for (const part of document.querySelector('.middle').querySelectorAll(parts)) {
      const name = `${part.className} "${part.textContent.trim().slice(0, 30)}"`;
      const box = part.getBoundingClientRect();
      if (!within(box, screen)) found.push(`${name} leaves the screen`);
      if (box.bottom > bar.top + 1) found.push(`${name} is over the hint bar`);
    }
    // What is written: none of it runs past the sides of its own box.
    for (const part of document.querySelector('.middle').querySelectorAll('.kicker, h1, .date, .number, .unit, .clocks, .when, .jump, .button .label')) {
      const cut = part.scrollWidth > part.clientWidth + 1;
      if (cut && getComputedStyle(part).display !== 'inline') found.push(`"${part.textContent.trim().slice(0, 30)}" is cut off`);
    }
    // The names of the parts of the day over the band: none over another.
    const names = [...document.querySelectorAll('.start')].map((each) => each.getBoundingClientRect()).sort((a, b) => a.left - b.left);
    for (let i = 1; i < names.length; i++) if (names[i].left < names[i - 1].right) found.push('two names of the parts of the day are one over the other');
    for (const each of document.querySelectorAll('footer .hint')) {
      if (!within(each.getBoundingClientRect(), screen)) found.push(`the hint "${each.textContent}" leaves the screen`);
    }
    if (document.documentElement.scrollWidth > innerWidth || document.documentElement.scrollHeight > innerHeight) found.push('the page is larger than the screen');
    return found;
  });

// Where on the band a count of hours ends, for the mouse.
const along = async (page) => {
  const box = await page.locator('.band').boundingBox();
  return { at: (hours) => box.x + (box.width * hours) / 24, y: box.y + box.height / 2, box };
};

test.describe('sleep', () => {
  test('typical: asks how long to wait, under the game\'s date and the sun, at one hour', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await expect(heading(page, 'Wait how long?')).toBeVisible();
    await expect(page.locator('.kicker')).toHaveText('Pass the time');
    await expect(date(page)).toHaveText('Morndas, 9:42 AM, 17th of Last Seed, 4E 201');
    await expect(number(page)).toHaveText('1');
    await expect(unit(page)).toHaveText('hour');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '1');
    await expect(slider(page)).toHaveAttribute('aria-valuemin', '1');
    await expect(slider(page)).toHaveAttribute('aria-valuemax', '24');
    await expect(from(page)).toHaveText('9:42 AM');
    await expect(to(page)).toHaveText('10:42 AM');
    await expect(when(page)).toHaveText('Morning');
    await expect(sun(page)).toHaveAttribute('src', /\/sun\.png$/);
    // The band: a day from now, the parts of the day named where they start, the hours of the day under it.
    await expect(page.locator('.start')).toHaveText(['Dawn', 'Morning', 'Afternoon', 'Evening', 'Night']);
    await expect(page.locator('.start.on')).toHaveText('Morning');
    await expect(page.locator('.below .label')).toHaveText('Now');
    await expect(page.locator('.tick .hour').first()).toHaveText('Noon');
    await expect(page.locator('.beyond')).toHaveCount(0);
    await expect(dayMore(page), 'no day to step in a most of a day').toHaveCount(0);
    await expect(page.locator('.jumps .plus')).toHaveText(['+20', '+23', '+3', '+9', '+12']);
    await expect(answers(page)).toHaveText(['Wait', 'Back']);
    await expect(page.locator('.answers img')).toHaveAttribute('src', /\/wait\.png$/);
    await expect(page.locator('footer')).toContainText('Hours');
    await expect(page.locator('footer')).toContainText('Part of the day');
    await expect(hint(page, 'Wait')).toBeVisible();
    await expect(hint(page, 'Back')).toBeVisible();
    await expect(meter(page)).toHaveCount(0);
    expect(await said(stage)).toEqual([]);
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('sleeping, as the plugin sends it today: the bedroll, the moons read out of the game\'s text, and the hours the game\'s menu is at', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'sleeping');
    expect(Object.keys(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).sort()).toEqual(['hours', 'max', 'sleeping', 'time', 'waiting']);
    await expect(heading(page, 'Sleep how long?')).toBeVisible();
    await expect(page.locator('.kicker')).toHaveText('Rest');
    await expect(page.locator('.horizon')).toHaveClass(/sleeping/);
    await expect(page.locator('.answers img')).toHaveAttribute('src', /\/sleep\.png$/);
    await expect(date(page)).toHaveText('Fredas, 11:08 PM, 3rd of Frostfall, 4E 201');
    await expect(number(page)).toHaveText('8');
    await expect(unit(page)).toHaveText('hours');
    await expect(from(page)).toHaveText('11:08 PM');
    await expect(to(page)).toHaveText('7:08 AM');
    await expect(when(page)).toHaveText('Dawn · tomorrow');
    await expect(sun(page)).toHaveAttribute('src', /\/sun\.png$/);
    await expect(answers(page)).toHaveText(['Sleep', 'Back']);
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|8']);
    await expect(heading(page, 'Sleeping')).toBeVisible();
    await expect(page.locator('.kicker')).toHaveText('Resting');
    expect(await faults(page)).toEqual([]);
  });

  test('left and right take an hour off and add one, and stop at one and at the most', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'KeyA');
    await expect(number(page)).toHaveText('1');
    await expect(fewer(page)).toBeDisabled();
    await press(page, 'KeyD');
    await expect(number(page)).toHaveText('2');
    await expect(unit(page)).toHaveText('hours');
    await expect(to(page)).toHaveText('11:42 AM');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '2');
    await press(page, 'KeyD', 'KeyD', 'KeyA');
    await expect(number(page)).toHaveText('3');
    for (let i = 0; i < 30; i++) await page.keyboard.press('KeyD');
    await expect(number(page)).toHaveText('24');
    await expect(more(page)).toBeDisabled();
    await expect(to(page)).toHaveText('9:42 AM');
    await expect(when(page)).toHaveText('Morning · tomorrow');
    expect(await said(stage), 'counting says nothing').toEqual([]);
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|24']);
  });

  test('a held key goes faster where there are many hours, and a held accept or cancel is not a second press', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'stress');
    await expect(number(page)).toHaveText('744');
    await page.keyboard.down('BracketLeft'); // one hour
    await page.keyboard.down('BracketLeft'); // held: a twentieth of the most, 37
    await page.keyboard.down('BracketLeft');
    await page.keyboard.up('BracketLeft');
    await expect(number(page)).toHaveText('669');
    await page.keyboard.down('ShiftRight');
    await page.keyboard.down('ShiftRight');
    await page.keyboard.up('ShiftRight');
    expect(await said(stage)).toEqual(['ok|669']);
    await page.keyboard.down('ShiftRight');
    await page.keyboard.up('ShiftRight');
    expect(await said(stage), 'the answer is given once').toEqual(['ok|669']);
  });

  test('accept says the hours once, and they pass: an hour off each second, until the game closes the menu', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'KeyD', 'KeyD', 'KeyE');
    expect(await said(stage)).toEqual(['ok|3']);
    await expect(heading(page, 'Waiting')).toBeVisible();
    await expect(page.locator('.kicker')).toHaveText('Time passes');
    await expect(number(page)).toHaveText('3');
    await expect(unit(page)).toHaveText('hours left');
    await expect(slider(page)).toHaveCount(0);
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '3');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '3');
    await expect(to(page)).toHaveText('12:42 PM');
    await expect(page.locator('.jumps')).toHaveCount(0);
    await expect(answers(page)).toHaveText(['Stop']);
    await expect(fewer(page)).toBeDisabled();
    await expect(more(page)).toBeDisabled();
    await expect(hint(page, 'Wait')).toHaveCount(0);
    await expect(hint(page, 'Stop')).toBeVisible();

    // No second answer, and the count is no longer the player's.
    await press(page, 'KeyE', 'KeyD', 'KeyA', 'Enter');
    await fewer(page).click({ force: true });
    expect(await said(stage)).toEqual(['ok|3']);
    await expect(number(page)).toHaveText('3');

    await expect(number(page)).toHaveText('2', { timeout: 3000 });
    await expect(date(page)).toHaveText('Morndas, 10:42 AM, 17th of Last Seed, 4E 201');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '2');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '3');
    await expect(from(page)).toHaveText('10:42 AM');
    await expect(to(page), 'when they end stays as it was').toHaveText('12:42 PM');
    await expect(number(page)).toHaveText('1', { timeout: 3000 });
    await expect(unit(page)).toHaveText('hour left');
    await expect(date(page)).toHaveText('Morndas, 11:42 AM, 17th of Last Seed, 4E 201');
    expect(await faults(page)).toEqual([]);
    await expect.poll(() => isUp(stage), { timeout: 3000 }).toBe(false);
    expect((await updates(stage)).map((update) => [update.hours, update.waiting])).toEqual([[3, true], [2, true], [1, true]]);
    expect(await said(stage)).toEqual(['ok|3']);
    expect(stage.errors).toEqual([]);
  });

  test('cancel while choosing closes the menu, and nothing was asked for', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'KeyD', 'Tab');
    expect(await said(stage)).toEqual(['close']);
    expect(await isUp(stage)).toBe(false);
  });

  test('cancel while the hours pass stops them, and the menu opened again is a new question', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'KeyD', 'KeyD', 'KeyD', 'KeyE');
    await expect(heading(page, 'Waiting')).toBeVisible();
    await press(page, 'Tab');
    expect(await said(stage)).toEqual(['ok|4', 'close']);
    expect(await isUp(stage)).toBe(false);
    await page.waitForTimeout(1300);
    expect((await updates(stage)).length, 'no hour passes once the menu has gone').toBe(1);

    await page.keyboard.press('F4');
    expect(await isUp(stage)).toBe(true);
    await expect(heading(page, 'Wait how long?')).toBeVisible();
    await expect(number(page)).toHaveText('1');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '1');
    await expect(answers(page)).toHaveText(['Wait', 'Back']);
    await press(page, 'KeyD', 'KeyE');
    expect(await said(stage)).toEqual(['ok|4', 'close', 'ok|2']);
  });

  test('Escape and the pad\'s B end the menu in the host: the page holds neither and says nothing', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0']);
    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(false);
    await page.keyboard.press('F4');
    await press(page, 'KeyD', 'KeyE');
    await stage.harness((h) => h.input.tap('east'));
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['ok|2']);
  });

  test('the pad: the d-pad and the stick count, A answers', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await stage.harness((h) => {
      h.input.tap('dpadRight');
      h.input.tap('stickRight');
      h.input.tap('dpadRight');
      h.input.tap('stickLeft');
    });
    await expect(number(page)).toHaveText('3');
    await stage.harness((h) => h.input.tap('dpadUp')); // to the evening
    await expect(number(page)).toHaveText('9');
    await stage.harness((h) => h.input.tap('dpadDown')); // back to the afternoon
    await expect(number(page)).toHaveText('3');
    await expect(page.locator('html')).toHaveAttribute('data-ml-input', 'gamepad');
    await expect(page.locator('footer .gp').first()).toBeVisible();
    expect(await faults(page)).toEqual([]);
    await stage.harness((h) => h.input.tap('south'));
    expect(await said(stage)).toEqual(['ok|3']);
    await expect(heading(page, 'Waiting')).toBeVisible();
    await stage.harness((h) => h.input.tap('south'));
    expect(await said(stage)).toEqual(['ok|3']);
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'F2', 'ArrowRight', 'ArrowRight', 'ArrowLeft', 'ArrowRight', 'Space');
    expect(await said(stage)).toEqual(['ok|3']);
  });

  test('the mouse on the band: a click along it, a drag, and past its ends', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    const { at, y, box } = await along(page);
    await page.mouse.click(at(12), y);
    await expect(number(page)).toHaveText('12');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '12');
    await expect(to(page)).toHaveText('9:42 PM');
    await expect(sun(page)).toHaveAttribute('src', /\/moons\.png$/);
    // The end of the lit sky stands where the mouse is.
    await expect.poll(async () => Math.abs((await page.locator('.band .end').boundingBox()).x + 1.5 - at(12))).toBeLessThanOrEqual(2);

    await page.mouse.move(at(12), y);
    await page.mouse.down();
    await page.mouse.move(at(18), y + 40, { steps: 4 });
    await expect(number(page)).toHaveText('18');
    await page.mouse.move(box.x + box.width + 300, y, { steps: 4 });
    await expect(number(page)).toHaveText('24');
    await page.mouse.move(box.x - 300, y, { steps: 4 });
    await expect(number(page)).toHaveText('1');
    await page.mouse.move(at(7), y, { steps: 4 });
    await page.mouse.up();
    await expect(number(page)).toHaveText('7');
    await page.mouse.move(at(20), y, { steps: 4 }); // let go: it follows no more
    await expect(number(page)).toHaveText('7');
    expect(await said(stage), 'the band says nothing to the game').toEqual([]);
    await answer(page, 'Wait').click();
    expect(await said(stage)).toEqual(['ok|7']);
  });

  test('up and down go to the start of the next part of the day and back, and the jumps under the band do the same', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical'); // 9:42 AM
    const seen = [];
    for (let i = 0; i < 6; i++) {
      await press(page, 'KeyW');
      seen.push(await number(page).textContent());
    }
    expect(seen, 'afternoon, evening, night, dawn, morning, and no further within a day').toEqual(['3', '9', '12', '20', '23', '23']);
    await expect(page.locator('.start.on')).toHaveText('Morning');
    await press(page, 'KeyS');
    await expect(number(page)).toHaveText('20');
    for (let i = 0; i < 6; i++) await press(page, 'KeyS');
    await expect(number(page), 'back past the first is one hour').toHaveText('1');

    await jump(page, 'Evening').click();
    await expect(number(page)).toHaveText('9');
    await expect(to(page)).toHaveText('6:42 PM');
    await expect(when(page)).toHaveText('Evening');
    await expect(jump(page, 'Evening')).toHaveClass(/on/);
    expect(await said(stage), 'a jump says nothing to the game').toEqual([]);
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|9']);
  });

  test('the mouse on the buttons: an hour fewer and more, the answer, and the way out', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await expect(fewer(page)).toBeDisabled();
    await more(page).click();
    await more(page).click();
    await more(page).click();
    await fewer(page).click();
    await expect(number(page)).toHaveText('3');
    await press(page, 'KeyD'); // the keys go on from where the mouse left it
    await expect(number(page)).toHaveText('4');
    await press(page, 'Enter'); // the pad's A, with the button the mouse clicked last still in hand: one answer
    await expect(number(page)).toHaveText('4');
    expect(await said(stage)).toEqual(['ok|4']);
    await expect(answers(page)).toHaveText(['Stop']);
    await answer(page, 'Stop').click();
    expect(await said(stage)).toEqual(['ok|4', 'close']);
    expect(await isUp(stage)).toBe(false);

    await page.keyboard.press('F4');
    await answer(page, 'Back').click();
    expect(await said(stage)).toEqual(['ok|4', 'close', 'close']);
    expect(await isUp(stage)).toBe(false);
  });

  test('the mouse on the hints: each does what its key does', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await hint(page, 'Back').click();
    expect(await said(stage)).toEqual(['close']);
    await page.keyboard.press('F4');
    await press(page, 'KeyD');
    await hint(page, 'Wait').click();
    expect(await said(stage)).toEqual(['close', 'ok|2']);
    await expect(hint(page, 'Wait')).toHaveCount(0);
    await hint(page, 'Stop').click();
    expect(await said(stage)).toEqual(['close', 'ok|2', 'close']);
    expect(await isUp(stage)).toBe(false);
  });

  test('the clock moves on while the player chooses: the date and the end move, the count stays', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    await press(page, 'KeyD', 'KeyD');
    await stage.harness((h) => h.event('clock'));
    await expect(date(page)).toHaveText('Morndas, 9:43 AM, 17th of Last Seed, 4E 201');
    await expect(from(page)).toHaveText('9:43 AM');
    await expect(to(page)).toHaveText('12:43 PM');
    await expect(number(page)).toHaveText('3');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '3');
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|3']);
  });

  test('an update takes sleeping and the most from the game, and never the count while the player chooses', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'typical');
    for (let i = 0; i < 19; i++) await page.keyboard.press('KeyD');
    await expect(number(page)).toHaveText('20');
    await stage.harness((h) => h.event('bed'));
    await expect(heading(page, 'Sleep how long?')).toBeVisible();
    await expect(answers(page)).toHaveText(['Sleep', 'Back']);
    await expect(page.locator('.answers img')).toHaveAttribute('src', /\/sleep\.png$/);
    expect((await updates(stage))[0].hours, 'the game\'s menu is still at one').toBe(1);
    await expect(number(page)).toHaveText('20');

    await stage.harness((h) => h.event('limit')); // the most is 12 now
    await expect(slider(page)).toHaveAttribute('aria-valuemax', '12');
    await expect(number(page)).toHaveText('12');
    // Past the most the band is hatched, and the parts of the day that are further are not to be had.
    await expect(page.locator('.beyond')).toHaveCount(1);
    await expect(jump(page, 'Dawn')).toBeDisabled();
    await expect(jump(page, 'Night')).toBeEnabled();
    const { at, y } = await along(page);
    await page.mouse.click(at(20), y);
    await expect(number(page), 'a click past the most is the most').toHaveText('12');
    await press(page, 'KeyD');
    await expect(number(page)).toHaveText('12');
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|12']);
  });

  test('passing: shown with the hours already passing, it takes no answer and counts down with the game', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'passing');
    await expect(heading(page, 'Waiting')).toBeVisible();
    await expect(number(page)).toHaveText('6');
    await expect(unit(page)).toHaveText('hours left');
    await expect(slider(page)).toHaveCount(0);
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '6');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '6');
    await expect(to(page)).toHaveText('10:15 PM');
    await expect(when(page)).toHaveText('Night');
    await expect(sun(page)).toHaveAttribute('src', /\/moons\.png$/);
    await expect(answers(page)).toHaveText(['Stop']);
    await press(page, 'KeyE', 'KeyD', 'Enter');
    expect(await said(stage)).toEqual([]);
    await expect(number(page)).toHaveText('6');

    await stage.harness((h) => h.event('hour'));
    await expect(number(page)).toHaveText('5');
    // The mouse on the band changes nothing while they pass.
    const { at, y } = await along(page);
    await page.mouse.click(at(20), y);
    await expect(number(page)).toHaveText('5');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '5');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '6');
    await stage.harness((h) => h.event('clock'));
    await expect(date(page)).toHaveText("Sundas, 4:16 PM, 1st of Sun's Dusk, 4E 202");
    await expect(to(page), 'when they end is as it was when they began').toHaveText('10:15 PM');
    await expect(number(page)).toHaveText('5');
    expect(await faults(page)).toEqual([]);
    for (let i = 0; i < 4; i++) await stage.harness((h) => h.event('hour'));
    await expect(number(page)).toHaveText('1');
    await expect(unit(page)).toHaveText('hour left');
    await stage.harness((h) => h.event('hour'));
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual([]);
  });

  test('passing: cancel stops the hours', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'passing');
    await press(page, 'Tab');
    expect(await said(stage)).toEqual(['close']);
    expect(await isUp(stage)).toBe(false);
  });

  test('empty: with no time and no hours it is one hour of 24, with no date and no end', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'empty');
    await expect(heading(page, 'Wait how long?')).toBeVisible();
    await expect(page.locator('.date')).toHaveCount(0);
    await expect(page.locator('.then')).toHaveCount(0);
    await expect(page.locator('.jumps, .start')).toHaveCount(0);
    await expect(page.locator('.tick .hour'), 'the hours from now under the band').toHaveText(['3h', '6h', '9h', '12h', '15h', '18h', '21h']);
    await expect(page.locator('.horizon img[src*="sun"], .horizon img[src*="moons"]')).toHaveCount(0);
    await expect(page.locator('footer')).not.toContainText('Part of the day');
    await expect(number(page)).toHaveText('1');
    await expect(slider(page)).toHaveAttribute('aria-valuemax', '24');
    expect(await faults(page)).toEqual([]);
    await press(page, 'KeyD', 'KeyD', 'KeyE');
    expect(await said(stage)).toEqual(['ok|3']);
    await expect(number(page)).toHaveText('3');
    await expect(unit(page)).toHaveText('hours left');
    await expect(page.locator('.then')).toHaveCount(0);
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('stress: hours above the most and in fractions come down to it, whole, and the rebound keys count and answer', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'stress');
    const state = JSON.parse((await stage.harness((h) => h.received('show')))[0]).state;
    expect([state.hours, state.max]).toEqual([900.5, 744.6]);
    await expect(number(page)).toHaveText('744');
    await expect(slider(page)).toHaveAttribute('aria-valuemax', '744');
    await expect(slider(page)).toHaveAttribute('aria-valuenow', '744');
    await expect(to(page)).toHaveText('12:59 AM');
    await expect(when(page)).toHaveText('Night · in 31 days');
    for (const key of ['BracketLeft', 'BracketRight', 'ShiftRight', 'Backslash']) await expect(page.locator('footer').getByText(key, { exact: true })).toBeVisible();
    await expect(dayMore(page), 'at the most').toBeDisabled();
    await expect(more(page)).toBeDisabled();
    await press(page, 'KeyA', 'KeyE'); // the game's default keys are not this player's
    await expect(number(page)).toHaveText('744');
    expect(await said(stage)).toEqual([]);
    await press(page, 'BracketRight');
    await expect(number(page)).toHaveText('744');
    await press(page, 'BracketLeft', 'BracketLeft');
    await expect(number(page)).toHaveText('742');
    await expect(to(page)).toHaveText('10:59 PM');
    await expect(when(page)).toHaveText('Night · in 30 days');
    // More than a day may pass: a day fewer and more, and the band keeps the whole days counted.
    await dayFewer(page).click();
    await expect(number(page)).toHaveText('718');
    const { at, y } = await along(page);
    await page.mouse.click(at(3), y);
    await expect(number(page), 'the 29 whole days stay; the band says the hours of the last').toHaveText('699');
    await dayMore(page).click();
    await expect(number(page)).toHaveText('723');
    await press(page, 'ShiftRight');
    expect(await said(stage)).toEqual(['ok|723']);
    await press(page, 'Backslash');
    expect(await said(stage)).toEqual(['ok|723', 'close']);
  });

  test('stress: the long date is all there, and nothing is cut off or leaves the screen, choosing or passing', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'stress');
    const long = 'Middas, 12:59 AM, 28th of Evening Star (The Old Life Festival, by the reckoning of the Imperial Geographic Society), 4E 1201';
    await expect(date(page)).toHaveText(long);
    await page.waitForTimeout(900); // the plate has arrived
    expect(await faults(page)).toEqual([]);
    const words = await date(page).evaluate((el) => ({ lines: Math.round(el.getBoundingClientRect().height / parseFloat(getComputedStyle(el).lineHeight)), clipped: el.scrollHeight > el.clientHeight + 1 }));
    expect(words.lines).toBeGreaterThan(1);
    expect(words.clipped).toBe(false);
    await press(page, 'ShiftRight');
    await expect(heading(page, 'Sleeping')).toBeVisible();
    await expect(number(page)).toHaveText('744');
    await expect(unit(page)).toHaveText('hours left');
    await page.waitForTimeout(500);
    expect(await faults(page)).toEqual([]);
    await expect(number(page)).toHaveText('743', { timeout: 3000 });
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '744');
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('odd: hours left in fractions and above the most, a 24-hour clock, and markup in the time that is never run', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'odd');
    await expect(heading(page, 'Waiting')).toBeVisible();
    await expect(number(page)).toHaveText('30.5');
    await expect(unit(page)).toHaveText('hours left');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '30.5');
    await expect(from(page)).toHaveText('23:30');
    await expect(to(page)).toHaveText('06:00');
    await expect(when(page)).toHaveText('Dawn · in 2 days');
    await expect(page.locator('.tick .hour').first(), "the hours under the band on the game's clock").toHaveText('03');
    await expect(date(page)).toHaveText(`<b>Loredas</b>, 23:30<img src=x onerror="window.__ran=1">, <font color='#ff0000'>30th of Sun's Height</font>`);
    expect(await page.locator('.horizon b, .horizon font, .horizon script, .horizon img:not([src*="/shared/"])').count()).toBe(0);
    expect(await page.evaluate(() => window.__ran)).toBeUndefined();
    await page.waitForTimeout(900);
    expect(await faults(page)).toEqual([]);
    await stage.harness((h) => h.event('hour'));
    await expect(number(page)).toHaveText('29.5');
    await expect(meter(page)).toHaveAttribute('aria-valuemax', '30.5');
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('least: no hours and a most of less than one are one hour, which is all there is to say', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'least');
    await expect(number(page)).toHaveText('1');
    await expect(unit(page)).toHaveText('hour');
    await expect(slider(page)).toHaveAttribute('aria-valuemax', '1');
    await expect(fewer(page)).toBeDisabled();
    await expect(more(page)).toBeDisabled();
    await expect(date(page)).toHaveText('Tirdas, the dead of night');
    await expect(page.locator('.horizon img[src*="sun"], .horizon img[src*="moons"]'), 'no hour to read: neither sun nor moons').toHaveCount(0);
    await expect(page.locator('.then')).toHaveCount(0);
    await press(page, 'KeyD', 'KeyA', 'KeyD', 'KeyW', 'KeyS');
    await page.mouse.click(...(await page.locator('.band').boundingBox().then((box) => [box.x + box.width - 2, box.y + box.height / 2])));
    await expect(number(page)).toHaveText('1');
    expect(await faults(page)).toEqual([]);
    await press(page, 'KeyE');
    expect(await said(stage)).toEqual(['ok|1']);
    expect(stage.errors).toEqual([]);
  });

  test('closed: shown the plugin\'s {} the page draws nothing and says nothing', async ({ page }) => {
    const stage = await openStage(page, 'sleep', 'closed');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({});
    await expect(page.locator('.horizon, footer, .screen')).toHaveCount(0);
    await press(page, 'KeyD', 'KeyE', 'Tab');
    expect(await said(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });
});
