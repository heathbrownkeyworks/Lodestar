// The plugin's side of The Dragonborn's Bestiary's menu, for the harness: what Lodestar does with the calls the
// Bestiary's DLL makes on its movie as the menu opens, and with the creatures' files, and what it does for the
// page's answers (docs/contracts/bestiary.md, docs/design/11-bestiary.md).
//
// The scenario's data is the game's state, not the page's:
//   version      '1.5' or '1.6', the installed DLL's. Only 1.6 marks entries unread and takes MarkEntryRead.
//   resistance   what the DLL hands getResistanceMod: 'vanilla', 'r&w', 'kye2' or 'req'
//   hotkey       the Bestiary's key, a DirectInput scan code from its INI (iKeycode): 37 is K
//   last         what the DLL hands getLastEntry: "CATEGORY,CREATURE NAME,CREATURE ID,variant index", or ''
//   list         what the DLL hands getAllCreaturesLists: the unlocked variants and their counters,
//                category:creature_VARIANT#kills#summons#transforms[#unread]@VARIANT#...,creature_...&category:...
//   files        the creatures' files the plugin reads, by their path under Interface\creatures in lower case,
//                as their text: categories.json, <cat>/<creature>/<creature>.json, and each variant's .json,
//                _loot.json and _resist.json
//   pictures     the variants the game has a picture for (<cat>/<creature>/<variant>.dds): their paths without the
//                .dds. Any other is answered with no picture.

// DirectInput scan codes to the browser's key names, for the keys a player is likely to give the Bestiary.
const scanCodes = {
  16: 'KeyQ', 17: 'KeyW', 18: 'KeyE', 19: 'KeyR', 20: 'KeyT', 21: 'KeyY', 22: 'KeyU', 23: 'KeyI', 24: 'KeyO', 25: 'KeyP',
  30: 'KeyA', 31: 'KeyS', 32: 'KeyD', 33: 'KeyF', 34: 'KeyG', 35: 'KeyH', 36: 'KeyJ', 37: 'KeyK', 38: 'KeyL',
  44: 'KeyZ', 45: 'KeyX', 46: 'KeyC', 47: 'KeyV', 48: 'KeyB', 49: 'KeyN', 50: 'KeyM',
  59: 'F1', 60: 'F2', 61: 'F3', 62: 'F4', 63: 'F5', 64: 'F6', 65: 'F7', 66: 'F8', 67: 'F9', 68: 'F10', 87: 'F11', 88: 'F12',
};

// The Bestiary's files are written by hand, and its movie reads them with Flash's own parser, which lets a comma
// stand before a closing bracket. A file that will not read even so is taken as missing.
function readLoose(text) {
  if (typeof text !== 'string') return null;
  try {
    return JSON.parse(text.replace(/,(\s*[}\]])/g, '$1'));
  } catch {
    return null;
  }
}

const words = (value) => (typeof value === 'string' ? value : '');

// A resistance or weakness list, for the resistance mod in use: [{ type, immune }]. null when the file has none
// for it (the file is missing, will not read, or has no list for the mod).
function traits(side, mod) {
  const list = side?.[mod];
  if (!Array.isArray(list)) return null;
  return list
    .map(words)
    .filter(Boolean)
    .map((type) => (type.startsWith('immune_') ? { type: type.slice(7), immune: true } : { type, immune: false }));
}

// The DLL's list: [{ category, creature, variants: [{ id, kills, summons, transforms, unread }] }] in its order,
// and whether it is version 1.6's, with the unread field.
function parseList(list) {
  const creatures = [];
  let marks = false;
  for (const part of String(list ?? '').split('&')) {
    const colon = part.indexOf(':');
    if (colon < 0) continue;
    const category = part.slice(0, colon).toLowerCase();
    for (const entry of part.slice(colon + 1).split(',')) {
      const under = entry.indexOf('_');
      if (under < 0) continue;
      const variants = entry
        .slice(under + 1)
        .split('@')
        .map((text) => {
          const [id, kills, summons, transforms, unread] = text.split('#');
          if (unread !== undefined) marks = true;
          return { id, kills: Number(kills) || 0, summons: Number(summons) || 0, transforms: Number(transforms) || 0, unread: unread === '1' };
        })
        .filter((v) => v.id);
      if (variants.length) creatures.push({ category, creature: entry.slice(0, under).toLowerCase(), variants });
    }
  }
  return { creatures, marks };
}

// What the plugin sends the page: the categories in categories.json's order, and each unlocked creature with its
// variants and what their files say.
function build(data) {
  const files = data.files ?? {};
  const read = (rel) => readLoose(files[rel.toLowerCase()]);
  const { creatures, marks } = parseList(data.list);
  const mod = data.resistance || 'vanilla';

  const listed = read('categories.json')?.categories ?? {};
  const categories = Object.entries(listed).map(([id, name]) => ({ id: id.toLowerCase(), name: words(name) || id }));
  // A category the list names that categories.json does not: last, by its folder's name.
  for (const c of creatures) if (!categories.some((k) => k.id === c.category)) categories.push({ id: c.category, name: c.category });

  return {
    marks,
    hotkey: scanCodes[data.hotkey] ?? '',
    categories,
    creatures: creatures.map(({ category, creature, variants }) => {
      const folder = `${category}/${creature}`;
      return {
        id: creature,
        category,
        name: words(read(`${folder}/${creature}.json`)?.name),
        variants: variants.map((v) => {
          const stem = `${folder}/${v.id.toLowerCase()}`;
          const entry = read(`${stem}.json`) ?? {};
          const loot = read(`${stem}_loot.json`)?.loot;
          const resist = read(`${stem}_resist.json`);
          return {
            id: v.id,
            name: words(entry.name),
            description: words(entry.description),
            kills: v.kills,
            summons: v.summons,
            transforms: v.transforms,
            unread: v.unread,
            loot: Array.isArray(loot) ? loot.filter(Array.isArray).map(([name, icon]) => ({ name: words(name), icon: words(icon) })).filter((l) => l.name) : null,
            resist: traits(resist?.resistance, mod),
            weak: traits(resist?.weakness, mod),
            // Whether the game has the picture is found out when the page asks for it.
            picture: stem,
          };
        }).sort(baseFirst(creature)),
      };
    }),
    last: lastOf(data.last),
  };
}

// The DLL keeps a creature's variants in no order. They are sent with the creature's own first (the variant named
// as its folder: BEAR in bear), then by name.
const baseFirst = (creature) => (a, b) => {
  const base = creature.toUpperCase();
  if ((a.id === base) !== (b.id === base)) return a.id === base ? -1 : 1;
  return (a.name || a.id).localeCompare(b.name || b.id);
};

// The DLL's last entry: { category, creature, variant } with the creature's folder name and the variant's place,
// or null.
function lastOf(text) {
  const [category, , creature, at] = String(text ?? '').split(',');
  if (!category || !creature) return null;
  return { category: category.toLowerCase(), creature: creature.toLowerCase(), variant: Number(at) || 0 };
}

export default {
  title: "The Dragonborn's Bestiary",
  page: 'bestiary',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    let state = build(data);
    let closedAt = 0; // when the page last closed the menu
    let lost = false; // the next close does not take the menu away

    return {
      // The page comes up as the menu opens, before the DLL's UI task has handed the movie the creatures: it is
      // shown with nothing, and the book follows in an update once the calls have been caught.
      state() {
        game.note("BestiaryMenu opens: its movie is hidden, and its functions are Lodestar's");
        setTimeout(() => {
          game.note("the DLL's task called getResistanceMod, getLastEntry and getAllCreaturesLists: the book goes to the page");
          game.update({ book: state });
        }, 30);
        return {};
      },

      onPage(text) {
        const [kind, ...rest] = text.split('|');
        const value = rest.join('|');
        if (kind === 'picture') {
          // The plugin reads the .dds through the game's files and sends it as a PNG (Mcm::LogoOf's way).
          const url = data.pictures?.includes(value) ? `/bestiary-art/${value.split('/').map(encodeURIComponent).join('/')}.png` : null;
          if (!url) game.note(`no picture for ${value}`);
          game.update({ picture: { key: value, url } });
        } else if (kind === 'read') {
          if (!state.marks) return game.note(`read ${value}: version ${data.version} keeps no unread entries, nothing sent`);
          for (const c of state.creatures) for (const v of c.variants) if (v.id === value) v.unread = false;
          game.note(`MarkEntryRead ("${value}") on the movie's delegate`);
        } else if (kind === 'close') {
          // Once for each opening, as closing takes the Bestiary's blur off; again only a second on.
          if (closedAt && Date.now() - closedAt < 1000) return game.note(`a second close within a second: not passed on`);
          closedAt = Date.now();
          if (lost) {
            lost = false;
            return game.note('the close was lost: the menu is still open');
          }
          if (state.marks) {
            game.note(`the Bestiary's CloseMenu, with the last entry "${value}": the DLL hides the menu, takes the blur off, plays UIJournalClose`);
            data.last = value;
            state = { ...state, last: lastOf(value) };
          } else {
            game.note('no CloseMenu (version 1.5): hidden as its DLL hides it, UIJournalClose played and the blur taken off; its last entry stays as it was');
          }
          game.close();
        } else {
          game.note(`not understood: ${text}`);
        }
      },

      closed() {
        closedAt = 0;
      },

      events: [
        {
          id: 'closeLost',
          label: "The Bestiary's menu does not close for the next close",
          run() {
            lost = true;
          },
        },
        {
          id: 'surfaceOff',
          label: "Lodestar's Bestiary setting is switched off",
          run() {
            game.note("the surface is off: the page goes, and the Bestiary's own movie comes into view");
            game.close();
          },
        },
      ],
    };
  },
};
