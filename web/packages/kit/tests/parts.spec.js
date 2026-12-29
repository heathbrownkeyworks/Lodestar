// The stable names a theme block targets. Svelte hashes the components' own classes, so each piece a theme may
// reshape also carries data-part="<name>"; these are the names, per tag, on the demo page.
import { expect, test } from '@playwright/test';

const open = (page) => page.goto('/demo/index.html', { waitUntil: 'load' });

// The tag's selector on the demo page, and the parts it must draw. A toast is made by the test, as a page makes one.
const parts = {
  'ls-toggle': ['track', 'lit', 'knob', 'gem', 'word'],
  'ls-slider': ['track', 'fill', 'tick', 'thumb'],
  'ls-panel': ['frame', 'head', 'corner', 'body'],
  'ls-dialog': ['frame', 'corner', 'body'],
  'ls-button': ['frame', 'label'],
  'ls-meter': ['track', 'fill'],
  'ls-tab-bar': ['tab', 'underline'],
  'ls-row': ['mark', 'label', 'sub', 'value'],
  'ls-segmented': ['frame', 'segment', 'word'],
  'ls-toast': ['frame', 'mark', 'text'],
  'ls-chip': ['frame', 'label'],
  'ls-pips': ['pip'],
  'ls-ring-gauge': ['face', 'track', 'band', 'arc', 'tip', 'text', 'label'],
};

for (const [tag, names] of Object.entries(parts)) {
  test(`${tag} names its parts: ${names.join(', ')}`, async ({ page }) => {
    await open(page);
    if (tag === 'ls-toast') {
      await page.evaluate(() => {
        const toast = document.createElement('ls-toast');
        toast.text = 'Lydia will wait here.';
        toast.duration = 60000;
        document.body.append(toast);
      });
    }
    // The first of the tag on the page is the one that draws everything: the demo's slider has ticks, its row a
    // sub line and a value, its ring a number and a label.
    const element = page.locator(tag).first();
    await expect(element).toBeAttached();
    for (const name of names) {
      expect(await element.locator(`[data-part="${name}"]`).count(), `${tag} [data-part=${name}]`).toBeGreaterThan(0);
    }
  });
}

test('a theme rule on a part reaches it', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    const style = document.createElement('style');
    style.textContent = 'html[data-theme="skyrim"] [data-part="knob"] { outline: 3px solid rgb(1, 2, 3) }';
    document.head.append(style);
    window.lodestarTheme('skyrim');
  });
  await expect(page.locator('#toggle [data-part="knob"]')).toHaveCSS('outline-color', 'rgb(1, 2, 3)');
  await expect(page.locator('#toggle [data-part="knob"]')).toHaveCSS('outline-width', '3px');
});
