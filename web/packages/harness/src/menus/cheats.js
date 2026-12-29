// The plugin's side of the Cheat Menu (src/surfaces/cheats/), for the harness: docs/contracts/cheats.md.
// The rules are the plugin's (Model.cpp): the entries of Mod Search in each order, the six plugins listed by
// category, the search over file names and item names, the items of an entry, and adding them (Index.cpp).
// The scenario's data is what the plugin's index holds and what it keeps for the session:
//   plugins     every loaded plugin in load order: [{ file, light, items: [{ formId, name, category, type, art,
//               armorClass, tint, filter, weight, value, damage, armor }] }]. A plugin's index here is its index
//               in the plugin's catalog, which an entry's id carries. The plugin sends an item's name twice, as
//               `name` and as `text`: the stand-in adds `text`.
//   cards       the game's card for an item, by its form ID, for card|. An item with none here is answered {}.
//   equipped    what the player has equipped, for the Currently Equipped card: { weapon, body }, each as
//               card|'s `equipped`. A weapon is weighed against `weapon`, armor worn on the body against `body`;
//               anything else, or a scenario with none, against nothing.
//   search      the screen the menu opens on: 'mod' (the Mod Search key, or its Tab menu row) or 'item'
//   order       Mod Search's order this session, until the page sends another: load, loadDesc, name, nameDesc
//   lastSearch  the text last searched this session
//   clipboard   what is on the clipboard, for 'paste'

// The plugins listed by category, matched by their exact file name.
const byCategory = ['Skyrim.esm', 'Dawnguard.esm', 'HearthFires.esm', 'Dragonborn.esm', 'BSAssets.esm', 'BSHeartlands.esm'];
const categoryOrder = ['weapons', 'armor', 'ammo', 'potions', 'ingredients', 'scrolls', 'books', 'spelltomes', 'keys', 'lights', 'soulgems', 'ingots', 'misc'];
const orders = ['load', 'loadDesc', 'name', 'nameDesc'];

// ASCII case folding, as the plugin compares names: other letters are compared as they are.
const fold = (text) => text.replace(/[A-Z]/g, (letter) => letter.toLowerCase());
const holds = (text, part) => fold(text).includes(fold(part));
const lessIgnoringCase = (a, b) => {
  const left = fold(a);
  const right = fold(b);
  return left < right ? -1 : left > right ? 1 : 0;
};

export default {
  title: 'Cheat Menu',
  page: 'cheats',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const plugins = data.plugins ?? [];
    let order = orders.includes(data.order) ? data.order : 'load';
    let lastSearch = data.lastSearch ?? '';
    let search = data.search === 'item' ? 'item' : 'mod';

    // The plugins that hold an item and pass keep, in an order, each as its entries: one, or one for each
    // category that has items for a plugin listed by category.
    function entries(order, keep = () => true) {
      const listed = plugins.map((plugin, index) => ({ plugin, index })).filter(({ plugin }) => plugin.items.length && keep(plugin));
      const byName = order === 'name' || order === 'nameDesc';
      listed.sort((a, b) => (byName ? lessIgnoringCase(a.plugin.file, b.plugin.file) : 0) || a.plugin.light - b.plugin.light || a.index - b.index);
      if (order === 'loadDesc' || order === 'nameDesc') listed.reverse();
      return listed.flatMap(({ plugin, index }) => {
        if (!byCategory.includes(plugin.file)) return [{ id: String(index), plugin: plugin.file, light: !!plugin.light, count: plugin.items.length }];
        return categoryOrder
          .map((category) => ({ category, count: plugin.items.filter((item) => item.category === category).length }))
          .filter(({ count }) => count > 0)
          .map(({ category, count }) => ({ id: `${index}:${category}`, plugin: plugin.file, category, light: !!plugin.light, count }));
      });
    }

    const byItemName = (a, b) => lessIgnoringCase(a.name, b.name);
    const itemOf = (item, plugin) => ({ ...item, text: item.name, ...(plugin && { plugin }) });

    // A JSON text after the '|', or null when it is not one.
    function textOf(rest) {
      try {
        const text = JSON.parse(rest);
        return typeof text === 'string' ? text : null;
      } catch {
        return null;
      }
    }

    const ignored = (text) => game.note(`the plugin logs a message it cannot read, and ignores it: ${text}`);

    // Every item the plugin knows, by its form ID.
    const byFormId = new Map(plugins.flatMap((plugin) => plugin.items.map((item) => [item.formId, item])));

    // A count as the plugin reads it: a number in decimal, NaN when it is not one. It adds 1 to 9,999.
    const countOf = (text) => (/^\d+$/.test(text) ? Number(text) : NaN);
    const inRange = (count) => count >= 1 && count <= 9999;

    // The plugin adds an Add all's forms a few hundred a frame and answers once the last is in: here, after a
    // while. Another Add all is refused while one runs; the menu closing ends it, unanswered.
    const ADD_ALL_MS = 600;
    let addingAll = null; // the timer of the Add all that runs

    // What the player has on where an item would go (items/Equipped.h), or null.
    const equippedFor = (item) => {
      if (item.type === 41) return data.equipped?.weapon ?? null;
      if (item.type === 26 && item.art?.endsWith('-body')) return data.equipped?.body ?? null;
      return null;
    };
    const cardFor = (item) => data.cards?.[item.formId] ?? {};
    let model = null; // the item whose 3D model the menu shows
    let asked = []; // the last two form IDs card| asked for, the last last

    return {
      state() {
        return { search, order, lastSearch };
      },

      onPage(text) {
        const bar = text.indexOf('|');
        const word = bar < 0 ? text : text.slice(0, bar);
        const rest = bar < 0 ? '' : text.slice(bar + 1);
        if (word === 'mods') {
          if (!orders.includes(rest)) return ignored(text);
          game.update({ mods: entries(rest) });
        } else if (word === 'order') {
          if (!orders.includes(rest)) return ignored(text);
          order = rest;
        } else if (word === 'lastsearch') {
          const searched = textOf(rest);
          if (searched === null) return ignored(text);
          lastSearch = searched;
        } else if (word === 'search') {
          const searched = textOf(rest);
          if (searched === null) return ignored(text);
          const named = plugins.reduce((n, plugin) => n + plugin.items.filter((item) => holds(item.name, searched)).length, 0);
          game.update({ search: { text: searched, plugins: entries(order, (plugin) => holds(plugin.file, searched)), named } });
        } else if (word === 'items') {
          const [index, category] = rest.split(':');
          const plugin = plugins[Number(index)];
          if (!/^\d+$/.test(index) || !plugin?.items.length) return ignored(text);
          if (category !== undefined && (!byCategory.includes(plugin.file) || !categoryOrder.includes(category))) return ignored(text);
          const list = plugin.items.filter((item) => category === undefined || item.category === category).sort(byItemName);
          game.update({ items: { entry: rest, list: list.map((item) => itemOf(item)) } });
        } else if (word === 'named') {
          const searched = textOf(rest);
          if (searched === null) return ignored(text);
          const list = plugins.flatMap((plugin) => plugin.items.filter((item) => holds(item.name, searched)).map((item) => itemOf(item, plugin.file)));
          game.update({ items: { entry: 'named', text: searched, list: list.sort(byItemName) } });
        } else if (word === 'add') {
          const [id = '', counted = '', more] = rest.split('|');
          const count = countOf(counted);
          if (!/^\d+$/.test(id) || Number.isNaN(count) || more !== undefined) return ignored(text);
          const formId = Number(id);
          const item = byFormId.get(formId);
          if (!item || !inRange(count)) {
            game.note(`nothing added: ${item ? `a count of ${count} is outside 1 to 9,999` : `${formId} is not an item`}`);
            return game.update({ added: { formId, failed: true } });
          }
          game.note(`"${item.name || 'Unnamed'} (${count}) added", with its pick-up sound`);
          game.update({ added: { formId, count } });
        } else if (word === 'addall') {
          const split = rest.indexOf('|');
          const count = countOf(split < 0 ? '' : rest.slice(0, split));
          let forms = null;
          try {
            forms = JSON.parse(rest.slice(split + 1));
          } catch {
            forms = null;
          }
          if (split < 0 || Number.isNaN(count) || !Array.isArray(forms)) return ignored(text);
          if (addingAll) return game.note(`another Add all is refused while one runs (logged, no answer): ${text.slice(0, 60)}`);
          const added = inRange(count) ? forms.filter((formId) => byFormId.has(formId)).length : 0;
          addingAll = setTimeout(() => {
            addingAll = null;
            game.note(`"${added} items added", with one pick-up sound`);
            game.update({ addedAll: { count: added } });
          }, ADD_ALL_MS);
        } else if (word === 'copy') {
          const item = /^\d+$/.test(rest) ? byFormId.get(Number(rest)) : null;
          if (!item) return ignored(text);
          if (!item.name) return game.note('a form with no name is not copied');
          data.clipboard = item.name;
          game.note(`"${item.name} copied"`);
        } else if (word === 'card') {
          const item = /^\d+$/.test(rest) ? byFormId.get(Number(rest)) : null;
          if (!item) return ignored(text);
          model = item;
          asked = [...asked.slice(-1), item.formId];
          game.note(`the menu shows ${item.name || 'Unnamed'}'s 3D model in the middle of the screen`);
          game.update({ card: { of: item.formId, card: cardFor(item), equipped: equippedFor(item) } });
        } else if (word === 'nomodel') {
          if (rest || bar >= 0) return ignored(text);
          if (model) game.note(`the 3D model of ${model.name || 'Unnamed'} goes`);
          model = null;
        } else if (word === 'paste') {
          game.update({ clipboard: data.clipboard ?? '' });
        } else {
          ignored(text);
        }
      },

      closed() {
        clearTimeout(addingAll);
        addingAll = null;
        // The menu's close ends the 3D scene, which lets go of the model itself.
        model = null;
      },

      events: [
        {
          id: 'modKey',
          label: 'The menu is closed, and opened again in play with the Mod Search key',
          run() {
            search = 'mod';
            game.close();
            game.reopen();
          },
        },
        {
          id: 'itemKey',
          label: 'The menu is closed, and opened again in play with the Item Search key',
          run() {
            search = 'item';
            game.close();
            game.reopen();
          },
        },
        {
          id: 'lateCard',
          label: "The game's card for the item selected before comes only now, after the page has moved on",
          run() {
            const item = asked.length > 1 ? byFormId.get(asked[0]) : null;
            if (!item) return game.note('no card was asked for before the last');
            game.update({ card: { of: item.formId, card: { ...cardFor(item), effects: 'A card that came late.' }, equipped: equippedFor(item) } });
          },
        },
        {
          id: 'clipboard',
          label: 'The player copies "Ebony" to the clipboard outside the game',
          run() {
            data.clipboard = 'Ebony';
          },
        },
      ],
    };
  },
};
