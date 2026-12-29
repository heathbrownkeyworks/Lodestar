// The themes side by side: each listed menu's first scenario at 1080, in each theme, into
// shots/out/themes/<theme>/<menu>.png. Not a test of anything. Narrow it with THEME=minimal and MENU=journal.
//   npx playwright test --config playwright.shots.config.js shots/themes.js --project=chromium
import { test } from '@playwright/test';
import { menus, openStage } from '../tests/stage.js';

const themes = (process.env.THEME ?? 'skyrim,regal,obsidian,frost').split(',');
const pages = (process.env.MENU ?? 'hub,journal,racemenu,mainmenu,skills,charactersheet,mcm,message,inventory').split(',');

for (const theme of themes) {
  for (const menu of pages) {
    const entry = menus.find((m) => m.menu === menu);
    if (!entry) continue;
    test(`${theme} ${menu}`, async ({ page }) => {
      await page.setViewportSize({ width: 1920, height: 1080 });
      await openStage(page, menu, entry.scenarios[0].id, { backdrop: menu === 'mainmenu' ? 'title' : 'dungeon', theme });
      await page.evaluate(() => document.fonts.ready.then(() => true));
      await page.waitForTimeout(900); // entrance animations
      await page.screenshot({ path: `shots/out/themes/${theme}/${menu}.png` });
    });
  }
}
