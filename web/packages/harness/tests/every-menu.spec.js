// Every menu in every scenario comes up clean: the page mounts, draws, and nothing is logged as an error.
import { expect, test } from '@playwright/test';
import { menus, openStage } from './stage.js';

for (const { menu, scenarios } of menus) {
  for (const { id: scenario, knownDefect } of scenarios) {
    test(`${menu} / ${scenario} comes up clean`, async ({ page }) => {
      // A scenario its fixture marks "knownDefect" shows a fault in the page that is still to be fixed: the
      // test is expected to fail until it is, and then says the mark can go.
      test.fail(!!knownDefect, knownDefect);
      const stage = await openStage(page, menu, scenario);
      const state = await stage.harness((h) => ({
        kind: h.kind,
        up: h.isUp(),
        notes: h.log.filter((e) => e.way === 'note').map((e) => e.text),
      }));
      if (state.kind === 'menu') expect(state.up, 'the menu is open').toBe(true);
      expect(state.notes.filter((note) => /both ways|threw/.test(note))).toEqual([]);
      expect(stage.errors).toEqual([]);
    });
  }
}
