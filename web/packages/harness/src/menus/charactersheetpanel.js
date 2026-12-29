// The plugin's side of Skyrim Character Sheet's panel over the inventory, for the harness: ShowStatsInventory, which the
// mod opens beside the Inventory and Magic menus. Lodestar hides its movie, reads it back about four times a second
// while it is open, and sends the page the four columns on 'panel' when they differ from what it sent last; an empty
// 'panel' hides the view when the menu closes (docs/contracts/charactersheet.md). The page sends nothing.
//
// The scenario's data is what the plugin holds, the movie's contents:
//   headers   { equip, armor, weapon, effect }: the four heading fields
//   lists     { equip, armor, weapon, effect: [{ displayName, displayValue, iconKey }] }
const kColumns = ['equip', 'armor', 'weapon', 'effect'];
const text = (value) => (typeof value === 'string' ? value : '');

export default {
  title: 'Character Sheet panel over the inventory',
  page: 'charactersheet',
  kind: 'hud',
  backdrop: 'dungeon',

  start(data, game) {
    const lists = structuredClone(data.lists ?? {});
    let open = true;
    let sent = '';

    // Once the movie is read: the columns as the page gets them, one with no rows and no heading left out.
    function reading() {
      return {
        columns: kColumns
          .map((id) => ({
            id,
            title: text(data.headers?.[id]),
            rows: (lists[id] ?? [])
              .map((e) => ({ name: text(e?.displayName), value: text(e?.displayValue), icon: text(e?.iconKey) }))
              .filter((row) => row.name || row.value),
          }))
          .filter((col) => col.rows.length || col.title),
      };
    }

    // Every read: sent only when it differs.
    function frame() {
      if (!open) return;
      const message = JSON.stringify(reading());
      if (message === sent) return;
      sent = message;
      game.show('panel', message);
    }

    const set = (change) => () => {
      change();
      frame();
    };
    const find = (list, name) => (lists[list] ?? []).find((e) => e.displayName === name);

    return {
      ready: frame,

      events: [
        {
          id: 'equip',
          label: 'The player puts on a helmet: the Head slot and the armor figure change (the mod refreshes its lists in a UI task)',
          run: set(() => {
            const head = find('equip', 'Head');
            if (head) head.displayValue = 'Dragonplate Helmet';
            else (lists.equip ??= []).unshift({ displayName: 'Head', displayValue: 'Dragonplate Helmet', iconKey: '' });
            const armor = find('armor', 'Armor');
            if (armor) armor.displayValue = String(Number(armor.displayValue) + 78 || 78);
          }),
        },
        {
          id: 'unequip',
          label: 'The player takes the Head slot off',
          run: set(() => {
            lists.equip = (lists.equip ?? []).filter((e) => e.displayName !== 'Head');
          }),
        },
        {
          id: 'close',
          label: 'The Inventory closes: ShowStatsInventory closes with it, and the view hides',
          run() {
            open = false;
            sent = '';
            game.hide('panel');
          },
        },
        {
          id: 'open',
          label: 'The Inventory opens again: the panel opens with it',
          run() {
            open = true;
            frame();
          },
        },
      ],
    };
  },
};
