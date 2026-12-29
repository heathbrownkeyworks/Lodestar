// The stage's own message box, which stands in for the game's box above a menu.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test('a number key answers the message box above a page', async ({ page }) => {
  const stage = await openStage(page, 'levelup', 'typical');
  await page.keyboard.press('KeyE');
  expect(await stage.harness((h) => h.box())).toEqual({ text: 'Increase Health?', buttons: ['Yes', 'No'] });
  await page.keyboard.press('Digit2');
  expect(await stage.harness((h) => h.box())).toBeNull();
  expect(await stage.harness((h) => h.state())).toBe('page');
});
