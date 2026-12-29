// The message box on its stand-in: one button to many, the button that backing out presses, the serial each
// press carries, and messages that come one after another.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));

// The text's own box: how far down it is, and how much of it is still to come.
const textTop = (page) => page.locator('.text .box').evaluate((box) => Math.round(box.scrollTop));
const textLeft = (page) => page.locator('.text .box').evaluate((box) => Math.round(box.scrollHeight - box.clientHeight - box.scrollTop));
// Reads a long text to its end.
async function readOn(page) {
  // A font that comes late makes the text longer again.
  await page.evaluate(() => document.fonts.ready);
  for (let i = 0; i < 12; i += 1) await page.keyboard.press('PageDown');
  expect(await textLeft(page)).toBeLessThanOrEqual(1);
}
const chosen = (page) => page.locator('.dialog .button.selected');

test.describe('message', () => {
  test('shows the text and the buttons, and is told all the game says of the message', async ({ page }) => {
    const stage = await openStage(page, 'message', 'typical');
    await expect(page.getByText('Accept the blessing of the Warrior Stone?')).toBeVisible();
    await expect(page.getByRole('button', { name: 'Yes' })).toBeVisible();
    await expect(page.getByRole('button', { name: 'No', exact: true })).toBeVisible();
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({
      text: 'The Warrior Stone\n\nThose under the sign of The Warrior will learn all combat skills 20% faster.\n\nAccept the blessing of the Warrior Stone?',
      cancel: 1,
      cancellable: true,
      html: false,
      vertical: false,
      kind: 0,
      buttons: ['Yes', 'No'],
      serial: 1,
    });
  });

  test('accept presses the first button, and the game closes the box', async ({ page }) => {
    const stage = await openStage(page, 'message', 'typical');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|0']);
    expect(await isUp(stage)).toBe(false);
  });

  test('the selection moves with all four directions and goes round', async ({ page }) => {
    for (const [keys, button] of [
      [['KeyD'], 1],
      [['KeyS'], 1],
      [['KeyA'], 1],
      [['KeyW'], 1],
      [['KeyD', 'KeyD'], 0],
      [['KeyD', 'KeyA'], 0],
    ]) {
      const stage = await openStage(page, 'message', 'typical');
      for (const key of keys) await page.keyboard.press(key);
      await page.keyboard.press('KeyE');
      expect(await said(stage), keys.join(' ')).toEqual([`press|1|${button}`]);
    }
  });

  test('cancel and Escape press the button that backs out; the host does not end the menu', async ({ page }) => {
    for (const key of ['Tab', 'Escape']) {
      const stage = await openStage(page, 'message', 'typical');
      expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1']);
      await page.keyboard.press(key);
      expect(await said(stage), key).toEqual(['press|1|1']);
      expect((await notes(stage)).filter((note) => note.includes('in the host'))).toEqual([]);
      expect(await notes(stage)).toContain('buttonPress 1: "No"');
    }
  });

  test('a message with no button that backs out: cancel, Escape and B press nothing', async ({ page }) => {
    const stage = await openStage(page, 'message', 'one');
    await expect(page.getByText('You cannot fast travel when enemies are nearby.')).toBeVisible();
    await page.keyboard.press('Tab');
    await page.keyboard.press('Escape');
    await stage.harness((h) => h.input.tap('east'));
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|0']);
    expect(await isUp(stage)).toBe(false);
  });

  test('the pad: the d-pad moves, A presses, B backs out', async ({ page }) => {
    let stage = await openStage(page, 'message', 'typical');
    await stage.harness((h) => {
      h.input.tap('dpadRight');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['press|1|1']);

    stage = await openStage(page, 'message', 'typical');
    await stage.harness((h) => h.input.tap('east'));
    expect(await said(stage)).toEqual(['press|1|1']);

    stage = await openStage(page, 'message', 'many');
    await stage.harness((h) => {
      h.input.tap('dpadDown');
      h.input.tap('stickDown');
      h.input.tap('dpadUp');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['press|1|1']);
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'message', 'many');
    await page.keyboard.press('F2');
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('Enter');
    expect(await said(stage)).toEqual(['press|1|2']);
  });

  test('a letter presses the one button that starts with it, unless the key is a menu key', async ({ page }) => {
    let stage = await openStage(page, 'message', 'typical');
    await page.keyboard.press('KeyN');
    expect(await said(stage)).toEqual(['press|1|1']);

    // Honeyside and Hjerim both start with H. Never mind starts with N alone.
    stage = await openStage(page, 'message', 'many');
    await page.keyboard.press('KeyH');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.press('KeyN');
    expect(await said(stage)).toEqual(['press|1|6']);

    // E is accept, whatever starts with it.
    stage = await openStage(page, 'message', 'long');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|1']);
  });

  test('many buttons: down to the last, and the game names the one that backs out', async ({ page }) => {
    let stage = await openStage(page, 'message', 'many');
    for (let i = 0; i < 6; i += 1) await page.keyboard.press('KeyS');
    await expect(page.getByRole('button', { name: 'Never mind', exact: true })).toBeInViewport();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|6']);

    stage = await openStage(page, 'message', 'many');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['press|1|6']);
  });

  test('a button leads to another message: it comes as an update with a new serial', async ({ page }) => {
    const stage = await openStage(page, 'message', 'two');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    await expect(page.getByText('The Scroll will blind you for a time. Are you sure?')).toBeVisible();
    expect(await isUp(stage)).toBe(true);
    expect(JSON.parse((await stage.harness((h) => h.received('update'))).at(-1))).toEqual({
      text: 'The Scroll will blind you for a time. Are you sure?',
      cancel: 1,
      cancellable: true,
      html: false,
      vertical: false,
      kind: 0,
      buttons: ['Yes', 'No'],
      serial: 3,
    });
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|1', 'press|3|0']);
    expect(await isUp(stage)).toBe(false);
  });

  test('the game names the first button as the one that backs out', async ({ page }) => {
    const stage = await openStage(page, 'message', 'two');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['press|1|0']);
    expect(await isUp(stage)).toBe(false);
  });

  test('two messages waiting: the one under shows when the first is answered', async ({ page }) => {
    const stage = await openStage(page, 'message', 'queued');
    await expect(page.getByText(/released from Dragonsreach Dungeon/)).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(page.getByText('Your horse has been stabled at the Whiterun Stables.')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|0', 'press|3|0']);
    expect(await isUp(stage)).toBe(false);
  });

  test('game event: another message comes above, and the first shows again after it', async ({ page }) => {
    const stage = await openStage(page, 'message', 'typical');
    await page.keyboard.press('KeyD');
    await stage.harness((h) => h.event('another'));
    await expect(page.getByText('You are carrying too much to be able to run.')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await said(stage), 'the selection starts over with each message').toEqual(['press|2|0']);
    await expect(page.getByText('Accept the blessing of the Warrior Stone?')).toBeVisible();
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|2|0', 'press|4|1']);
    expect(await isUp(stage)).toBe(false);
  });

  test("game event: a message the page does not draw is the game's own", async ({ page }) => {
    const stage = await openStage(page, 'message', 'typical');
    await stage.harness((h) => h.event('html'));
    expect(await isUp(stage)).toBe(false);
    expect(await notes(stage)).toContain("the next message is the game's own: the page goes and the game's box comes into view");
  });

  test('the serial moves on each time the box comes up', async ({ page }) => {
    const stage = await openStage(page, 'message', 'typical');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('F4');
    await expect(page.getByText('Accept the blessing of the Warrior Stone?')).toBeVisible();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|0', 'press|3|0']);
  });

  test('empty: a button with no text above it', async ({ page }) => {
    const stage = await openStage(page, 'message', 'empty');
    await expect(page.getByRole('button', { name: 'OK' })).toBeVisible();
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toMatchObject({ text: '', cancel: -1, buttons: ['OK'] });
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|0']);
  });

  test('stress: twelve buttons, down to the last and round to the first', async ({ page }) => {
    // Down reads the text on before it moves between the buttons, so the text is read to its end first.
    let stage = await openStage(page, 'message', 'stress');
    await expect(page.getByRole('button', { name: /^Breezehome, in the Plains District/ })).toBeVisible();
    await readOn(page);
    for (let i = 0; i < 11; i += 1) await page.keyboard.press('KeyS');
    await expect(page.locator('.rows .button').nth(11)).toBeInViewport();
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['press|1|11']);

    stage = await openStage(page, 'message', 'stress');
    await readOn(page);
    await stage.harness((h) => {
      for (let i = 0; i < 12; i += 1) h.input.tap('dpadDown');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['press|1|0']);

    // No button backs out, and the game names none.
    stage = await openStage(page, 'message', 'stress');
    await page.keyboard.press('Tab');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(true);
  });

  test('a short first line set apart is the heading, and the rest is the text', async ({ page }) => {
    await openStage(page, 'message', 'typical');
    await expect(page.getByRole('heading', { name: 'The Warrior Stone' })).toBeVisible();
    await expect(page.locator('.words')).toHaveText(/^Those under the sign of The Warrior/);

    // One line alone is the text, not a heading.
    await openStage(page, 'message', 'queued');
    await expect(page.getByRole('heading')).toHaveCount(0);
    await expect(page.locator('.words')).toHaveText('You have been released from Dragonsreach Dungeon. Your stolen goods have been confiscated.');
  });

  test('stress: down reads on before it moves, and up goes back up the text from the first button', async ({ page }) => {
    const stage = await openStage(page, 'message', 'stress');
    const buttons = page.locator('.rows .button');
    await expect(buttons.first()).toHaveClass(/selected/);
    expect(await textTop(page)).toBe(0);

    await page.keyboard.press('KeyS');
    const once = await textTop(page);
    expect(once).toBeGreaterThan(0);
    await expect(buttons.first()).toHaveClass(/selected/);

    await page.keyboard.press('KeyW');
    expect(await textTop(page)).toBe(0);
    await expect(buttons.first()).toHaveClass(/selected/);

    // At the top of the text, up goes round to the last button, which comes into view.
    await page.keyboard.press('KeyW');
    await expect(buttons.last()).toHaveClass(/selected/);
    await expect(buttons.last()).toBeInViewport();

    // The pad reads on as the keys do.
    await stage.harness((h) => h.input.tap('dpadDown'));
    expect(Math.abs((await textTop(page)) - once)).toBeLessThanOrEqual(1);
    await expect(buttons.last()).toHaveClass(/selected/);
  });

  test('stress: PageDown, PageUp and the wheel move the text alone, and left and right the buttons alone', async ({ page }) => {
    await openStage(page, 'message', 'stress');
    const buttons = page.locator('.rows .button');
    await page.keyboard.press('PageDown');
    expect(await textTop(page)).toBeGreaterThan(0);
    await page.keyboard.press('PageUp');
    expect(await textTop(page)).toBe(0);

    await page.locator('.words').hover();
    await page.mouse.wheel(0, 120);
    await expect.poll(() => textTop(page)).toBeGreaterThan(0);
    const wheeled = await textTop(page);
    await expect(buttons.first()).toHaveClass(/selected/);

    await page.keyboard.press('KeyD');
    await expect(buttons.nth(1)).toHaveClass(/selected/);
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyA');
    await expect(buttons.last()).toHaveClass(/selected/);
    expect(await textTop(page)).toBe(wheeled);
  });

  test('stress: the plate and every chosen button stay on the screen, and a label is read whole', async ({ page }) => {
    for (const size of [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }]) {
      await page.setViewportSize(size);
      await openStage(page, 'message', 'stress');
      const plate = await page.locator('.dialog').boundingBox();
      expect(plate.y).toBeGreaterThanOrEqual(0);
      expect(plate.y + plate.height).toBeLessThanOrEqual(size.height);
      expect(plate.x).toBeGreaterThanOrEqual(0);
      expect(plate.x + plate.width).toBeLessThanOrEqual(size.width);

      for (let i = 0; i < 12; i += 1) {
        await expect(page.locator('.rows .button').nth(i)).toHaveClass(/selected/);
        await expect
          .poll(async () => {
            const list = await page.locator('.rows').boundingBox();
            const box = await chosen(page).boundingBox();
            return box.y >= list.y - 1 && box.y + box.height <= list.y + list.height + 1;
          })
          .toBe(true);
        // No label runs out of its button to the side.
        expect(await chosen(page).locator('.label').evaluate((label) => label.scrollWidth > label.clientWidth + 1)).toBe(false);
        await page.keyboard.press('KeyD');
      }
    }
  });

  test('stress: markup and tokens are drawn as the game wrote them, never run', async ({ page }) => {
    await openStage(page, 'message', 'stress');
    await expect(page.locator('.words')).toContainText("<font color='#C0392B' size='24'>$LodestarStressTitle</font>");
    await expect(page.locator('.dialog font')).toHaveCount(0);
  });

  test('more than three buttons stand under one another, three or fewer beside one another', async ({ page }) => {
    await openStage(page, 'message', 'many');
    await expect(page.locator('.rows .button')).toHaveCount(7);
    await expect(page.locator('.side')).toHaveCount(0);

    await openStage(page, 'message', 'typical');
    await expect(page.locator('.side .button')).toHaveCount(2);
    // Both measured at once: the plate is still rising.
    const [yes, no] = await page.locator('.side .button').evaluateAll((buttons) => buttons.map((button) => button.getBoundingClientRect().toJSON()));
    expect(Math.abs(yes.y - no.y)).toBeLessThan(2);
    expect(no.x).toBeGreaterThan(yes.x + yes.width - 1);
  });

  test('stress: the message that comes next has five buttons, and Cancel backs out of it', async ({ page }) => {
    const stage = await openStage(page, 'message', 'stress');
    await stage.harness((h) => h.event('another'));
    await expect(page.getByRole('button', { name: 'Yes to all' })).toBeVisible();
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['press|2|2']);
  });
});
