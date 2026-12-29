// The dialogue menu on its stand-in: picking a topic, the NPC's answer and skipping it, topics that come and
// are said, the ways a conversation ends, and a long list of topics.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const lastUpdate = async (stage) => JSON.parse((await stage.harness((h) => h.received('update'))).at(-1));
const press = async (page, ...keys) => {
  for (const key of keys) await page.keyboard.press(key);
};

// The game takes no answer until a moment after a line's voice is ready (750 ms): waits until the stand-in
// says it takes one. Call it once the line or the list the answer is for has been seen.
const takesAnswers = (stage) =>
  expect
    .poll(async () => (await notes(stage)).filter((note) => /^(NotifyVoiceReady|the movie takes|TopicClicked|SkipText|Cancel: SkipText)/.test(note)).at(-1), {
      timeout: 5000,
    })
    .toBe('the movie takes an answer from now');

test.describe('dialogue', () => {
  test('shows who speaks, the line and the topics', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    // Her name heads the topics, and stands over the line she says.
    await expect(page.getByRole('heading', { name: 'Hulda' })).toBeVisible();
    await expect(page.locator('.said .speaker')).toHaveText('Hulda');
    await expect(page.getByText('Come on in. Just stoked the fire. Take a seat and get the cold out.')).toBeVisible();
    for (const text of ["I'd like to rent a room. (10 gold)", 'Heard any rumors lately?', 'How long have you owned the Bannered Mare?']) {
      await expect(page.getByText(text)).toBeVisible();
    }
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toMatchObject({
      speaker: 'Hulda',
      text: 'Come on in. Just stoked the fire. Take a seat and get the cold out.',
      selected: -1,
      lists: 1,
      list: true,
      exit: true,
      closing: false,
    });
  });

  test("a topic is picked by the game's number for it; the answer can be skipped; a new topic comes and the said one is no longer new", async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await press(page, 'KeyS', 'KeyE');
    expect(await said(stage)).toEqual(['pick|3']);
    await expect(page.getByText(/The Gildergreen/)).toBeVisible();
    await expect(page.getByText('What have you got for sale?'), 'the topics are down while the NPC answers').toHaveCount(0);

    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await expect(page.getByText(/Danica, the priestess of Kynareth/)).toBeVisible();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|3', 'skip', 'skip']);

    await expect(page.getByText('Where can I find Danica?')).toBeVisible();
    const state = await lastUpdate(stage);
    expect(state.topics.map((topic) => topic.index)).toEqual([5, 4, 3, 2, 1, 0]);
    expect(state.topics.find((topic) => topic.index === 3)).toEqual({ text: 'Heard any rumors lately?', isNew: false, index: 3 });
    expect(state).toMatchObject({ text: '', lists: 2, list: true });

    // The selection is on the first topic of the new list.
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|3', 'skip', 'skip', 'pick|5']);
  });

  test('an answer said out to its end brings the topics back by itself', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await press(page, 'KeyW', 'KeyE'); // up from the first: round to the last
    expect(await said(stage)).toEqual(['pick|0']);
    await expect(page.getByText(/Longer than I care to say/)).toBeVisible();
    await expect(page.getByText('Heard any rumors lately?')).toBeVisible({ timeout: 9000 });
    expect(await said(stage)).toEqual(['pick|0']);
  });

  test('a press before the game takes answers is sent and does nothing', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|4']);
    expect(await notes(stage)).toContain('not yet: the movie takes no answer until the voice has been ready a moment');
    await expect(page.getByText('Heard any rumors lately?')).toBeVisible();
  });

  test('a topic that ends the conversation: the game closes the menu', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await expect(page.getByText("Sure thing. It's yours for a day.")).toBeVisible();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|4', 'skip', 'skip']);
    expect((await lastUpdate(stage)).closing).toBe(true);
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('1 to 9 say a topic outright, and a menu the game opens above takes the page down until it closes', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await page.keyboard.press('Digit3');
    expect(await said(stage)).toEqual(['pick|2']);
    await expect(page.getByText('Take a look.')).toBeVisible();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await stage.harness((h) => h.state())).toBe('aside');
    expect((await stage.harness((h) => h.box())).text).toBe('The Barter menu is open above the conversation.');

    await stage.harness((h) => h.answer(0));
    expect(await stage.harness((h) => h.state())).toBe('page');
    const shows = await stage.harness((h) => h.received('show'));
    expect(shows).toHaveLength(2);
    expect(JSON.parse(shows[1]).state).toMatchObject({ speaker: 'Hulda', text: '', list: true, lists: 2 });
    await expect(page.getByText('What have you got for sale?')).toBeVisible();
  });

  test('cancel, Escape and B all ask the game to end the conversation; the host never ends it', async ({ page }) => {
    for (const leave of [(p) => p.keyboard.press('Tab'), (p) => p.keyboard.press('Escape'), (p, stage) => stage.harness((h) => h.input.tap('east'))]) {
      const stage = await openStage(page, 'dialogue', 'typical');
      expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1']);
      await leave(page, stage);
      expect(await said(stage)).toEqual(['cancel']);
      expect((await lastUpdate(stage)).closing).toBe(true);
      await expect.poll(() => isUp(stage)).toBe(false);
      expect((await notes(stage)).filter((note) => note.includes('in the host'))).toEqual([]);
    }
  });

  test('the pad: the d-pad and the stick move, A says the topic', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await stage.harness((h) => {
      h.input.tap('dpadDown');
      h.input.tap('stickDown');
      h.input.tap('dpadDown');
      h.input.tap('dpadUp');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['pick|2']);
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await press(page, 'F2', 'ArrowDown', 'Enter');
    expect(await said(stage)).toEqual(['pick|3']);
    await expect(page.getByText(/The Gildergreen/)).toBeVisible();
    await press(page, 'Backspace');
    expect(await said(stage)).toEqual(['pick|3', 'cancel']);
  });

  test('a conversation the NPC began: the greeting first, cancel skips it, and there is no way out', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'speechChecks');
    await expect(page.getByText('Hold there.')).toBeVisible();
    await expect(page.getByText('This is obviously a shakedown. (Persuade)')).toHaveCount(0);
    await expect(page.getByText('Skip')).toBeVisible();

    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await expect(page.getByText("Before I let you into Riften, you need to pay the visitor's tax.")).toBeVisible();
    await takesAnswers(stage);
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['skip', 'cancel']);

    await expect(page.getByText('This is obviously a shakedown. (Persuade)')).toBeVisible();
    await expect(page.getByText('Leave')).toHaveCount(0);
    expect(await lastUpdate(stage)).toMatchObject({ list: true, exit: false, lists: 1 });

    await page.keyboard.press('Tab');
    expect(await isUp(stage), 'with no way out, cancel does nothing').toBe(true);
    expect((await lastUpdate(stage)).closing).toBe(false);

    await takesAnswers(stage);
    await press(page, 'KeyS', 'KeyS', 'KeyE');
    expect(await said(stage)).toEqual(['skip', 'cancel', 'cancel', 'pick|2']);
    await expect(page.getByText(/I was only following orders/)).toBeVisible();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('a follower: sixteen topics, the last ones reached by scrolling, a topic that opens training', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'follower');
    const last = page.getByText('What do you know about Bleak Falls Barrow?');
    await expect(last).not.toBeInViewport();
    for (let i = 0; i < 15; i += 1) await page.keyboard.press('KeyS');
    await expect(last).toBeInViewport();
    await expect(page.getByText('Follow me. I need your help.')).not.toBeInViewport();
    await page.keyboard.press('KeyS'); // round to the first
    await expect(page.getByText('Follow me. I need your help.')).toBeInViewport();

    await takesAnswers(stage);
    await page.keyboard.press('Digit6');
    expect(await said(stage)).toEqual(['pick|5']);
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect((await stage.harness((h) => h.box())).text).toBe('The Training menu is open above the conversation.');
  });

  test('the selection starts on the topic the game has selected', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'stress');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state.selected).toBe(986);
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|986']);
  });

  test('stress: 64 topics, the selection stays in view on the way down, and the list goes round', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'stress');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state.topics).toHaveLength(64);
    for (let i = 0; i < 40; i += 1) await page.keyboard.press('KeyS');
    await expect(page.getByText('Tell me about the lockbox. (43)')).toBeInViewport();
    await expect(page.getByText('Tell me about the Elder Scroll. (3)')).not.toBeInViewport();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|706']);
  });

  test('stress: up from the top goes round to the last topic, which is in view', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'stress');
    await press(page, 'KeyW', 'KeyW', 'KeyW');
    await expect(page.getByText('Enough. I am leaving.')).toBeInViewport();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|559']);
  });

  test('stress on the pad: thirty steps down, and a held direction runs on', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'stress');
    await stage.harness((h) => {
      for (let i = 0; i < 30; i += 1) h.input.tap('dpadDown');
    });
    await expect(page.getByText('Tell me about the ice. (33)')).toBeInViewport();
    await stage.harness((h) => h.input.press('stickDown'));
    await page.waitForTimeout(800);
    await stage.harness((h) => h.input.release('stickDown'));
    await takesAnswers(stage);
    await stage.harness((h) => h.input.tap('south'));
    const picked = Number((await said(stage))[0].split('|')[1]);
    expect((1000 - picked) / 7, 'the row picked').toBeGreaterThan(34);
  });

  test('stress: PageDown moves a window of topics, to the end and no further', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'stress');
    // The topics are not all one height: a press goes to the last topic a window away that still shows whole.
    const selected = () => page.locator('.topic').evaluateAll((rows) => rows.findIndex((row) => row.classList.contains('selected')));
    const start = await selected();
    await page.keyboard.press('PageDown');
    expect((await selected()) - start, 'a window is more than one topic and fewer than the list').toBeGreaterThan(2);
    expect((await selected()) - start).toBeLessThan(14);
    await expect(page.locator('.topic.selected')).toBeInViewport({ ratio: 0.95 });
    for (let i = 0; i < 5; i += 1) await page.keyboard.press('PageDown');
    await expect(page.getByText('Tell me about the Elder Scroll. (3)')).not.toBeInViewport();
    for (let i = 0; i < 10; i += 1) await page.keyboard.press('PageUp');
    await expect(page.getByText('Tell me about the Elder Scroll. (3)')).toBeInViewport();
    for (let i = 0; i < 40; i += 1) await page.keyboard.press('PageDown');
    await expect(page.getByText('Enough. I am leaving.')).toBeInViewport();
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['pick|559']);
  });

  test('game event: a new topic comes up while the list is open', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await stage.harness((h) => h.event('topic'));
    await expect(page.getByText('A courier said you were holding a letter for me.')).toBeVisible();
    const state = await lastUpdate(stage);
    expect(state.lists).toBe(2);
    expect(state.topics[0]).toEqual({ text: 'A courier said you were holding a letter for me.', isNew: true, index: 6 });
  });

  test('game event: the game ends the conversation', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await stage.harness((h) => h.event('ends'));
    expect((await lastUpdate(stage)).closing).toBe(true);
    await expect.poll(() => isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual([]);
  });

  test('empty: nobody has spoken; accept asks to skip, cancel to leave', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'empty');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({
      speaker: '',
      text: '',
      topics: [],
      selected: -1,
      lists: 0,
      list: false,
      exit: true,
      closing: false,
    });
    await expect(page.getByText('Leave')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['skip', 'cancel']);
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('the mouse: the pointer selects a topic, a click says it, and a click anywhere cuts the answer short', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    const sale = page.locator('.topic', { hasText: 'What have you got for sale?' });
    await sale.hover();
    await page.mouse.move(1500, 452);
    await expect(sale).toHaveClass(/selected/);
    await page.locator('.topic', { hasText: 'Heard any rumors lately?' }).click();
    expect(await said(stage)).toEqual(['pick|3']);
    await expect(page.getByText(/The Gildergreen/)).toBeVisible();

    await takesAnswers(stage);
    await page.mouse.click(400, 300);
    expect(await said(stage)).toEqual(['pick|3', 'skip']);
    await expect(page.getByText(/Danica, the priestess of Kynareth/)).toBeVisible();
    // On the line itself too.
    await takesAnswers(stage);
    await page.locator('.said').click();
    expect(await said(stage)).toEqual(['pick|3', 'skip', 'skip']);
  });

  test('the hints at the foot are the mouse\'s way too: Say, Skip and Leave', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await page.keyboard.press('KeyS');
    await page.getByRole('button', { name: /Say$/ }).click();
    expect(await said(stage)).toEqual(['pick|3']);
    await expect(page.getByText(/The Gildergreen/)).toBeVisible();
    await takesAnswers(stage);
    await page.getByRole('button', { name: /Skip$/ }).click();
    expect(await said(stage)).toEqual(['pick|3', 'skip']);
    await page.getByRole('button', { name: /Leave$/ }).click();
    expect(await said(stage)).toEqual(['pick|3', 'skip', 'cancel']);
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('a topic that ends in a speech check or a price has its painted mark, and one that was said is quieter', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'speechChecks');
    await expect(page.locator('.topic').first()).toBeVisible({ timeout: 9000 });
    for (const [text, art] of [
      ['(Persuade)', 'persuade'],
      ['(Intimidate)', 'intimidate'],
      ['(Bribe)', 'bribe'],
    ]) {
      await expect(page.locator('.topic', { hasText: text }).locator('img')).toHaveAttribute('src', new RegExp(`/${art}\\.png$`));
    }
    await expect(page.locator('.topic', { hasText: "What's the tax for?" }).locator('img')).toHaveCount(0);
    await expect(page.locator('.topic', { hasText: "What's the tax for?" }).locator('.pip')).toHaveCount(1);
    // Four topics fit: a mark's glow under the last does not make a list that scrolls.
    await expect(page.locator('.pick .thumb')).toHaveCount(0);
    expect(await said(stage)).toEqual([]);

    await openStage(page, 'dialogue', 'typical');
    await expect(page.locator('.topic', { hasText: '(10 gold)' }).locator('img')).toHaveAttribute('src', /\/gold\.png$/);
    await expect(page.locator('.topic', { hasText: 'How long have you owned the Bannered Mare?' })).toHaveClass(/old/);
    await expect(page.locator('.topic', { hasText: 'Heard any rumors lately?' })).not.toHaveClass(/old/);
  });

  test('1 to 9 are shown beside the first nine topics, and not to the pad', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'follower');
    await expect(page.locator('.topic .number').nth(0)).toHaveText('1');
    await expect(page.locator('.topic .number').nth(8)).toHaveText('9');
    await expect(page.locator('.topic .number').nth(9)).toHaveText('');
    await expect(page.locator('.topic .number').nth(0)).toBeVisible();
    await stage.harness((h) => h.input.tap('dpadDown'));
    await expect(page.locator('.topic .number').nth(0)).toBeHidden();
  });

  test('the light is on the selected topic, and the bar beside a long list moves with it', async ({ page }) => {
    await openStage(page, 'dialogue', 'follower');
    const over = async () => {
      const [light, row] = await page.evaluate(() => [document.querySelector('.light'), document.querySelector('.topic.selected')].map((part) => part.getBoundingClientRect().toJSON()));
      return Math.abs(light.y - row.y) + Math.abs(light.height - row.height);
    };
    await expect.poll(over).toBeLessThan(2);
    const thumb = () => page.locator('.pick .thumb').evaluate((part) => part.getBoundingClientRect().y);
    const before = await thumb();
    for (let i = 0; i < 12; i += 1) await page.keyboard.press('KeyS');
    await expect.poll(over).toBeLessThan(2);
    expect(await thumb()).toBeGreaterThan(before);

    // A short list has no bar.
    await openStage(page, 'dialogue', 'typical');
    await expect(page.locator('.topic').first()).toBeVisible();
    await expect(page.locator('.pick .thumb')).toHaveCount(0);
  });

  test('a long line has a window of its own: up, down, PageDown and the wheel read it while the topics are down', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'longLine');
    const top = () => page.locator('.saying .box').evaluate((box) => Math.round(box.scrollTop));
    await expect(page.getByText(/When the top level was built/)).toBeVisible();
    await expect(page.locator('.topic')).toHaveCount(0);
    await page.evaluate(() => document.fonts.ready);
    // At most four lines and a little: 145 units of what is in the menu, at the UI scale the stand-in sends (.8).
    const window = await page.locator('.saying').boundingBox();
    expect(window.height).toBeLessThan((page.viewportSize().height / 1080) * 0.8 * 150);

    expect(await top()).toBe(0);
    await page.keyboard.press('KeyS');
    const once = await top();
    expect(once).toBeGreaterThan(0);
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect(await top()).toBeGreaterThan(once);
    await page.keyboard.press('KeyW');
    await page.keyboard.press('KeyW');
    expect(await top()).toBe(0);
    await page.keyboard.press('PageDown');
    expect(await top()).toBeGreaterThan(once);
    await page.keyboard.press('PageUp');
    expect(await top()).toBe(0);
    await page.locator('.saying').hover();
    await page.mouse.wheel(0, 120);
    await expect.poll(top).toBeGreaterThan(0);
    expect(await said(stage), 'reading sends nothing').toEqual([]);

    // The next line starts at its top.
    await takesAnswers(stage);
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Well? Will you fetch it?')).toBeVisible();
    expect(await said(stage)).toEqual(['skip']);
  });

  test('stress: the topics and the line stay on the screen and clear of one another, at three sizes', async ({ page }) => {
    for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }]) {
      await page.setViewportSize(size);
      await openStage(page, 'dialogue', 'stress');
      await expect(page.locator('.topic').first()).toBeVisible();
      await page.evaluate(() => document.fonts.ready);
      await page.waitForTimeout(450); // the plate has risen
      const [plate, line, hints] = await page.evaluate(() => ['.plate', '.said', '.foot'].map((part) => document.querySelector(part).getBoundingClientRect().toJSON()));
      expect(plate.y).toBeGreaterThanOrEqual(0);
      expect(plate.x + plate.width).toBeLessThanOrEqual(size.width);
      expect(plate.x, 'the plate is at the right of the middle').toBeGreaterThan(size.width / 2);
      expect(plate.y + plate.height, 'the plate ends above the line').toBeLessThanOrEqual(line.y + 1);
      expect(line.x).toBeGreaterThanOrEqual(0);
      expect(line.x + line.width).toBeLessThanOrEqual(size.width);
      expect(line.y + line.height, 'the line ends above the hints').toBeLessThanOrEqual(hints.y + hints.height);
      expect(line.y + line.height).toBeLessThanOrEqual(size.height);
      // No topic runs out of the plate to the side.
      const wide = await page.locator('.topic .words').evaluateAll((all) => all.filter((words) => words.scrollWidth > words.clientWidth + 1).length);
      expect(wide).toBe(0);
    }
  });

  test('stress: markup and tokens are drawn as the game wrote them, never run', async ({ page }) => {
    await openStage(page, 'dialogue', 'stress');
    await expect(page.locator('.topic', { hasText: "<font color='#C0392B'>(Intimidate)</font>" })).toHaveCount(1);
    await expect(page.locator('.said .words')).toContainText("<font color='#8B0000'>");
    await expect(page.locator('.said .speaker')).toContainText('<Alias=Title>');
    await expect(page.locator('.menu font')).toHaveCount(0);
    // A mark that is not at the end of the topic is only text.
    await expect(page.locator('.topic', { hasText: "<font color='#C0392B'>(Intimidate)</font>" }).locator('img')).toHaveCount(0);
  });

  test('the page goes when the game ends the conversation, and takes no more keys', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await stage.harness((h) => h.event('ends'));
    await page.keyboard.press('KeyE');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual([]);
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('the conversation starts over when the menu opens again, with the topics said still said', async ({ page }) => {
    const stage = await openStage(page, 'dialogue', 'typical');
    await takesAnswers(stage);
    await press(page, 'KeyS', 'KeyE', 'Tab');
    await expect.poll(() => isUp(stage)).toBe(false);
    await page.keyboard.press('F4');
    await expect(page.getByText('Come on in. Just stoked the fire. Take a seat and get the cold out.')).toBeVisible();
    const state = JSON.parse((await stage.harness((h) => h.received('show'))).at(-1)).state;
    expect(state.topics.find((topic) => topic.index === 3).isNew).toBe(false);
    expect(state.topics[0].text, 'the topic the answer brought is there').toBe('Where can I find Danica?');
  });
});

// The UI scale (--ls-scale, which Core sends with the theme): the plate of topics, the line and the bar stand
// where they do and are as large, in full units of a 1080-line screen at any scale; the topics, the words and
// the icons are drawn at the scale.
test('dialogue: the plate and the line keep their place and size at any UI scale, and the words follow the scale', async ({ page }) => {
  for (const scale of [1, 0.8]) {
    await openStage(page, 'dialogue', 'typical', { scale });
    await expect(page.locator('.topic').first()).toBeVisible();
    await page.waitForTimeout(450); // the plate has risen
    const { width, height } = page.viewportSize();
    const full = height / 1080;
    const box = (selector) => page.locator(selector).first().evaluate((element) => element.getBoundingClientRect().toJSON());
    const [plate, line, foot, glyph] = await Promise.all(['.plate', '.said', '.foot', '.topic .glyph'].map(box));
    const near = (actual, expected, what) => expect(Math.abs(actual - expected), what).toBeLessThanOrEqual(1);
    near(plate.x, width / 2 + 230 * full, 'the plate\'s left edge');
    near(plate.width, Math.min(640 * full, width / 2 - 294 * full), 'the plate\'s width');
    near(line.width, 1180 * full, 'the line\'s width');
    near(line.y + line.height, height - 98 * full, 'the line\'s foot');
    near(foot.x, 96 * full, 'the bar\'s left end');
    near(glyph.width, 40 * full * scale, 'a topic\'s mark');
  }
});

test('dialogue: cinematic letterbox bars lift the hints, spoken line and topic plate clear of both bars without overlap', async ({ page }) => {
  for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 2560, height: 1440 }, { width: 3440, height: 1440 }]) {
    await page.setViewportSize(size);
    for (const [event, frac] of [['letterbox12', 0.12], ['letterbox18', 0.18]]) {
      for (const scale of [0.8, 1]) {
        const stage = await openStage(page, 'dialogue', 'stress', { scale });
        await expect(page.locator('.topic').first()).toBeVisible();
        await stage.harness((h, ev) => h.event(ev), event);
        await page.evaluate(() => document.fonts.ready);
        await page.waitForTimeout(450);

        const barPx = size.height * frac;
        const [plate, line, foot] = await page.evaluate(() =>
          ['.plate', '.said', '.foot'].map((part) => document.querySelector(part).getBoundingClientRect().toJSON()),
        );
        expect(plate.y, `${size.width}x${size.height} scale=${scale} bar=${frac}: plate clears top bar`).toBeGreaterThanOrEqual(barPx - 1);
        expect(plate.y + plate.height, `${size.width}x${size.height} scale=${scale} bar=${frac}: plate ends above line`).toBeLessThanOrEqual(line.y + 1);
        expect(line.y + line.height, `${size.width}x${size.height} scale=${scale} bar=${frac}: line ends above hints`).toBeLessThanOrEqual(foot.y + 1);
        expect(foot.y + foot.height, `${size.width}x${size.height} scale=${scale} bar=${frac}: hints clear bottom bar`).toBeLessThanOrEqual(size.height - barPx + 1);
      }
    }
  }
});
