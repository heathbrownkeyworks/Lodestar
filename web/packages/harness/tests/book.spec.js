import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

test.describe('book', () => {
  test('typical bound book: renders illuminated drop-cap, native HintBar, page turn, and toggles', async ({ page }) => {
    const stage = await openStage(page, 'book', 'typical');

    await expect(page.locator('.menu-title')).toHaveText('Chronicle of the Northern Star');
    await expect(page.locator('.dropcap-letter')).toHaveText('T');
    await expect(page.locator('.spread-caption')).toContainText('Pages 1');
    await expect(page.locator('footer.bar')).toBeVisible();

    // Forward physical page turn via right turn zone
    await page.locator('.turn-zone.right').click({ force: true });
    await page.waitForTimeout(420);
    await expect(page.locator('.spread-caption')).toHaveText(/Pages? 3/);

    // Backward turn via keyboard A
    await page.keyboard.press('a');
    await page.waitForTimeout(420);
    await expect(page.locator('.spread-caption')).toContainText('Pages 1');

    // Toggle Smoked Night Vellum via V
    await page.keyboard.press('v');
    await expect(page.locator('.book-root')).toHaveClass(/night/);
    await expect(page.locator('.page-night-veil.left')).toBeVisible();

    // Cycle text size via F
    await page.keyboard.press('f');
    await expect(page.locator('.page-sheet.left')).toHaveClass(/size-lg/);
  });

  test('journal variant: renders clean leather journal folio with compass-star rules and Arabic page numbers', async ({ page }) => {
    await openStage(page, 'book', 'journal');

    await expect(page.locator('.menu-title')).toHaveText("Valerica's Journal");
    await expect(page.locator('.tome-stage.journal')).toBeVisible();
    await expect(page.locator('.journal-running').first()).toHaveText("Valerica's Journal");
    await expect(page.locator('.journal-folio-num').first()).toHaveText('1');
    await expect(page.locator('.dropcap-frame')).toHaveCount(0);
    await expect(page.locator('footer.bar')).toBeVisible();

    // Forward page turn works on journals too
    await page.keyboard.press('d');
    await page.waitForTimeout(420);
    await expect(page.locator('.spread-caption')).toHaveText(/Pages? 3/);
  });

  test('letter variant: renders A Sealed Letter on wax-sealed parchment without giant <br><br> gaps', async ({ page }) => {
    await openStage(page, 'book', 'letter');

    await expect(page.locator('.note-art')).toBeVisible();
    await expect(page.locator('.wax-seal')).toBeVisible();
    await expect(page.locator('.note-heading')).toHaveText('A Sealed Letter');
    await expect(page.locator('.note-para')).toHaveCount(4);
    await expect(page.locator('.badge-row')).toContainText('Letter');
    await expect(page.locator('footer.bar')).toBeVisible();
  });

  test('note variant: renders wax-sealed parchment sheet in Fondamento quill calligraphy', async ({ page }) => {
    await openStage(page, 'book', 'note');

    await expect(page.locator('.note-art')).toBeVisible();
    await expect(page.locator('.wax-seal')).toBeVisible();
    await expect(page.locator('.note-heading')).toHaveText('Bounty Warrant: Frostfang Ridge');
    await expect(page.locator('footer.bar')).toBeVisible();
  });

  test('visual QA preview screenshots across Book, Journal, Letter, and Night Vellum', async ({ page }, testInfo) => {
    const shots = [
      { scenario: 'typical', theme: 'skyrim', file: 'qa-book-skyrim.png' },
      { scenario: 'journal', theme: 'skyrim', file: 'qa-journal-valerica.png' },
      { scenario: 'letter', theme: 'skyrim', file: 'qa-letter-sealed.png' },
      { scenario: 'note', theme: 'skyrim', file: 'qa-note-bounty.png' },
      { scenario: 'journal', theme: 'frost', file: 'qa-journal-frost.png' },
    ];

    for (const s of shots) {
      await openStage(page, 'book', s.scenario, { theme: s.theme });
      await page.evaluate(async () => {
        if (document.fonts?.ready) await document.fonts.ready;
        const imgs = [...document.querySelectorAll('img')];
        await Promise.all(imgs.map((img) => img.decode().catch(() => {})));
      });
      await page.waitForTimeout(360);

      const overflow = await page.evaluate(() => ({
        w: document.documentElement.scrollWidth > window.innerWidth,
        h: document.documentElement.scrollHeight > window.innerHeight,
      }));
      expect(overflow, `viewport overflow in ${s.file}`).toEqual({ w: false, h: false });

      await page.screenshot({ path: testInfo.outputPath(s.file) });
    }
  });
});
