// The plugin's side of the crafting menu (src/surfaces/crafting/Crafting.cpp), for the harness, and behind it
// the part of the game the plugin drives through the hidden Crafting Menu's own callbacks: the list the game
// makes for its movie, what is chosen, what is made.
//
// The scenario's data is what the game holds at the workbench:
//   bench       the furniture's kind, which picks the kind of crafting: 'createObject' (forge, smelter, tanning
//               rack, cooking pot), 'smithingWeapon' or 'smithingArmor' (grindstone, workbench), 'alchemy',
//               'enchanting'
//   title       the furniture's name
//   buttons     the game's names for its four buttons: select, exit, the other one, craft
//   needsTitle  what the game heads a recipe's needs with
//   skill       { name, level, progress }: the skill the work trains, progress in hundredths of a level; none
//               where the work trains no skill (a smelter, a tanning rack, a cooking pot)
//   carry       { weight, max }: what the player carries, and the most they can
//   gold        the player's gold
//   pack        { <name>: <count> }: what the player carries that recipes ask for
//   arrives     what the 'itemAdded' event adds, in the shapes below (pack, ingredients, gear, soulGems)
// and for each kind:
//   recipes     createObject: [{ text, count (how many one making gives), material (the game's number for
//               what it files the recipe under), needs: [{ Name, RequiredCount }],
//               card (the game's item card for what it makes) }]
//   improvable  smithing: [{ text, quality, reach, needs, card }]: quality is 0 as made to 6 legendary, reach
//               how far the player's skill takes this one
//   effects     alchemy: { <effect>: { description, magnitude, duration, hostile } }, the description with <mag>
//               and <dur> where the numbers go
//   ingredients alchemy: [{ text, count, weight, value, effects: [4 names], known: [4 yes or no] }]
//   enchantments  enchanting: [{ text, on: 'weapon' or 'armor', description, magnitude, known }]: magnitude is
//               its strength from a grand soul with no skill; known false until learned
//   gear        enchanting: [{ text, on, count, card, enchantment }]: with an enchantment it is listed to take
//               that off, without one to put one on
//   soulGems    enchanting: [{ text, count, soul (1 petty to 5 grand), card }]
//   enchantmentsAllowed  enchanting: how many enchantments one item takes (1; 2 with the Extra Effect perk)
// What the game calls its materials at a forge, by its number for each (ConstructibleObjectMenu::FilterFlags),
// as the plugin names them. 17 is guessed to be what is filed under none; 18 to 25 are spare, for mods.
const MATERIALS = [
  'Wood', 'Hide', 'Draugr', 'Iron', 'Studded', 'Imperial', 'Steel', 'Leather', 'Dwarven', 'Elven', 'Falmer', 'Orcish', 'Ebony', 'Glass',
  'Dragon', 'Daedric', 'Jewelry', 'Misc', 'Other', 'Other', 'Other', 'Other', 'Other', 'Other', 'Other', 'Other', 'Bonemold', 'Chitin',
  'Nordic', 'Stalhrim',
];

export default {
  title: 'Crafting',
  page: 'crafting',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const bench = data.bench ?? 'createObject';
    const kind = bench === 'alchemy' ? 'alchemy' : bench === 'enchanting' ? 'enchanting' : 'recipes';
    const trains = !!data.skill;
    const skill = { name: 'the skill', level: 15, progress: 0, ...data.skill };
    const pack = data.pack ?? {};
    const recipes = data.recipes ?? [];
    const improvable = data.improvable ?? [];
    const effects = data.effects ?? {};
    const ingredients = data.ingredients ?? [];
    const enchantments = data.enchantments ?? [];
    const gear = data.gear ?? [];
    const soulGems = data.soulGems ?? [];

    let selected = -1; // g_selected: the row the game is told is selected, as the game numbers it
    let category = -1; // g_category: enchanting's category, as the game numbers it
    let sent = null; // g_sent: the list as the page last got it
    let mixing = []; // alchemy: the ingredients chosen
    let chosen = { item: null, soulGem: null, effects: [], name: '' }; // enchanting
    const strength = new Map(); // enchanting: how strong each chosen enchantment is to be
    let asked = null; // enchanting: the enchantment the game is asking the strength of
    let leaving = false; // the game is asking whether to leave what is chosen
    const timers = new Set(); // what the page said that the game has yet to hear

    const have = (name) => pack[name] ?? 0;
    const hasAll = (needs = []) => needs.every((need) => have(need.Name) >= need.RequiredCount);
    const nameOf = (item) => (item.quality ? `${item.text} (${qualities[item.quality]})` : item.text);

    // The effects two or more of the chosen ingredients share: what mixing them makes.
    const shared = () =>
      [...new Set(mixing.flatMap((one) => one.effects ?? []))].filter((name) => mixing.filter((one) => one.effects?.includes(name)).length > 1);
    // An ingredient that shares nothing with those chosen is greyed.
    const mixes = (one) => !mixing.length || mixing.includes(one) || mixing.some((other) => other.effects?.some((name) => one.effects?.includes(name)));

    const knows = (name) => enchantments.some((one) => one.text === name && one.known !== false);
    // The strongest an enchantment can be made: by the soul gem chosen, a grand one until then, and the skill.
    const most = (one) => Math.max(1, Math.round(((one.magnitude ?? 1) * (chosen.soulGem?.soul ?? 5) * (1 + skill.level / 100)) / 5));
    const worded = (one) => (one.description ?? one.text ?? '').replace(/<mag>/g, strength.get(one) ?? most(one));

    // The game's list, as it makes it for its movie: each entry with what the stand-in knows it by.
    function entries() {
      if (bench === 'createObject') {
        return recipes.map((of) => ({ of, row: { text: of.text, enabled: hasAll(of.needs), count: of.count > 1 ? of.count : undefined } }));
      }
      if (kind === 'recipes') {
        return improvable.map((of) => ({ of, row: { text: nameOf(of), enabled: (of.quality ?? 0) < (of.reach ?? 0) && hasAll(of.needs) } }));
      }
      if (kind === 'alchemy') {
        return ingredients.map((of) => ({ of, picked: mixing.includes(of), row: { text: of.text, count: of.count, enabled: mixes(of) } }));
      }
      // What is chosen says what else can be: a weapon takes a weapon's enchantments, and the other way round.
      const side = chosen.item?.on ?? chosen.effects[0]?.on;
      const fits = (one) => !side || one.on === side;
      return [
        ...gear.filter((one) => one.enchantment && !knows(one.enchantment)).map((of) => ({ of, part: 'disenchant', flag: of.on === 'weapon' ? 0x2 : 0x8, enabled: true })),
        ...gear.filter((one) => !one.enchantment).map((of) => ({ of, part: 'item', flag: of.on === 'weapon' ? 0x1 : 0x4, enabled: fits(of), picked: chosen.item === of })),
        ...enchantments.filter((one) => one.known !== false).map((of) => ({ of, part: 'effect', flag: of.on === 'weapon' ? 0x10 : 0x20, enabled: fits(of), picked: chosen.effects.includes(of) })),
        ...soulGems.map((of) => ({ of, part: 'soulGem', flag: 0x40, enabled: true, picked: chosen.soulGem === of })),
      ].map((entry) => ({ ...entry, row: { text: entry.of.text, count: entry.of.count > 1 ? entry.of.count : undefined, enabled: entry.enabled, filterFlag: entry.flag } }));
    }

    // Has the game told its movie that what is chosen can be crafted?
    const canCraft = () => (kind === 'alchemy' ? shared().length > 0 : kind === 'enchanting' && !!(chosen.item && chosen.soulGem && chosen.effects.length));

    // What the game calls its buttons now. Under Disenchant the first one takes an enchantment off.
    function buttons() {
      const named = [...(data.buttons ?? [])];
      if (kind === 'enchanting' && category === 0 && named.length) named[0] = named[0].startsWith('$') ? '$Disenchant' : 'Disenchant';
      return named;
    }

    // SendRows: the list, sent when it differs from the last or when the page asked.
    function sendRows(wasAsked) {
      const named = buttons();
      const can = canCraft();
      const has = (button) => can && !!named[button];
      const update = { title: data.title ?? '', kind, craft: has(3) };
      if (has(2)) update.aux = named[2];
      update.buttons = named;
      if (kind === 'enchanting') update.categories = categories;
      // At a forge, the materials the game files its recipes under: those the list has, in the game's order.
      const filed = bench === 'createObject' ? [...new Set(recipes.map((one) => one.material).filter((one) => one !== undefined))].sort((a, b) => a - b) : [];
      if (filed.length) update.categories = filed.map((index) => ({ index, text: MATERIALS[index] ?? 'Other', flag: 2 ** index }));
      if (trains) update.skill = { name: skill.name, level: skill.level, progress: Math.min(1, Math.max(0, skill.progress / 100)) };
      if (data.carry) update.carry = { ...data.carry };
      if (data.gold !== undefined) update.gold = data.gold;
      update.items = entries().map((entry, index) => ({
        ...entry.row,
        index,
        ...(kind !== 'recipes' && { picked: !!entry.picked }),
        ...(kind === 'enchanting' && { flag: entry.flag }),
        ...(filed.length && entry.of.material !== undefined && { flag: 2 ** entry.of.material }),
        // What the player has found of an ingredient's effects, in the ingredient's order.
        ...(kind === 'alchemy' && { effects: (entry.of.effects ?? []).filter((_, at) => entry.of.known?.[at]) }),
      }));
      const text = JSON.stringify(update);
      if (!wasAsked && text === JSON.stringify(sent)) return;
      sent = JSON.parse(text);
      game.update(update);
    }

    // An effect of a potion as the game words it, at the player's skill.
    function describe(name) {
      const effect = effects[name];
      if (!effect) return name;
      const by = 4 * (1 + skill.level / 200);
      return (effect.description ?? name).replace(/<mag>/g, Math.round(effect.magnitude * by)).replace(/<dur>/g, effect.magnitude ? effect.duration : Math.round(effect.duration * by));
    }

    // What the chosen ingredients make. An effect the player has found on none of them is not told.
    function potion() {
      const made = shared();
      if (!made.length) return null;
      const found = made.filter((name) => mixing.some((one) => one.known?.[one.effects?.indexOf(name)]));
      const first = found[0];
      return {
        type: 6,
        name: first ? `${effects[first]?.hostile ? 'Poison' : 'Potion'} of ${first}` : 'Unknown Potion',
        effects: found.map(describe).join(' '),
        weight: 0.5,
        value: Math.round(made.length * 12 * (1 + skill.level / 50)),
      };
    }

    // The game's item card for an entry: every plain value it has for its own movie.
    function cardOf(entry) {
      const { of } = entry;
      if (kind === 'recipes') return of.card ? { ...of.card, ...(of.text !== undefined && { name: bench === 'createObject' ? of.text : nameOf(of) }) } : {};
      if (kind === 'alchemy') {
        const card = { type: 8, name: of.text ?? '', weight: of.weight ?? 0, value: of.value ?? 0 };
        (of.effects ?? []).forEach((name, at) => (card[`itemEffect${at}`] = of.known?.[at] ? name : ''));
        return potion() ?? card;
      }
      if (entry.part === 'effect') return { type: 15, name: of.text ?? '', effects: worded(of) };
      const card = { ...of.card };
      // The item being enchanted is shown as it will be.
      if (of === chosen.item && chosen.effects.length) {
        card.name = chosen.name || of.text;
        card.effects = chosen.effects.map(worded).join(' ');
      }
      return card;
    }

    // Select: the game is told the selection, as its movie tells it. The page gets the card the game fills for
    // it, and at a list of recipes what it needs, which the game answers its movie with a moment later.
    function select(index) {
      const list = entries();
      const has = index >= 0 && index < list.length;
      selected = has ? index : -1;
      if (zoomed) {
        zoomed = false;
        game.update({ zoomed: false });
      }
      if (!has) {
        game.note('the game shows no 3D model: nothing is selected');
        return;
      }
      const entry = list[index];
      game.note(`the game shows the 3D model of "${entry.row.text ?? ''}" in the right of the screen`);
      game.update({ card: cardOf(entry), of: index });
      if (kind !== 'recipes') return;
      const needs = (entry.of.needs ?? []).map((need) => ({ ...need, PlayerCount: have(need.Name) }));
      game.update({ needs, of: index, ...(data.needsTitle !== undefined && { needsTitle: data.needsTitle }) });
    }

    // The work trains its skill, where it trains one. The list tells the page the skill as it now stands.
    function train(points) {
      if (!trains) return;
      const before = `${skill.level} and ${Math.round(skill.progress)}%`;
      skill.progress += points;
      while (skill.progress >= 100) {
        skill.progress -= 100;
        skill.level += 1;
        game.note(`the game says, in the HUD: "${skill.name} increased to ${skill.level}"`);
      }
      game.note(`${skill.name} goes from ${before} to ${skill.level} and ${Math.round(skill.progress)}% `);
    }

    // The game asks in a message box of its own. The page steps aside for it and comes back when it is answered.
    function ask(text, yes) {
      game.messageBox(text, ['Yes', 'No']).then((answer) => {
        if (answer < 0) return;
        if (answer === 0) yes();
        game.reopen();
      });
    }

    // One fewer of something carried. The last one takes its entry out of the game's list.
    function spend(list, one) {
      one.count = (one.count ?? 1) - 1;
      if (one.count <= 0) list.splice(list.indexOf(one), 1);
    }

    function create(recipe) {
      if (!hasAll(recipe.needs)) {
        game.note('the game says, in the HUD: "You lack the required items to create this."');
        return;
      }
      const made = recipe.text ?? '';
      ask(`Would you like to create ${made}?`, () => {
        for (const need of recipe.needs ?? []) pack[need.Name] = have(need.Name) - need.RequiredCount;
        pack[made] = have(made) + (recipe.count ?? 1);
        game.note(`sound: the workbench's own. "${made}" is added to the pack, which now has ${pack[made]}`);
        train(8);
        sendRows(false);
      });
    }

    function improve(item) {
      if ((item.quality ?? 0) >= (item.reach ?? 0)) {
        game.note('the game says, in the HUD: "You lack the required skill to improve this."');
        return;
      }
      if (!hasAll(item.needs)) {
        game.note('the game says, in the HUD: "You lack the required items to improve this."');
        return;
      }
      ask(`Would you like to improve ${nameOf(item)}?`, () => {
        for (const need of item.needs ?? []) pack[need.Name] = have(need.Name) - need.RequiredCount;
        const steps = item.reach - (item.quality ?? 0);
        item.quality = item.reach;
        if (item.card?.damage !== undefined) item.card.damage += steps;
        if (item.card?.armor !== undefined) item.card.armor += 2 * steps;
        game.note(`sound: the grindstone's or the workbench's own. The item is now "${nameOf(item)}"`);
        train(12);
        sendRows(false);
      });
    }

    // Alchemy's ChooseItem: the ingredient is chosen, or let go. Three at most, and none that is greyed.
    function mix(one) {
      if (mixing.includes(one)) mixing = mixing.filter((other) => other !== one);
      else if (!mixes(one)) game.note(`"${one.text}" shares no effect with what is chosen: the game leaves it`);
      else if (mixing.length >= 3) game.note('three ingredients are chosen already: the game leaves it');
      else mixing = [...mixing, one];
    }

    function brew() {
      const made = potion();
      const found = shared();
      for (const one of mixing) {
        (one.effects ?? []).forEach((name, at) => {
          if (found.includes(name) && one.known && !one.known[at]) {
            one.known[at] = true;
            game.note(`the player learns that "${one.text}" has ${name}`);
          }
        });
        spend(ingredients, one);
      }
      mixing = mixing.filter((one) => ingredients.includes(one));
      game.note(`sound: a potion is made. "${made.name === 'Unknown Potion' ? `Potion of ${found[0]}` : made.name}" is added to the pack`);
      train(15);
    }

    // Enchanting's ChooseItem: what a press does follows from what the entry is.
    function choose(entry, index) {
      const one = entry.of;
      if (entry.part === 'disenchant') {
        ask(`Disenchanting ${one.text ?? 'this item'} will destroy it. Do you want to proceed?`, () => {
          spend(gear, one);
          const learned = enchantments.find((other) => other.text === one.enchantment);
          if (learned) learned.known = true;
          else enchantments.push({ text: one.enchantment, on: one.on });
          game.note(`sound: an enchantment is learned. The player now knows ${one.enchantment}, and the item is gone`);
          train(20);
          sendRows(false);
        });
        return;
      }
      if (!entry.enabled) {
        game.note(`"${one.text}" does not go with what is chosen: the game leaves it`);
      } else if (entry.part === 'item') {
        chosen.item = chosen.item === one ? null : one;
      } else if (entry.part === 'soulGem') {
        chosen.soulGem = chosen.soulGem === one ? null : one;
        for (const effect of chosen.effects) strength.set(effect, most(effect));
      } else if (chosen.effects.includes(one)) {
        chosen.effects = chosen.effects.filter((other) => other !== one);
      } else {
        chosen.effects = [...chosen.effects, one].slice(-(data.enchantmentsAllowed ?? 1));
        strength.set(one, most(one));
        // With an item and a soul to put it in, the game asks how strong it is to be.
        if (chosen.item && chosen.soulGem) asked = one;
      }
      sendRows(false);
      select(index);
      if (asked) game.update({ slider: { max: most(asked), min: 1, value: strength.get(asked), step: 1 } });
    }

    function enchant() {
      const { item, soulGem } = chosen;
      const name = chosen.name || item.text;
      ask(`Enchant ${item.text ?? 'this item'}? The soul gem will be used up.`, () => {
        game.note(`sound: an item is enchanted. "${name}" is added to the pack: ${chosen.effects.map(worded).join(' ')}`);
        spend(gear, item);
        spend(soulGems, soulGem);
        chosen = { item: null, soulGem: null, effects: [], name: '' };
        strength.clear();
        train(25);
        sendRows(false);
      });
    }

    // Make: ChooseItem, as the movie calls it.
    function make(index) {
      const list = entries();
      if (index < 0 || index >= list.length) return;
      selected = index;
      const entry = list[index];
      if (bench === 'createObject') return create(entry.of);
      if (kind === 'recipes') return improve(entry.of);
      if (kind === 'enchanting') return choose(entry, index);
      mix(entry.of);
      sendRows(false);
      select(index);
    }

    // Category: SetSelectedCategory. What the game calls its buttons follows from it.
    function toCategory(index) {
      category = index;
      sendRows(false);
    }

    // Charge: CalculateCharge. The game works out the charge and answers its movie, which the plugin does not
    // listen to: the page hears nothing.
    function charge(value) {
      game.note(`the game works out the charge at strength ${value} and answers its own movie: the page is sent nothing`);
    }

    // Slide: SliderClose. Settled, the enchantment is that strong; backed out of, it is as it was.
    function slide(accepted, value) {
      if (asked && accepted) strength.set(asked, Math.min(most(asked), Math.max(1, value)));
      asked = null;
      sendRows(false);
      select(selected);
    }

    // Craft: CraftButtonPress, once the game has said it can.
    function craft() {
      if (!sent?.craft) return;
      if (kind === 'alchemy') brew();
      else enchant();
      sendRows(false);
      select(selected);
    }

    // Aux: AuxButtonPress. Alchemy lets go of what is chosen; enchanting asks for the item's name.
    function aux() {
      if (sent?.aux === undefined) return;
      if (kind === 'alchemy') mixing = [];
      sendRows(false);
      select(selected);
      if (kind === 'enchanting') game.update({ name: { text: chosen.name || (chosen.item?.text ?? ''), max: nameLength } });
    }

    // Rename: EndItemRename.
    function rename(named, name) {
      if (named) {
        chosen.name = name.slice(0, nameLength);
        game.note(`the enchanted item is to be called "${chosen.name}"`);
      }
      sendRows(false);
      select(selected);
    }

    // A number as std::from_chars reads one, or NaN.
    const number = (part) => (/^-?(\d+\.?\d*|\.\d+)/.test(part) ? parseFloat(part) : NaN);

    let zoomed = false;

    // "items", "select|<index>", "make|<index>", "craft", "aux", "category|<index>", "charge|<value>",
    // "slider|<1 or 0>|<value>", "rename|<1 or 0>|<name>", "previewRotate|<dx>|<dy>", "previewZoom"
    function hear(message) {
      if (message === 'items') return sendRows(true);
      if (message === 'previewZoom') {
        zoomed = !zoomed;
        return game.update({ zoomed });
      }
      if (message === 'craft') return craft();
      if (message === 'aux') return aux();
      if (message.startsWith('rename|') && message.length > 8 && message[8] === '|') return rename(message[7] === '1', message.slice(9));
      const [name, ...parts] = message.split('|');
      const numbers = parts.slice(0, 2).map(number);
      if (!numbers.length || numbers.some(Number.isNaN)) return;
      const index = Math.trunc(numbers[0]);
      if (name === 'previewRotate' && numbers.length === 2) {
        game.note(`3D preview rotated by (${Math.trunc(numbers[0])}, ${Math.trunc(numbers[1])})`);
      } else if (name === 'previewZoom' && numbers.length === 1) {
        zoomed = numbers[0] !== 0;
        game.update({ zoomed });
      } else if (name === 'select') select(index);
      else if (name === 'make') make(index);
      else if (name === 'category') toCategory(index);
      else if (name === 'charge') charge(numbers[0]);
      else if (name === 'slider' && numbers.length === 2) slide(numbers[0] !== 0, numbers[1]);
    }

    const unsaved = () => mixing.length > 0 || !!(chosen.item || chosen.soulGem || chosen.effects.length);

    return {
      // "selected" is the row the page was on before it stepped aside, or below 0 at a fresh open; "category"
      // likewise at enchanting.
      state: () => ({ selected, category }),

      // The game hears the page a turn later, as on its own thread: after the page's call has returned.
      onPage(message) {
        const timer = setTimeout(() => {
          timers.delete(timer);
          hear(message);
        });
        timers.add(timer);
      },

      // CloseMenu, as the plugin's Close calls it. At alchemy and enchanting with something chosen the game
      // asks first, and the menu stays open under its box. The stage has closed the menu by now and a stand-in
      // cannot refuse that, so the menu is opened again under the box: the page gets a 'show' the game would
      // not send, with the page hidden.
      closed() {
        for (const timer of timers) clearTimeout(timer);
        timers.clear();
        if (!leaving && unsaved()) {
          leaving = true;
          game.reopen();
          game
            .messageBox(kind === 'alchemy' ? 'Quit alchemy? The ingredients you have chosen will be let go.' : 'Quit enchanting? What you have chosen will be let go.', ['Yes', 'No'])
            .then((answer) => {
              if (answer < 0) return;
              if (answer === 0) {
                mixing = [];
                chosen = { item: null, soulGem: null, effects: [], name: '' };
                game.close();
              } else {
                leaving = false;
                game.reopen();
              }
            });
          return;
        }
        // The next open is a new menu: nothing selected, nothing chosen.
        leaving = false;
        zoomed = false;
        selected = -1;
        category = -1;
        mixing = [];
        chosen = { item: null, soulGem: null, effects: [], name: '' };
        strength.clear();
        asked = null;
      },

      events: [
        {
          id: 'itemAdded',
          label: 'Items are added to the pack: the game lists again',
          run() {
            const more = data.arrives ?? {};
            for (const [name, count] of Object.entries(more.pack ?? {})) pack[name] = have(name) + count;
            for (const [list, key] of [[ingredients, 'ingredients'], [gear, 'gear'], [soulGems, 'soulGems']]) {
              for (const one of more[key] ?? []) {
                const held = list.find((other) => other.text === one.text);
                if (held) held.count = (held.count ?? 1) + (one.count ?? 1);
                else list.push(structuredClone(one));
              }
            }
            sendRows(false);
          },
        },
        {
          id: 'skillUp',
          label: 'A skill level is gained: the game shows the selection anew',
          run() {
            skill.level += 1;
            skill.progress = 0;
            game.note(`the game says, in the HUD: "${skill.name} increased to ${skill.level}"`);
            select(selected);
          },
        },
        {
          id: 'strength',
          label: 'Enchanting: the game moves the strength it is asking for to its lowest',
          run() {
            if (!asked) {
              game.note('the game is not asking how strong: nothing is sent');
              return;
            }
            strength.set(asked, 1);
            game.update({ sliderValue: 1 });
          },
        },
      ],
    };
  },
};

// What the game adds to the name of an improved item.
const qualities = ['', 'Fine', 'Superior', 'Exquisite', 'Flawless', 'Epic', 'Legendary'];

// The most letters the game takes for an enchanted item's name.
const nameLength = 32;

// Enchanting's categories as Categories() sends them: each with its place among the game's (which counts a
// divider), a name and the filter flags of the entries that belong in it (EnchantConstructMenu::FilterFlag:
// 0x1 a weapon to enchant, 0x2 one to disenchant, 0x4 and 0x8 the same for armor, 0x10 and 0x20 a weapon's and
// an armor's enchantment, 0x40 a soul gem).
const categories = [
  { index: 0, text: 'Disenchant', flag: 0x0a },
  { index: 2, text: 'Item', flag: 0x05 },
  { index: 3, text: 'Enchantment', flag: 0x30 },
  { index: 4, text: 'Soul Gem', flag: 0x40 },
];
