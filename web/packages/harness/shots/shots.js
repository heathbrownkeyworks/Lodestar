// A screenshot of every menu, scenario and screen size, into shots/out/<engine>/<menu>/<scenario>-<size>.png.
// Not a test of anything: it is how the menus are looked at. See playwright.shots.config.js.
import { test } from '@playwright/test';
import { menus, openStage } from '../tests/stage.js';

const sizes = { 1080: { width: 1920, height: 1080 }, 1440: { width: 2560, height: 1440 }, wide: { width: 3440, height: 1440 } };
const onlyMenu = process.env.MENU;
const onlySize = process.env.SIZE;
const backdrop = process.env.BACKDROP ?? 'dungeon';

for (const { menu, scenarios } of menus) {
  if (onlyMenu && onlyMenu !== menu) continue;
  for (const { id: scenario } of scenarios) {
    for (const [size, viewport] of Object.entries(sizes)) {
      if (onlySize && onlySize !== size) continue;
      test(`${menu} ${scenario} ${size}`, async ({ page }, info) => {
        await page.setViewportSize(viewport);
        await openStage(page, menu, scenario, { backdrop });
        await page.evaluate(() => document.fonts.ready.then(() => true));
        await page.waitForTimeout(400); // entrance animations
        await page.screenshot({ path: `shots/out/${info.project.name}/${menu}/${scenario}-${size}.png` });
      });
    }
  }
}
