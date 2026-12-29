// The plugin's side of quick loot (src/surfaces/quickloot/, to come), for the harness. docs/contracts/quickloot.md.
// The crosshair is on the scenario's target. The plugin decides whether the panel shows (the section's
// settings, the target, the player), sends the whole state on 'quickloot' when it changes and an empty text to
// hide it, and passes up and down to the page on 'lootkey'. The page answers 'select|<index>' on 'lootselect'. Take, Take All and
// Search are the plugin's own: here they are events, where the game has keys.
// The scenario's data:
//   target     { name, kind: 'container'|'person'|'animal'|'dragon', locked, owned, items }: what the crosshair
//              is on, its items as the contract has them (stolen is worked out here when owned)
//   player     { combat, thirdPerson, mounted, pad }
//   carry      { now, most }: what the player carries
//   activate   the keyboard keys of the game's Activate
//   settings   the "quickloot" section of Lodestar.json, where it differs from the defaults
//   nextTarget the target the 'newTarget' event turns to (default: a sack with the first three items)

// HudArt::Tint, from what the contract has of an item: an enchanted weapon or piece of armor is blue; a potion or
// a poison, a scroll, or a spell tome green. A skill book cannot be told from another here.
function tintOf(item) {
  if ((item.type === 41 || item.type === 26) && item.enchanted > 0) return 'enchanted';
  if (item.type === 46 && !/^food/.test(item.art ?? '')) return 'consumable';
  if (item.type === 23 || (item.type === 27 && /^Spell Tome/.test(item.text))) return 'consumable';
  return '';
}

// The section's defaults (QuickLootSettings, to come). The Journal's fixture describes the same ones.
export const kSettings = {
  enabled: true,
  inCombat: true,
  whenEmpty: false,
  thirdPerson: true,
  mounted: false,
  bodies: true,
  animals: true,
  dragons: true,
  anchor: 'center',
  offsetX: 370,
  offsetY: -35,
  scale: 1,
  opacity: 100,
  emptyOpacity: 30,
  minRows: 0,
  maxRows: 7,
  columns: 'vwr',
  sort: 'default',
  keyTakeAll: 'KeyR',
  keySearch: 'KeyQ',
};
const kLook = ['anchor', 'offsetX', 'offsetY', 'scale', 'opacity', 'emptyOpacity', 'minRows', 'maxRows', 'columns', 'sort'];
const kPad = { take: 'A', takeAll: 'X', search: 'Back' };

// Whether the panel shows for this target, as the plugin decides it.
function allowed(target, player, settings) {
  if (!settings.enabled || !target || target.locked) return false;
  if (target.kind === 'person' && !settings.bodies) return false;
  if (target.kind === 'animal' && !settings.animals) return false;
  if (target.kind === 'dragon' && !settings.dragons) return false;
  if (player.combat && !settings.inCombat) return false;
  if (player.thirdPerson && !settings.thirdPerson) return false;
  if (player.mounted && !settings.mounted) return false;
  return target.items.length > 0 || settings.whenEmpty;
}

export default {
  title: 'FastLoot',
  page: 'quickloot',
  kind: 'hud',

  start(data, game) {
    const settings = { ...kSettings, ...data.settings };
    const player = { combat: false, thirdPerson: false, mounted: false, pad: false, ...data.player };
    const carry = { now: 0, most: 300, ...data.carry };
    const activate = data.activate ?? ['KeyE'];
    let target = data.target ? structuredClone(data.target) : null;
    let id = 1;
    let looking = true; // the crosshair is on the target
    let selected = -1; // the index the page said last
    let sent = '';
    let shown = false;

    function state() {
      const items = target.items.map((item) => {
        const tint = tintOf(item);
        return { ...item, stolen: !!item.stolen || !!target.owned, ...(tint && { tint }) };
      });
      const look = {};
      for (const key of kLook) look[key] = settings[key];
      return {
        id,
        title: target.name,
        steal: !!target.owned,
        empty: items.length === 0,
        items,
        carry: { ...carry },
        device: player.pad ? 'pad' : 'keys',
        keys: { take: activate, takeAll: [settings.keyTakeAll], search: [settings.keySearch] },
        pad: kPad,
        settings: look,
      };
    }

    // Once a frame in the plugin: sends what changed, shows and hides.
    function frame() {
      if (!looking || !allowed(target, player, settings)) {
        if (shown) {
          shown = false;
          sent = '';
          game.hide('quickloot');
        }
        return;
      }
      const text = JSON.stringify(state());
      if (!shown || text !== sent) {
        game.show('quickloot', text);
        sent = text;
        shown = true;
      }
    }

    // What the panel can take now: it shows, with items.
    const live = () => shown && target.items.length > 0;

    function takeIndex(index) {
      const at = target.items.findIndex((item) => item.index === index);
      if (at < 0) return game.note('take: no item is selected');
      const [item] = target.items.splice(at, 1);
      carry.now = Math.round((carry.now + (item.weight ?? 0) * item.count) * 100) / 100;
      game.note(`the player takes ${item.text} (${item.count})${target.owned ? ': stolen, and a witness would see a crime' : ''}`);
    }

    function key(word) {
      if (!live()) return game.note(`${word}: the panel shows no items, so the game keeps the press`);
      game.send('lootkey', word);
    }

    return {
      ready() {
        frame();
      },

      onSend(channel, text) {
        if (channel !== 'lootselect') return;
        const match = /^select\|(\d+)$/.exec(text);
        if (match) selected = Number(match[1]);
      },

      events: [
        { id: 'lookAway', label: 'The crosshair leaves the target', run: () => ((looking = false), frame()) },
        { id: 'lookBack', label: 'The crosshair comes back to the same target', run: () => ((looking = true), frame()) },
        {
          id: 'newTarget',
          label: 'The crosshair moves to another container',
          run() {
            target = structuredClone(data.nextTarget ?? { name: 'Sack', kind: 'container', locked: false, owned: false, items: (data.target?.items ?? []).slice(0, 3) });
            id += 1;
            selected = -1;
            looking = true;
            frame();
          },
        },
        { id: 'down', label: 'The wheel turns down (or down is pressed)', run: () => key('down') },
        { id: 'up', label: 'The wheel turns up (or up is pressed)', run: () => key('up') },
        {
          id: 'take',
          label: 'Take (Activate): the selected item',
          run() {
            if (!live()) return game.note(shown ? 'Activate opens the container menu as normal' : 'Activate does what the game does');
            takeIndex(selected);
            frame();
          },
        },
        {
          id: 'takeAll',
          label: 'Take All',
          run() {
            if (!live()) return game.note('Take All: the game keeps the press');
            for (const item of [...target.items]) takeIndex(item.index);
            frame();
          },
        },
        {
          id: 'search',
          label: 'Search: open the container menu',
          run() {
            if (!live()) return game.note('Search: the panel shows no items, so the game keeps the press');
            game.note("the game opens the container menu (Lodestar's container page), as activating it would");
            looking = false;
            frame();
          },
        },
        {
          id: 'itemAdded',
          label: 'An item is added to the target',
          run() {
            const index = target.items.reduce((most, item) => Math.max(most, item.index), -1) + 1;
            target.items.push({ index, text: 'Ruby', count: 1, type: 32, value: 300, weight: 0.1, art: 'gem', stolen: false, enchanted: 0, book: '', quest: false, gold: false });
            frame();
          },
        },
        { id: 'unlock', label: 'The player unlocks the target', run: () => ((target.locked = false), frame()) },
        { id: 'combat', label: 'Combat starts or ends', run: () => ((player.combat = !player.combat), frame()) },
        { id: 'pad', label: 'The pad is picked up or put down', run: () => ((player.pad = !player.pad), frame()) },
        {
          id: 'sortName',
          label: 'The sort setting changes to Name (in Lodestar Settings)',
          run: () => ((settings.sort = 'name'), frame()),
        },
      ],
    };
  },
};
