// The loading screen's overlay on the stage: what the plugin reads as the screen opens is drawn at the edges,
// a save draws only its header, what is not there is left out, and the view goes when the screen closes.
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('loading', () => {
  test('a load through a door: the character, the five skills, gold, followers and the corner', async ({ page }) => {
    const stage = await openStage(page, 'loading', 'typical');
    const view = stage.frame;
    await expect(view.getByText('Ragna', { exact: true })).toBeVisible();
    await expect(view.getByText('Level 27  ·  Nord')).toBeVisible();
    await expect(view.getByText('To level 28')).toBeVisible();
    await expect(view.getByText('62%')).toBeVisible();
    await expect(view.locator('.skill')).toHaveCount(5);
    await expect(view.locator('.skill-level')).toHaveText(['74', '68', '61', '47', '39']);
    await expect(view.getByText('12,480')).toBeVisible();
    await expect(view.locator('.who-name')).toHaveText(['Lydia', 'Meeko']);
    await expect(view.getByText('Loredas, 9:14 PM')).toBeVisible();
    await expect(view.getByText('Whiterun', { exact: true })).toBeVisible();
    await expect(view.getByText('Meet Malborn in Solitude')).toBeVisible();
    await expect(view.getByText('Perk points')).toBeVisible();
    await expect(view.getByText('Dragon souls')).toBeVisible();
    await expect(view.getByText(/Bounty/)).toHaveCount(0);
    await expect(view.locator('.spinner-slot [role="status"]')).toBeVisible();
    const [purseBox, spinnerBox] = await Promise.all([
      view.locator('.purse').boundingBox(),
      view.locator('.spinner-slot').boundingBox(),
    ]);
    expect(purseBox.y + purseBox.height).toBeLessThan(spinnerBox.y);
    expect(stage.errors).toEqual([]);
  });

  test('a new character: no followers, no quest, no notes', async ({ page }) => {
    const stage = await openStage(page, 'loading', 'empty');
    const view = stage.frame;
    await expect(view.getByText('Prisoner', { exact: true })).toBeVisible();
    await expect(view.locator('.company')).toHaveCount(0);
    await expect(view.locator('.quest')).toHaveCount(0);
    await expect(view.locator('.notes')).toHaveCount(0);
    await expect(view.getByText('Helgen Keep')).toBeVisible();
    await expect(view.locator('.spinner-slot [role="status"]')).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('a new game: the seal and its line in the character place, nothing else', async ({ page }) => {
    const stage = await openStage(page, 'loading', 'newgame');
    const view = stage.frame;
    await expect(view.getByText('A new life begins')).toBeVisible();
    await expect(view.getByText('New game')).toBeVisible();
    await expect(view.getByText('Prisoner')).toHaveCount(0);
    await expect(view.locator('.meter')).toHaveCount(0);
    await expect(view.locator('.skills')).toHaveCount(0);
    await expect(view.locator('.purse')).toHaveCount(0);
    await expect(view.locator('.corner')).toHaveCount(0);
    await expect(view.locator('.spinner-slot [role="status"]')).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test("a save loading: its header only, with the time played in words", async ({ page }) => {
    const stage = await openStage(page, 'loading', 'save');
    const view = stage.frame;
    await expect(view.getByText('Ragna', { exact: true })).toBeVisible();
    await expect(view.getByText('Breezehome')).toBeVisible();
    await expect(view.getByText('61 hours, 12 minutes played')).toBeVisible();
    await expect(view.locator('.skills')).toHaveCount(0);
    await expect(view.locator('.purse')).toHaveCount(0);
    await expect(view.locator('.corner')).toHaveCount(0);
    await expect(view.locator('.meter')).toHaveCount(0);
    await expect(view.locator('.spinner-slot [role="status"]')).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('the stress case: five skills of six, five followers and how many more, nothing past its place', async ({ page }) => {
    const stage = await openStage(page, 'loading', 'stress');
    const view = stage.frame;
    await expect(view.locator('.skill')).toHaveCount(5);
    await expect(view.locator('.who-name')).toHaveCount(5);
    await expect(view.getByText('and 5 more')).toBeVisible();
    await expect(view.getByText('9,876,543')).toBeVisible();
    // The three groups at the bottom stay apart and inside the screen, and the raised purse clears both
    // the top-right corner above it and the bottom-right loading spinner below it.
    const boxes = await Promise.all(
      ['.who', '.skills', '.purse', '.corner', '.spinner-slot'].map((part) => view.locator(part).boundingBox()),
    );
    const { width, height } = page.viewportSize();
    expect(boxes[0].x + boxes[0].width).toBeLessThanOrEqual(boxes[1].x);
    expect(boxes[1].x + boxes[1].width).toBeLessThanOrEqual(boxes[2].x);
    expect(boxes[2].x + boxes[2].width).toBeLessThanOrEqual(width);
    expect(boxes[3].y + boxes[3].height).toBeLessThan(boxes[2].y);
    expect(boxes[2].y + boxes[2].height).toBeLessThan(boxes[4].y);
    expect(boxes[4].x + boxes[4].width).toBeLessThanOrEqual(width);
    expect(boxes[4].y + boxes[4].height).toBeLessThanOrEqual(height);
    expect(boxes[1].x + boxes[1].width).toBeLessThanOrEqual(boxes[4].x);
    expect(stage.errors).toEqual([]);
  });

  test('the screen closes: the view goes; a save loads after: its header alone', async ({ page }) => {
    const stage = await openStage(page, 'loading', 'typical');
    const view = stage.frame;
    await expect(view.locator('.overlay')).toHaveCount(1);
    await stage.harness((h) => h.event('close'));
    await expect(view.locator('.overlay')).toHaveCount(0);
    await stage.harness((h) => h.event('save'));
    await expect(view.getByText('61 hours, 12 minutes played')).toBeVisible();
    await expect(view.locator('.skills')).toHaveCount(0);
  });
});
