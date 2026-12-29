// The character menu's Sculpt mode on its stand-in: the window left for skee's picture of the head, the mouse
// in it (strokes, the camera), the tools, the meshes, the history, Clear and Import
// (docs/contracts/racemenu.md, `sculpt` and "menu: sculpt").
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// What the page sent since it came, without the pointer's hovering or where the window is: the page tells the window's
// place again whenever it settles or moves (watched each frame for 0.9 s after opening), which on a busy machine can
// fall inside any test's messages. The first test reads the window's place from said() itself.
const told = async (stage) => (await said(stage)).filter((text) => !text.startsWith('hover|') && !text.startsWith('view|'));
const since = async (stage, from) => (await told(stage)).slice(from);
// Places to two places: the mouse lands on whole pixels, the window on fractions of them.
const rough = (texts) => texts.map((text) => text.replace(/\d\.\d+/g, (n) => (+n).toFixed(2)));

async function openSculpt(page, scenario = 'typical') {
  const stage = await openStage(page, 'racemenu', scenario);
  await page.locator('.topnav .group', { hasText: /Workshop/i }).click();
  await page.getByRole('tab', { name: 'Sculpt' }).click();
  await expect(page.locator('.tile.on')).toHaveCount(1);
  const glass = await page.locator('.glass').boundingBox();
  return { stage, glass, at: (x, y) => [glass.x + glass.width * x, glass.y + glass.height * y] };
}

test.describe('racemenu sculpt', () => {
  test('coming, it makes the editor and leaves a square window for the head, and says where', async ({ page }) => {
    const { stage, glass } = await openSculpt(page);
    const sent = await said(stage);
    expect(sent).toContain('sculpt|1');
    const view = sent.filter((text) => text.startsWith('view|')).at(-1).split('|').slice(1).map(Number);
    expect(view[2]).toBe(view[3]);
    expect(view[2]).toBeGreaterThan(500);
    expect(Math.abs(view[0] - glass.x)).toBeLessThanOrEqual(1);
    expect(Math.abs(view[1] - glass.y)).toBeLessThanOrEqual(1);
    await expect(page.locator('.tile .word')).toHaveText(['Inflate', 'Deflate', 'Smooth', 'Move', 'Mask', 'Unmask']);
    await expect(page.locator('.tile.on .word')).toHaveText('Inflate');
    await expect(page.locator('.groove .name')).toHaveText(['Radius', 'Strength', 'Falloff']);
    await expect(page.getByText('Nothing sculpted yet')).toBeVisible();
    await expect(page.getByText('this history is lost')).toBeVisible();
  });

  test('a stroke is begin, moves and end; one that misses the head sends nothing more', async ({ page }) => {
    const { stage, at } = await openSculpt(page);
    const from = (await told(stage)).length;
    await page.mouse.move(...at(0.5, 0.45));
    await page.mouse.down();
    await page.mouse.move(...at(0.55, 0.48), { steps: 4 });
    await page.mouse.up();
    const stroke = rough(await since(stage, from));
    expect(stroke[0]).toBe('paint|begin|0.50|0.45');
    expect(stroke.at(-1)).toBe('paint|end');
    expect(stroke.slice(1, -1).every((text) => /^paint\|move\|[\d.]+\|[\d.]+$/.test(text))).toBe(true);
    await expect(page.locator('.step.now .what')).toContainText('Inflate');

    const before = (await told(stage)).length;
    await page.mouse.move(...at(0.02, 0.02));
    await page.mouse.down();
    await page.mouse.move(...at(0.06, 0.04), { steps: 3 });
    await page.mouse.up();
    expect(rough(await since(stage, before))).toEqual(['paint|begin|0.02|0.02']);
  });

  test('the right button turns the camera, with Shift moves it, and the wheel brings it nearer', async ({ page }) => {
    const { stage, at } = await openSculpt(page);
    const from = (await told(stage)).length;
    await page.mouse.move(...at(0.5, 0.5));
    await page.mouse.down({ button: 'right' });
    await page.mouse.move(...at(0.6, 0.5));
    await page.mouse.up({ button: 'right' });
    await page.keyboard.down('Shift');
    await page.mouse.down({ button: 'right' });
    await page.mouse.move(...at(0.6, 0.6));
    await page.mouse.up({ button: 'right' });
    await page.keyboard.up('Shift');
    await page.mouse.wheel(0, -120);
    await expect.poll(async () => rough(await since(stage, from))).toEqual(['orbit|begin|0.50|0.50', 'orbit|move|0.60|0.50', 'orbit|end', 'pan|begin|0.60|0.50', 'pan|move|0.60|0.60', 'pan|end', 'distance|-1']);
  });

  test('the history: Ctrl+Z undoes, Ctrl+Y redoes, and a click goes back to the head as it was', async ({ page }) => {
    const { stage, at } = await openSculpt(page);
    for (const y of [0.4, 0.5]) {
      await page.mouse.move(...at(0.5, y));
      await page.mouse.down();
      await page.mouse.move(...at(0.53, y + 0.02), { steps: 2 });
      await page.mouse.up();
    }
    await expect(page.locator('.step:not(.start)')).toHaveCount(2);
    const from = (await told(stage)).length;
    await page.keyboard.press('Control+z');
    await expect(page.locator('.step.undone')).toHaveCount(1);
    await page.keyboard.press('Control+y');
    await expect(page.locator('.step.undone')).toHaveCount(0);
    await page.getByText('As the head was').click();
    await expect(page.locator('.step.undone')).toHaveCount(2);
    expect(await since(stage, from)).toEqual(['undo', 'redo', 'history|-1']);
  });

  test('the keys go through the tools: a brush, a groove, the mirror', async ({ page }) => {
    const { stage } = await openSculpt(page);
    const from = (await told(stage)).length;
    await page.keyboard.press('KeyD');
    await expect(page.locator('.tile.on .word')).toHaveText('Deflate');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyS');
    await page.keyboard.press('KeyE');
    expect(await since(stage, from)).toEqual(['brush|3', 'brushData|3|0.54|0.01|1|1', 'brushData|3|0.54|0.01|1|0']);
    await expect(page.locator('.mirror-row .toggle')).toHaveAttribute('aria-checked', 'false');
  });

  test('a mesh is hidden, drawn as wires and locked by its switches', async ({ page }) => {
    const { stage } = await openSculpt(page);
    const from = (await told(stage)).length;
    const face = page.locator('.mesh').first();
    await face.getByRole('button', { name: /Shown/ }).click();
    await face.getByRole('button', { name: /Drawn whole/ }).click();
    await face.getByRole('button', { name: /Open to the brush/ }).click();
    expect(await since(stage, from)).toEqual(['mesh|0|0|0|0', 'mesh|0|0|1|0', 'mesh|0|0|1|1']);
    await expect(page.locator('.mesh').filter({ hasText: 'ApachiiHairM07' }).getByText('Picture only')).toBeVisible();
  });

  test('Clear asks first, and Back asks nothing of the game', async ({ page }) => {
    const { stage } = await openSculpt(page);
    const from = (await told(stage)).length;
    await page.getByRole('button', { name: 'Clear sculpt' }).click();
    await expect(page.getByRole('dialog', { name: 'Clear the sculpt?' })).toBeVisible();
    await page.getByRole('dialog').getByRole('button', { name: 'Back' }).click();
    expect(await since(stage, from)).toEqual([]);
    await page.getByRole('button', { name: 'Clear sculpt' }).click();
    await page.getByRole('dialog').getByRole('button', { name: 'Clear', exact: true }).click();
    expect(await since(stage, from)).toEqual(['clear']);
    await expect(page.locator('.step.now .what')).toContainText('Cleared');
  });

  test('Import: a file is chosen and read, its shapes paired with the meshes, and imported', async ({ page }) => {
    const { stage } = await openSculpt(page);
    const from = (await told(stage)).length;
    await page.getByRole('button', { name: 'Import', exact: true }).click();
    await expect(page.getByRole('dialog', { name: 'Import a head' })).toBeVisible();
    await page.getByText('Torvald.nif').click();
    await expect(page.getByRole('dialog', { name: 'Pair the meshes' })).toBeVisible();
    await page.getByRole('button', { name: 'Import 2 meshes' }).click();
    const sent = await since(stage, from);
    expect(sent[0]).toBe('importFiles');
    expect(sent[1]).toBe('import|SKSE\\Plugins\\CharGen\\Exported\\Torvald.nif');
    expect(sent[2]).toBe('importMatch|0|-1|1|-1|-1');
    await expect(page.locator('.step.now .what')).toContainText('Imported');
  });

  test('stress: a long history and a dozen meshes stay in their plates', async ({ page }) => {
    await openSculpt(page, 'stress');
    await expect(page.locator('.step.now')).toHaveCount(1);
    const side = await page.locator('.side').boundingBox();
    const plates = await page.locator('.side .panel').evaluateAll((all) => all.map((one) => one.getBoundingClientRect().bottom));
    for (const bottom of plates) expect(bottom).toBeLessThanOrEqual(side.y + side.height + 1);
  });
});
