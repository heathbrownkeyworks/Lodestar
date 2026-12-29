<script>
  // The crafting menu: making things from a list of recipes (forge, smelter, tanning rack, cooking pot),
  // improving what the player carries (grindstone, workbench), alchemy and enchanting. One plate at the left:
  // the categories in a column, and beside them the list. At the right, what the workbench asks of the player
  // at the top, the game's card for what is selected near the foot, and under it what a recipe needs, or what
  // is chosen for the mix or the enchantment. Between them the game shows its 3D model. At the foot, the skill
  // the work trains with its progress to the next level, the weight carried and the gold.
  // The page asks its surface for the list with 'items' when it comes up; the surface sends it again whenever
  // the game's list has changed, with the 'title' (what the player works at), the game's names for its
  // 'buttons', the 'kind' of crafting, whether the game can 'craft' what is chosen, and the player's 'skill',
  // 'carry' and 'gold'. The page sends 'select|<index>' as its selection moves (-1 for none), answered with the
  // 'card' and the 'needs' (each with Name, RequiredCount and PlayerCount) 'of' that recipe, and
  // 'make|<index>'. The game then asks whether to make it in a box of its own: the page steps aside for it and
  // comes back on the recipe it was on ('selected' in its state).
  // A forge's list may come with 'categories' ({ index, text, flag }), the materials the game files its recipes
  // under: an entry belongs in those its own 'flag' shares a bit with. The page lists them with "All" first.
  // At alchemy (kind 'alchemy') the list is the player's ingredients, each with the 'effects' the player has
  // found on it: the page lists the effects as categories. 'make|<index>' chooses an ingredient or lets it go,
  // the chosen ones come back 'picked', and 'craft' mixes them once the game says it can.
  // At enchanting (kind 'enchanting') the list comes with the game's four 'categories'. The page shows one at a
  // time and tells the game which with 'category|<index>' (kept in its state as 'category'). 'make|<index>'
  // chooses an item, an enchantment or a soul gem, or asks to take an item's enchantment off. When the game
  // wants to know how strong an enchantment is to be it sends a 'slider' ({ min, max, value, step }): the page
  // asks, tells the game each change with 'charge|<value>' and ends with 'slider|<1 settled or 0 not>|<value>'.
  // While the game can craft, the list may come with 'aux', the game's name for its other button: alchemy's
  // lets go of what is chosen, enchanting's names the item. The page sends 'aux'. For a name the game answers
  // with 'name' ({ text, max }): the page asks, and ends with 'rename|<1 named or 0 not>|<name>'.
  // The list is by name, A to Z, or with what can be used now first (C, or the pad's left stick button).
  // Enchanting starts with what can be used first so eligible items and enchantments come before ineligible ones.
  // Typing narrows the list to what has what was typed in its name (filter.svelte.js), within the category.
  // Until the game quits the page remembers, for each workbench and category, the entry it was left on and
  // the list's scroll, and for each kind of crafting the sort and the category (memory.js).
  // Everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu, figure, keyLabel, Filter, placeOf, recall, remember, bridge } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Pips from '@lodestar/ui/Pips.svelte';
  import ItemCard from '@lodestar/ui/ItemCard.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  // The key that crafts what is chosen. The pad's is 'secondary' (X).
  const craftKey = 'KeyR';
  // The key for the game's other button. The pad's is 'tertiary' (Y).
  const auxKey = 'KeyT';
  // The key that sorts the list the other way. The pad's is its left stick button.
  const sortKey = 'KeyC';
  // 3D item preview zoom toggle (and drag/scroll on the open area).
  const zoomKey = 'KeyZ';

  // No more of a recipe's needs are drawn than this: past six they stand two abreast.
  const NEEDS_SHOWN = 12;

  // How each kind of crafting heads its list when the workbench's name tells no more.
  const heads = {
    recipes: { art: 'stat-crafting', kicker: 'Working at', title: 'Workbench' },
    alchemy: { art: 'alchemy-lab', kicker: 'Mixing at', title: 'Alchemy' },
    enchanting: { art: 'enchanter', kicker: 'Enchanting at', title: 'Enchanting' },
  };
  // The workbenches the page has a painted icon for, by a word of their English name.
  const benches = [
    [/smelter/i, 'smelter'],
    [/forge|anvil/i, 'forge'],
    [/tanning/i, 'tanning-rack'],
    [/cook|oven|spit/i, 'cooking-pot'],
    [/grind|sharpen/i, 'grindstone'],
    [/workbench|armor table/i, 'workbench'],
    [/alchem/i, 'alchemy-lab'],
    [/enchant/i, 'enchanter'],
  ];

  // What each workbench asks of the player, in the line at the top of the right.
  const tasks = {
    forge: 'Choose something to forge',
    smelter: 'Choose an ore to smelt',
    'tanning-rack': 'Choose something to make of hides',
    'cooking-pot': 'Choose something to cook',
    grindstone: 'Choose a weapon to improve',
    workbench: 'Choose armor to improve',
  };
  const enchantTasks = {
    0: 'Destroy an enchanted item to learn its enchantment',
    2: 'Choose the item to enchant',
    3: 'Choose the enchantment to put on it',
    4: 'Choose the soul gem to power it',
  };

  // What a thing is by a word of its English name, for a painted icon of its own: the game tells the list
  // nothing of the kind. A name that says nothing has its workbench's icon, or its category's.
  const things = [
    [/\b(arrows?|bolts?)\b/i, 'arrow'],
    [/crossbow/i, 'crossbow'],
    [/\bbow\b/i, 'bow'],
    [/greatsword/i, 'greatsword'],
    [/battle ?axe/i, 'battleaxe'],
    [/war ?hammer/i, 'warhammer'],
    [/\b(dagger|knife)\b/i, 'dagger'],
    [/\baxe\b/i, 'war-axe'],
    [/\bmace\b/i, 'mace'],
    [/\b(sword|blade|scimitar)\b/i, 'sword'],
    [/\bstaff\b/i, 'staff'],
    [/\b(shield|buckler)\b/i, 'shield'],
    [/\bcirclet\b/i, 'circlet'],
    [/\bring\b/i, 'ring'],
    [/\b(necklace|amulet)\b/i, 'amulet'],
    [/\b(leather|hide|fur|elven|glass|scaled|chitin|forsworn|vampire|nightingale|scout|ranger)\b.*\b(pauldron|shoulder|spaulder|mantle)s?\b/i, 'armor-light-shoulders'],
    [/\b(pauldron|shoulder|spaulder|mantle)s?\b.*\b(leather|hide|fur|elven|glass|scaled|chitin)\b/i, 'armor-light-shoulders'],
    [/\b(cloth|linen|velvet|silk|mage|noble|robe|fine)\b.*\b(pauldron|shoulder|mantle|capelet)s?\b/i, 'armor-clothing-shoulders'],
    [/\b(pauldron|shoulder|spaulder|mantle|epaulet)s?\b/i, 'armor-heavy-shoulders'],
    [/\b(leather|hide|fur|elven|glass|scaled|chitin|forsworn|scout|ranger)\b.*\b(helmet|helm|hood|cap|cowl)\b/i, 'armor-light-head'],
    [/\b(cloth|linen|velvet|silk|mage|noble|fine|hat|cap|hood|cowl)\b.*\b(hood|hat|cap|cowl|bonnet)\b/i, 'armor-clothing-head'],
    [/\b(hat|cowl|hood)\b/i, 'armor-clothing-head'],
    [/\b(helmet|helm|crown|mask)\b/i, 'armor-heavy-head'],
    [/\b(leather|hide|fur|elven|glass|scaled|chitin|forsworn|scout|ranger)\b.*\b(boots|shoes|greaves)\b/i, 'armor-light-feet'],
    [/\b(shoes|slippers)\b/i, 'armor-clothing-feet'],
    [/\b(boots|greaves|sabatons)\b/i, 'armor-heavy-feet'],
    [/\b(leather|hide|fur|elven|glass|scaled|chitin|forsworn|scout|ranger)\b.*\b(gauntlets|gloves|bracers|vambraces)\b/i, 'armor-light-hands'],
    [/\bgloves\b/i, 'armor-clothing-hands'],
    [/\b(gauntlets|bracers|vambraces)\b/i, 'armor-heavy-hands'],
    [/\b(leather|hide|fur|elven|glass|scaled|chitin|forsworn|scout|ranger)\b.*\b(armor|cuirass|jerkin|vest|brigandine)\b/i, 'armor-light-body'],
    [/\b(robes?|tunic|clothes|clothing|garb|dress|shirt|doublet|vestments)\b/i, 'armor-clothing-body'],
    [/\b(armor|cuirass|plate|mail)\b/i, 'armor-heavy-body'],
    [/\bingot\b/i, 'ingot'],
    [/\bore\b/i, 'ore'],
    [/\b(leather|hide|pelt)\b/i, 'hide'],
  ];
  const thingOf = (name) => (typeof name === 'string' ? things.find(([word]) => word.test(name))?.[1] : undefined);

  // How far an improved item has been taken, by the word the game puts after its name: Fine is one step of six.
  const QUALITIES = ['fine', 'superior', 'exquisite', 'flawless', 'epic', 'legendary'];
  function qualityOf(name) {
    const word = /\s*\((Fine|Superior|Exquisite|Flawless|Epic|Legendary)\)\s*$/i.exec(name);
    return word ? { base: name.slice(0, word.index).trim() || name, level: QUALITIES.indexOf(word[1].toLowerCase()) + 1 } : { base: name, level: 0 };
  }

  // What an entry of enchanting's list is, from its filter flags.
  const parts = [
    { flag: 0x03, art: 'cat-weapons', word: 'Weapon' },
    { flag: 0x0c, art: 'cat-apparel', word: 'Apparel' },
    { flag: 0x10, art: 'enchantment', word: 'For a weapon' },
    { flag: 0x20, art: 'enchantment', word: 'For apparel' },
    { flag: 0x40, art: 'soul-gem', word: '' },
  ];
  // Enchanting's categories, by the game's number for each: its icon, and what an empty one says.
  const catArts = { 0: 'disenchant', 2: 'cat-weapons', 3: 'enchantment', 4: 'soul-gem' };
  const catNone = {
    0: 'You carry nothing with an enchantment you could learn.',
    2: 'You carry nothing that can be enchanted.',
    3: 'You know no enchantment yet. Take one off an item to learn it.',
    4: 'You carry no soul gem.',
  };
  // The flags of what is taken apart, not put together.
  const DISENCHANT = 0x0a;
  const ITEM = 0x0f; // a weapon or apparel: what the enchantment goes on

  // What a card is the card of, by the game's 'type' for it.
  const cardKinds = {
    1: { art: 'cat-apparel', word: 'Apparel' },
    2: { art: 'cat-weapons', word: 'Weapon' },
    3: { art: 'cat-misc', word: 'Misc' },
    5: { art: 'cat-food', word: 'Food' },
    6: { art: 'cat-potions', word: 'Potion' },
    8: { art: 'cat-ingredients', word: 'Ingredient' },
    12: { art: 'soul-gem', word: 'Soul gem' },
    15: { art: 'enchantment', word: 'Enchantment' },
  };

  // The skills the page has a painted icon for.
  const skillArts = { smithing: 'skill-smithing', alchemy: 'skill-alchemy', enchanting: 'skill-enchanting' };

  // The two orders of the list: by name, or what can be used now first, each by name.
  const SORTS = { name: 'A to Z', ready: 'Usable first' };

  let up = $state(false);
  let title = $state('');
  let make = $state('Make'); // what the game calls making something here
  let all = $state(null); // null until the plugin has answered; by name
  let gameCats = $state([]); // the game's categories: enchanting's four, or the materials of a forge
  let catId = $state(''); // the category shown (cats below), by its id
  let sort = $state('name');
  let at = $state(0);
  let card = $state(null); // the game's card for the selected entry
  let needs = $state(null);
  let needsTitle = $state('');
  let slider = $state(null); // { min, max, value, step } while the game asks how strong
  let naming = $state(null); // { max } while the game asks for the item's name
  let named = $state(''); // the name as typed
  let given = $state(null); // { index, name }: the name the player gave the chosen item
  let field = $state(); // where it is typed
  let aux = $state(''); // the game's name for its other button, while it has one
  let keys = $state({});
  let list = $state();
  let rail = $state(); // the column of categories
  let kind = $state('recipes'); // 'alchemy' and 'enchanting' where the player chooses things, then crafts
  let canCraft = $state(false);
  let craftLabel = $state('Craft');
  let skill = $state(null); // { name, level, progress } where the work trains a skill
  let carry = $state(null); // { weight, max }
  let gold = $state(null);
  let keep = -1; // the recipe to come back on
  let keepCat = -1; // the category to come back on, as the game numbers it
  let told = false; // does the game know the category the page is on?
  let lastKind = null; // what the last card was the card of: the next one's heading waits as that
  let pointed = null; // what the selected entry is (idOf), for finding it again as the list narrows
  let zoomed = $state(false); // 3D item preview is zoomed in
  let dragging = $state(false); // mouse drag rotating the 3D item preview
  let dragX = 0;
  let dragY = 0;
  let pendingDx = 0;
  let pendingDy = 0;
  let dragRaf = 0;
  let menu;

  const filter = new Filter({ armed: () => up && !asked && !zoomed, onchange: refilter });

  // What an entry is, for finding it again in a list the game has sent since.
  const idOf = (row) => `${row.text}`;
  const flagOf = (row) => row.flag ?? row.filterFlag ?? 0;
  const nameOf = (row) => (typeof row.text === 'string' && row.text.trim()) || 'Unnamed';

  const bench = $derived(benches.find(([word]) => word.test(title))?.[1]);
  const head = $derived({ ...(heads[kind] ?? heads.recipes), ...(bench && { art: bench }) });
  // A grindstone or a workbench: the list is what the player carries, and each can be improved some steps.
  const improving = $derived(kind === 'recipes' && (bench === 'grindstone' || bench === 'workbench' || /improve/i.test(make)));
  // At a list of recipes the count is how many one making gives.
  const yields = $derived(kind === 'recipes' && !improving);

  // The categories in the column at the left, each { id, text, art, count, test } and at enchanting the
  // game's number for it as 'index'. Enchanting's are the game's four. A forge's are its materials, an alchemy
  // lab's the effects the player has found, each with "All" first; with fewer than two there is no column.
  const cats = $derived.by(() => {
    if (!all) return [];
    const counted = (one) => ({ ...one, count: all.filter(one.test).length });
    const byFlag = (one) => (row) => (flagOf(row) & one.flag) !== 0;
    const byCustom = (one) => (row) => Array.isArray(row.cats) && row.cats.includes(one.id);
    if (kind === 'enchanting') {
      return gameCats.map((one) => counted({ id: `c${one.index}`, text: one.text, art: catArts[one.index] ?? 'cat-all', index: one.index, test: byFlag(one) }));
    }
    const effectsOf = (row) => (Array.isArray(row.effects) ? row.effects.filter((name) => typeof name === 'string' && name.trim()) : []);
    const seenIds = new Map();
    const uniqueId = (base) => {
      const n = (seenIds.get(base) ?? 0) + 1;
      seenIds.set(base, n);
      return n === 1 ? base : `${base}#${n}`;
    };
    const own =
      kind === 'alchemy'
        ? [...new Set(all.flatMap(effectsOf))].sort((a, b) => a.localeCompare(b)).map((name) => ({ id: `e:${name}`, text: name, test: (row) => effectsOf(row).includes(name) }))
        : gameCats.map((one) => {
            const label = typeof one.text === 'string' && one.text.trim() ? one.text : 'Other';
            const custom = typeof one.id === 'number' && one.flag === undefined;
            const section = typeof one.section === 'string' ? one.section.trim() : '';
            const sectionArt = typeof one.art === 'string' ? one.art : '';
            return {
              id: uniqueId(custom ? `k:${section}:${label}` : `c${one.index}`),
              text: label,
              section,
              sectionArt,
              test: custom ? byCustom(one) : byFlag(one),
            };
          });
    if (own.length < 2) return [];
    return [{ id: 'all', text: kind === 'alchemy' ? 'All ingredients' : 'All', section: '', sectionArt: '', test: () => true }, ...own].map(counted);
  });
  const catAt = $derived(Math.max(0, cats.findIndex((one) => one.id === catId)));
  const here = $derived(cats[catAt]);
  // Where the page is, for what it remembers: the workbench and the category.
  const place = $derived(`crafting/${kind}/${title}/${here?.id ?? ''}`);

  const ofCat = $derived(all && (here ? all.filter(here.test) : all));
  const usable = (row) => row.enabled !== false || !!row.picked;
  const sorted = $derived(ofCat && (sort === 'ready' ? [...ofCat.filter(usable), ...ofCat.filter((row) => !usable(row))] : ofCat));
  const rows = $derived(sorted && (filter.text.trim() ? sorted.filter((row) => filter.test(nameOf(row))) : sorted));
  const selected = $derived(rows?.[at]);
  const choosing = $derived(kind !== 'recipes');
  const chosen = $derived(choosing ? (all ?? []).filter((row) => row.picked) : []);
  const asked = $derived(!!slider || !!naming); // the game waits for an answer

  // What the player is asked to do here.
  const task = $derived(
    kind === 'alchemy'
      ? 'Combine two or three ingredients to make a potion'
      : kind === 'enchanting'
        ? (enchantTasks[here?.index] ?? 'Enchant an item, or learn an enchantment')
        : (tasks[bench] ?? (improving ? 'Choose an item to improve' : 'Choose something to make')),
  );

  // What an entry is, for its icon and the word under its name.
  function rowKind(row) {
    if (kind === 'alchemy') return { art: 'cat-ingredients', word: '' };
    if (kind === 'enchanting') {
      const part = parts.find((one) => flagOf(row) & one.flag) ?? { art: 'cat-misc', word: '' };
      return part.flag & 0x0f ? { art: thingOf(row.text) ?? part.art, word: part.word } : part;
    }
    return { art: thingOf(row.text) ?? head.art, word: '' };
  }

  // What a row of the list shows of an entry. An improved item's quality is drawn as marks, not words; what is
  // chosen is marked as a worn item is in the inventory.
  function shown(row) {
    const what = rowKind(row);
    const name = nameOf(row);
    return {
      art: what.art,
      label: improving ? qualityOf(name).base : name,
      sub: what.word,
      note: !yields && row.count > 1 ? `(${figure(row.count)})` : '',
      mark: row.picked ? 'check' : '',
      equipped: !!row.picked,
      read: !!row.read,
      find: filter.text,
    };
  }

  // The card's heading: the name the game gives what is made (a potion's, an item's new name), and what kind
  // of thing it is. Until the card is in, a recipe's heading waits as the last one's kind.
  const cardRow = $derived(selected && { text: (typeof card?.name === 'string' && card.name.trim()) || nameOf(selected) });
  const cardKind = $derived.by(() => {
    if (!selected) return null;
    const own = rowKind(selected);
    const thing = thingOf(cardRow.text);
    const told = card ? cardKinds[card.type] : kind === 'recipes' ? lastKind : kind === 'alchemy' ? cardKinds[8] : null;
    return { art: thing ?? told?.art ?? own.art, word: told?.word ?? own.word };
  });

  // What a recipe needs. Of more than can be drawn, what the player is short of comes first.
  const counted = (value) => (typeof value === 'number' && isFinite(value) ? value : 0);
  const isShort = (need) => counted(need.PlayerCount) < counted(need.RequiredCount);
  const short = $derived((needs ?? []).filter(isShort).length);
  const needsShown = $derived(!needs ? [] : needs.length > NEEDS_SHOWN ? [...needs.filter(isShort), ...needs.filter((need) => !isShort(need))].slice(0, NEEDS_SHOWN) : needs);
  const needsLeft = $derived((needs?.length ?? 0) - needsShown.length);
  const shortLeft = $derived(short - needsShown.filter(isShort).length);
  // How many times what the player carries is enough for the recipe: Infinity when it asks for nothing.
  const times = $derived(
    (needs ?? []).reduce((least, need) => {
      const wanted = counted(need.RequiredCount);
      return wanted > 0 ? Math.min(least, Math.floor(counted(need.PlayerCount) / wanted)) : least;
    }, Infinity),
  );
  const enough = $derived(short ? `${figure(short)} short` : times === Infinity ? 'Nothing needed' : times === 1 ? 'Enough for one' : `Enough for ${figure(times)}`);

  // Alchemy: the mix takes two ingredients and may take a third. Each place is filled in the order chosen.
  const mixPlaces = ['First ingredient', 'Second ingredient', 'Third, if you like'];
  const mix = $derived([...mixPlaces.map((word, place) => ({ word, row: chosen[place] })), ...chosen.slice(mixPlaces.length).map((row) => ({ word: 'And more', row }))]);

  // Enchanting: what goes into the work, each with what is chosen for it.
  const slots = $derived(
    cats
      .filter((one) => kind === 'enchanting' && (gameCats.find((game) => game.index === one.index)?.flag & DISENCHANT) === 0)
      .map((one) => ({ ...one, rows: chosen.filter(one.test) })),
  );

  const skillArt = $derived(skill ? (skillArts[skill.name.toLowerCase()] ?? 'stat-crafting') : '');

  // Tells the game what is selected: it shows what the recipe makes, and the surface answers with its card
  // and what it needs.
  function point(row = rows?.[at]) {
    card = null;
    needs = null;
    pointed = row ? idOf(row) : null;
    menu.send(`select|${row?.index ?? -1}`);
  }

  // What was typed changed: the selected entry stays selected while its name still matches, and the
  // selection goes to the first that does when it no longer does.
  function refilter() {
    if (!rows) return;
    at = Math.max(0, rows.findIndex((row) => idOf(row) === pointed));
    point();
  }

  // Where a category's list lands: its remembered row, unless Usable first is active and that row is now
  // ineligible while eligible rows sit at the top.
  function landAt(where, items) {
    const saved = placeOf(where, items, idOf);
    if (saved < 0) return 0;
    if (sort === 'ready' && items[saved] && !usable(items[saved]) && usable(items[0])) {
      remember(where, { id: idOf(items[0]), at: 0, top: 0 });
      return 0;
    }
    return saved;
  }

  // To another category. The game is told of enchanting's, which change what its buttons do.
  function toCat(id) {
    if (asked || id === here?.id) return;
    catId = id;
    if (kind === 'enchanting') menu.send(`category|${here.index}`);
    else remember(`crafting-cat/${kind}/${title}`, id);
    at = landAt(place, rows);
    point();
  }

  const turn = (by) => by && cats.length > 1 && toCat(cats[(catAt + by + cats.length) % cats.length].id);

  // The list in the other order: the selected entry stays selected, wherever it now stands.
  function resort() {
    if (asked || !rows) return;
    sort = sort === 'name' ? 'ready' : 'name';
    remember(`crafting-sort/${kind}`, sort);
    const found = rows.findIndex((row) => idOf(row) === pointed);
    at = Math.max(0, found);
    if (found < 0) point();
  }

  // The category's place in the column is kept in sight.
  $effect(() => {
    void catId;
    void cats.length;
    const shown = rail?.querySelector('[aria-current="true"]');
    if (!shown) return;
    const top = shown.offsetTop - rail.offsetTop;
    const bottom = top + shown.offsetHeight;
    if (top < rail.scrollTop) rail.scrollTop = top;
    else if (bottom > rail.scrollTop + rail.clientHeight) rail.scrollTop = bottom - rail.clientHeight;
  });

  function onShow(state, bound) {
    keys = bound;
    // Taken down while the game waited for an answer: it gets "no" now.
    if (slider) menu.send(`slider|0|${slider.value}`);
    if (naming) menu.send('rename|0|');
    naming = null;
    aux = '';
    keep = state.selected ?? -1;
    keepCat = state.category ?? -1;
    told = false;
    all = null;
    card = null;
    needs = null;
    slider = null;
    canCraft = false;
    stopDrag(false);
    zoomed = false;
    catId = '';
    at = 0;
    up = true;
    menu.send('items');
  }

  function onHide() {
    stopDrag(false);
    zoomed = false;
    up = false;
    slider = null;
    naming = null;
    canCraft = false;
  }

  function flushDrag() {
    dragRaf = 0;
    const dx = Math.round(pendingDx);
    const dy = Math.round(pendingDy);
    pendingDx -= dx;
    pendingDy -= dy;
    if ((dx !== 0 || dy !== 0) && up && selected) {
      menu.send(`previewRotate|${dx}|${dy}`);
    }
  }

  function onDragMove(event) {
    if (!dragging) return;
    pendingDx += event.clientX - dragX;
    pendingDy += event.clientY - dragY;
    dragX = event.clientX;
    dragY = event.clientY;
    if (!dragRaf) dragRaf = requestAnimationFrame(flushDrag);
  }

  function stopDrag(flush = true) {
    if (dragRaf) {
      cancelAnimationFrame(dragRaf);
      dragRaf = 0;
    }
    if (flush && dragging) flushDrag();
    pendingDx = 0;
    pendingDy = 0;
    if (!dragging) return;
    dragging = false;
    window.removeEventListener('mousemove', onDragMove);
    window.removeEventListener('mouseup', stopDrag);
    window.removeEventListener('blur', stopDrag);
  }

  function startDrag(event) {
    if (!up || !selected || asked) return;
    if (event.button === 2 && zoomed) {
      event.preventDefault();
      setZoom(false);
      return;
    }
    if (event.button !== 0) return;
    event.preventDefault();
    dragging = true;
    dragX = event.clientX;
    dragY = event.clientY;
    pendingDx = 0;
    pendingDy = 0;
    window.addEventListener('mousemove', onDragMove);
    window.addEventListener('mouseup', stopDrag);
    window.addEventListener('blur', stopDrag);
  }

  function onPreviewWheel(event) {
    if (!up || !selected || asked || !event.deltaY) return;
    event.preventDefault();
    setZoom(event.deltaY < 0);
  }

  function setZoom(next) {
    if (!up || !selected || asked) return;
    if (next === zoomed) return;
    menu.send(`previewZoom|${next ? 1 : 0}`);
  }

  function toggleZoom() {
    if (!up || !selected || asked) return;
    menu.send('previewZoom');
  }

  function syncEscape() {
    menu?.holdEscape(zoomed || !!slider || !!naming);
  }

  // A number the game sent, or null.
  const numberOr = (value) => (typeof value === 'number' && isFinite(value) ? value : null);

  function onUpdate(message) {
    if (message.items) {
      const first = !all;
      const prevKind = kind;
      const keepIndex = keep;
      const prevRow = !first && keepIndex < 0 ? selected : null;
      const prevId = prevRow ? idOf(prevRow) : null;
      const prevNth = prevRow && rows ? rows.slice(0, at).filter((row) => idOf(row) === prevId).length : 0;
      keep = -1;
      title = message.title ?? '';
      kind = message.kind ?? 'recipes';
      canCraft = !!message.craft;
      const named = message.buttons?.[0];
      make = named && !named.startsWith('$') ? named : kind === 'recipes' ? 'Make' : 'Choose';
      const crafts = message.buttons?.[3];
      craftLabel = crafts && !crafts.startsWith('$') ? crafts : 'Craft';
      aux = !message.aux ? '' : message.aux.startsWith('$') ? 'Other' : message.aux;
      const trained = message.skill;
      skill =
        trained && typeof trained.name === 'string' && trained.name.trim() && numberOr(trained.level) !== null
          ? { name: trained.name.trim(), level: Math.floor(trained.level), progress: Math.min(1, Math.max(0, numberOr(trained.progress) ?? 0)) }
          : null;
      carry = numberOr(message.carry?.weight) !== null && numberOr(message.carry?.max) !== null ? { weight: message.carry.weight, max: message.carry.max } : null;
      gold = numberOr(message.gold);
      gameCats = Array.isArray(message.categories) ? message.categories : [];
      const textOf = (row) => (typeof row.text === 'string' ? row.text : '');
      all = [...message.items].sort((a, b) => textOf(a).localeCompare(textOf(b)) || a.index - b.index);
      if (first || kind !== prevKind) {
        const savedSort = recall(`crafting-sort/${kind}`);
        sort = savedSort === 'ready' || savedSort === 'name' ? savedSort : kind === 'enchanting' ? 'ready' : 'name';
      }
      if (first) {
        // Back on the category the game kept, or the one the page was left on at this workbench.
        catId = kind === 'enchanting' ? `c${keepCat}` : (recall(`crafting-cat/${kind}/${title}`) ?? 'all');
      }
      keepCat = -1;
      // A category that is gone: the first.
      if (cats.length && !cats.some((one) => one.id === catId)) catId = cats[0].id;
      if (given && !all.some((row) => row.index === given.index && row.picked)) given = null;
      let found = -1;
      if (keepIndex >= 0) {
        found = rows.findIndex((row) => row.index === keepIndex);
      } else if (prevId !== null) {
        let seen = 0;
        for (let i = 0; i < rows.length; i += 1) {
          if (idOf(rows[i]) === prevId) {
            found = i;
            if (seen === prevNth) break;
            seen += 1;
          }
        }
      }
      // Come back to: the recipe the game kept, or the same item identity after a craft, or where left.
      at = found >= 0 ? found : first ? landAt(place, rows) : Math.min(at, Math.max(0, rows.length - 1));
      if (kind === 'enchanting' && here && !told) {
        told = true;
        menu.send(`category|${here.index}`);
      }
      point();
    } else if (message.slider) {
      slider = message.slider;
      menu.holdEscape(true);
    } else if (message.sliderValue !== undefined) {
      if (slider) slider = { ...slider, value: message.sliderValue };
    } else if (message.name) {
      named = message.name.text ?? '';
      naming = { max: message.name.max || 0 };
      menu.holdEscape(true);
    } else if (typeof message.zoomed === 'boolean') {
      zoomed = message.zoomed;
      syncEscape();
    } else if (message.of !== selected?.index) {
      return;
    } else if (message.card) {
      card = message.card;
      if (cardKinds[card.type]) lastKind = cardKinds[card.type];
    } else if (message.needs) {
      needs = message.needs;
      needsTitle = message.needsTitle ?? '';
    }
  }

  // The game answers for itself when the player lacks what the recipe needs.
  const pick = (row) => !asked && menu.send(`make|${row.index}`);

  const craft = () => canCraft && !asked && menu.send('craft');

  const other = () => aux && !asked && menu.send('aux');

  // The strength the game asked for.
  function strength(value) {
    if (value === slider.value) return;
    slider = { ...slider, value };
    menu.send(`charge|${value}`);
  }

  // A step up or down.
  const slide = (by) => strength(Math.min(slider.max, Math.max(slider.min, slider.value + by * (slider.step || 1))));

  function settle(yes) {
    menu.send(`slider|${yes ? 1 : 0}|${slider.value}`);
    slider = null;
    menu.holdEscape(false);
  }

  function name(yes) {
    const typedIn = field;
    menu.send(`rename|${yes ? 1 : 0}|${yes ? named : ''}`);
    if (yes) {
      const item = chosen.find((row) => flagOf(row) & ITEM);
      given = item && named.trim() ? { index: item.index, name: named } : null;
    }
    naming = null;
    // The keys are the page's again.
    typedIn?.blur();
    menu.holdEscape(false);
  }

  function onKey(event) {
    if (!up || asked) return;
    if (zoomed) {
      if (event.repeat) return;
      if (event.code === zoomKey) {
        event.preventDefault();
        setZoom(false);
      }
      return;
    }
    // PageUp and PageDown: a window of rows at a time, to the list's ends and no further.
    if (event.code === 'PageUp' || event.code === 'PageDown') return void list?.act(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    if (event.repeat || filter.typing) return;
    if (event.code === craftKey) craft();
    else if (event.code === auxKey) other();
    else if (event.code === sortKey) resort();
    else if (event.code === zoomKey && selected) toggleZoom();
  }

  // The pad's left stick button sorts the list; right stick button / Back toggles 3D item zoom.
  function onPad(input) {
    if (!up || asked || filter.typing) return false;
    if (zoomed) {
      if (input.control === 'rightThumb' || input.control === 'back') {
        if (input.phase === 'press') setZoom(false);
        return true;
      }
      return false;
    }
    if ((input.control === 'rightThumb' || input.control === 'back') && selected) {
      if (input.phase === 'press') toggleZoom();
      return true;
    }
    if (input.control !== 'leftThumb') return false;
    if (input.phase === 'press') resort();
    return true;
  }

  function onAction(action, event) {
    if (!up) return;
    if (naming) {
      if (event.repeat) return;
      if (action === 'accept') name(true);
      else if (action === 'cancel' || action === 'back') name(false);
    } else if (slider) {
      if (action === 'left' || action === 'right') slide(action === 'left' ? -1 : 1);
      else if (event.repeat) return;
      else if (action === 'accept') settle(true);
      else if (action === 'cancel' || action === 'back') settle(false);
    } else if (zoomed) {
      if (action === 'left' || action === 'right') menu.send(`previewRotate|${action === 'left' ? -24 : 24}|0`);
      else if (action === 'up' || action === 'down') menu.send(`previewRotate|0|${action === 'up' ? -24 : 24}`);
      else if (!event.repeat && (action === 'cancel' || action === 'back')) setZoom(false);
    } else if (action === 'cancel') {
      if (!event.repeat) menu.close();
    } else if (list?.act(action, event)) {
      return;
    } else if (event.repeat) {
      return;
    } else if (action === 'left' || action === 'previousTab') {
      turn(-1);
    } else if (action === 'right' || action === 'nextTab') {
      turn(1);
    } else if (action === 'secondary') {
      craft();
    } else if (action === 'tertiary') {
      other();
    } else if (action === 'accept' && selected) {
      pick(selected);
    }
  }

  // The name is typed at once, over what the game suggests.
  $effect(() => {
    if (naming && field) {
      field.focus();
      field.select();
    }
  });

  const number = (value) => (Number.isInteger(value) ? figure(value) : figure(Math.round(value * 100) / 100));

  const hints = $derived(
    zoomed
      ? [
          { keys: ['Drag', 'WASD'], pad: ['RS'], label: 'Rotate' },
          { keys: [keyLabel(zoomKey), 'Scroll'], pad: ['RS'], label: 'Zoom out', onpick: () => setZoom(false) },
          { action: 'cancel', label: 'Back', onpick: () => setZoom(false) },
        ]
      : filter.typing
        ? filter.hints()
        : naming
          ? [
              { action: 'accept', keys: ['Enter'], label: 'Name it', onpick: () => name(true) },
              { action: 'cancel', keys: ['Esc'], label: 'Back', onpick: () => name(false) },
            ]
          : slider
            ? [
                { action: ['left', 'right'], label: 'Weaker, stronger' },
                { action: 'accept', label: 'Settle', onpick: () => settle(true) },
                { action: 'cancel', label: 'Back', onpick: () => settle(false) },
              ]
            : [
                ...(selected ? [{ action: 'accept', label: make, onpick: () => pick(selected) }] : []),
                ...(canCraft ? [{ action: 'secondary', keys: [keyLabel(craftKey)], label: craftLabel, onpick: craft }] : []),
                ...(aux ? [{ action: 'tertiary', keys: [keyLabel(auxKey)], label: aux, onpick: other }] : []),
                ...(selected ? [{ keys: [keyLabel(zoomKey)], pad: ['RS'], label: 'Zoom', onpick: toggleZoom }] : []),
                ...(cats.length > 1 ? [{ action: ['left', 'right'], label: 'Category' }] : []),
                ...(rows?.length > 1 ? [{ keys: [keyLabel(sortKey)], pad: ['LS'], label: 'Sort', onpick: resort }] : []),
                ...(filter.active ? [filter.clearHint()] : []),
                { action: 'cancel', label: 'Close', onpick: () => menu.close() },
              ],
  );

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    bridge.onPad(onPad);
    return () => {
      stopDrag();
      window.removeEventListener('keydown', onKey);
    };
  });
</script>

{#if up}
  <Screen scrim={false} ambient>
    <div class="shade" class:zoomed></div>
    <div class="menu" class:zoomed>
      <div class="sheet">
        <div class="list" class:railed={cats.length > 0}>
          <Panel art={head.art} kicker={head.kicker} title={title.trim() || head.title} flush>
            {#snippet aside()}
              {#if rows}<span class="count">{figure(rows.length)}</span>{/if}
            {/snippet}
            {#if rows}
              <div class="body">
                {#if cats.length}
                  <nav class="rail" aria-label="Categories" bind:this={rail}>
                    {#each cats as one, place (one.id)}
                      {#if one.section && one.section !== cats[place - 1]?.section}
                        <div class="rail-section">
                          {#if one.sectionArt}<Art name={one.sectionArt} size={18} />{/if}
                          <span>{one.section}</span>
                        </div>
                      {/if}
                      <button class="cat" class:grouped={!!one.section} class:here={place === catAt} class:none={!one.count} aria-current={place === catAt} onclick={() => toCat(one.id)}>
                        {#if one.art}<Art name={one.art} size={30} glow={place === catAt} dim={!one.count} />{/if}
                        <span class="word">{one.text}</span>
                        <span class="many">{figure(one.count)}</span>
                      </button>
                    {/each}
                  </nav>
                {/if}
                <div class="main">
                  <FilterField {filter} count={rows.length} total={ofCat.length} />
                  <div class="heads">
                    <span class="cap what">{here && here.id !== 'all' ? here.text : 'Name'}</span>
                    {#if rows.length > 1}
                      <button class="sorted" onclick={resort} title="Sort">
                        <span class="cap">{SORTS[sort]}</span><span class="caret"></span>
                      </button>
                    {/if}
                    {#if improving}
                      <span class="cap column">Quality</span>
                    {:else if yields && rows.some((row) => row.count > 1)}
                      <span class="cap column">Makes</span>
                    {/if}
                  </div>
                  <div class="rows">
                    <List bind:this={list} items={rows} bind:selected={at} key={(row) => row.index} same={idOf} {place} onselect={(row) => point(row)} onpick={pick} label={title}>
                      {#snippet row(item, where)}
                        <Row {...shown(item)} dim={item.enabled === false} selected={where.selected}>
                          {#snippet trail()}
                            {#if improving}
                              <span class="quality"><Pips value={qualityOf(nameOf(item)).level} max={6} tone="warm" label="Quality" /></span>
                            {:else if yields && item.count > 1}
                              <span class="yield">×{figure(item.count)}</span>
                            {/if}
                          {/snippet}
                        </Row>
                      {/snippet}
                      {#snippet empty()}
                        {#if filter.text.trim() && ofCat.length}
                          <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
                        {:else}
                          <Empty
                            art={kind === 'enchanting' ? 'empty-magic' : 'empty-items'}
                            title="Nothing here."
                            note={kind === 'alchemy' ? 'You carry no ingredients.' : kind === 'enchanting' ? (catNone[here?.index] ?? '') : 'There is nothing to work on here.'}
                          />
                        {/if}
                      {/snippet}
                    </List>
                  </div>
                </div>
              </div>
            {/if}
          </Panel>
        </div>

        {#if selected}
          <!-- svelte-ignore a11y_no_static_element_interactions -->
          <div
            class="preview"
            class:dragging
            class:zoomed
            aria-label="3D item preview"
            onmousedown={startDrag}
            ondblclick={toggleZoom}
            onwheel={onPreviewWheel}
            oncontextmenu={(e) => zoomed && e.preventDefault()}
          ></div>
        {/if}

        <div class="side">
          {#if all}
            {#key task}<div class="task"><span class="rule"></span><span class="ask">{task}</span></div>{/key}
          {/if}

          {#if selected}
            <div class="card">
              {#key selected.index}
                <ItemCard {card} row={cardRow} kind={cardKind} />
              {/key}
            </div>
          {/if}

          {#if kind === 'alchemy' && all}
            <div class="bench" class:ready={canCraft}>
              <Panel tone="deep" flush>
                <div class="head">
                  <span class="cap">Mix</span>
                  {#if canCraft}<span class="state">Ready</span>{:else if chosen.length}<span class="state quiet">{figure(chosen.length)} of 3</span>{/if}
                </div>
                {#each mix as place, i (i)}
                  {#if place.row}
                    <button class="slot filled" onclick={() => pick(place.row)} title="Let it go">
                      <Art name="cat-ingredients" size={40} glow />
                      <span class="what">
                        <span class="cap">{place.word}</span>
                        <span class="name">{nameOf(place.row)}</span>
                      </span>
                    </button>
                  {:else}
                    <div class="slot">
                      <span class="socket"></span>
                      <span class="what">
                        <span class="cap">{place.word}</span>
                        <span class="name none">Not chosen</span>
                      </span>
                    </div>
                  {/if}
                {/each}
              </Panel>
            </div>
          {:else if kind === 'enchanting' && all}
            <div class="bench" class:ready={canCraft}>
              <Panel tone="deep" flush>
                <div class="head">
                  <span class="cap">Enchant</span>
                  {#if canCraft}<span class="state">Ready</span>{/if}
                </div>
                {#each slots as slot (slot.id)}
                  <button class="slot" class:filled={slot.rows.length > 0} class:here={slot.id === here?.id} onclick={() => toCat(slot.id)}>
                    <Art name={slot.art} size={40} glow={slot.rows.length > 0} dim={!slot.rows.length} />
                    <span class="what">
                      <span class="cap">{slot.text}</span>
                      {#each slot.rows as row (row.index)}
                        <span class="name">{given?.index === row.index ? given.name : nameOf(row)}</span>
                      {:else}
                        <span class="name none">None chosen</span>
                      {/each}
                    </span>
                  </button>
                {/each}
              </Panel>
            </div>
          {:else if needs?.length}
            <div class="bench">
              <Panel tone="deep" flush>
                <div class="head">
                  <span class="cap">{needsTitle || 'Needs'}</span>
                  <span class="state" class:short={short > 0}>{enough}</span>
                </div>
                <ul class="needs" class:two={needsShown.length > NEEDS_SHOWN / 2}>
                  {#each needsShown as need, i (i)}
                    <li class="need" class:short={isShort(need)}>
                      <Art name={isShort(need) ? 'objective-failed' : 'objective-done'} size={26} />
                      <span class="wants">{figure(counted(need.RequiredCount))}</span>
                      <span class="name">{need.Name}</span>
                      <span class="have">{figure(counted(need.PlayerCount))}<span class="word">carried</span></span>
                    </li>
                  {/each}
                </ul>
                {#if needsLeft > 0}
                  <div class="more">and {figure(needsLeft)} more{shortLeft > 0 ? `, ${figure(shortLeft)} of them short` : ''}</div>
                {/if}
              </Panel>
            </div>
          {/if}
        </div>
      </div>

      <div class="foot">
        <HintBar bound={keys} {hints}>
          {#snippet left()}
            {#if skill}
              <span class="skill">
                <Art name={skillArt} size={34} glow />
                <span class="trade">{skill.name}</span>
                <span class="level">{figure(skill.level)}</span>
                {#if skill.level < 100}
                  <span class="gauge"><Meter value={skill.progress} max={1} tone="warm" slim /></span>
                  <span class="level next">{figure(skill.level + 1)}</span>
                {/if}
              </span>
            {/if}
            {#if carry}
              <span class="stat" class:over={carry.weight > carry.max}><Art name="carry" size={30} glow /><span class="sum">{number(carry.weight)} / {number(carry.max)}</span></span>
            {/if}
            {#if gold !== null}
              <span class="stat"><Art name="gold" size={30} glow /><span class="sum">{figure(gold)}</span></span>
            {/if}
          {/snippet}
        </HintBar>
      </div>
    </div>

    <Dialog
      open={!!slider}
      art="enchantment"
      kicker="Enchanting"
      title="How strong?"
      buttons={[{ label: 'Settle' }, { label: 'Back', kind: 'ghost' }]}
      selected={0}
      onpick={(to) => settle(to === 0)}
      width={720}
    >
      {#if slider}
        <div class="amount">{number(slider.value)}</div>
        <div class="cap strength">Strength</div>
        <div class="slide">
          <Slider value={slider.value} min={slider.min} max={slider.max} step={slider.step || 1} onchange={strength} selected label="Strength" />
        </div>
        <div class="range">{number(slider.min)} to {number(slider.max)}</div>
      {/if}
    </Dialog>

    <Dialog
      open={!!naming}
      art="enchanted"
      kicker="Enchanting"
      title="Name the item"
      buttons={[{ label: 'Name it' }, { label: 'Back', kind: 'ghost' }]}
      selected={0}
      onpick={(to) => name(to === 0)}
      width={720}
    >
      {#if naming}
        <input class="entry" aria-label="Name" bind:this={field} bind:value={named} maxlength={naming.max || undefined} spellcheck="false" onblur={() => naming && field?.focus()} />
        {#if naming.max}<div class="range">{figure(named.length)} of {figure(naming.max)} letters</div>{/if}
      {/if}
    </Dialog>
  </Screen>
{/if}

<style>
  /* One plate at the left, the categories in a column beside the list; at the right what the workbench asks
     at the top, and at the foot the card, and under it what a recipe needs or what is chosen. The middle of
     the right is the game's: its 3D model of the selected item shows there. The world is darkened only under
     the plate, the right column and the bar at the foot. Where the plates stand and how large they are is the
     frame's, in full units (--uf); what is in them is in --u, at the UI scale. */
  .shade {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .9), rgba(var(--ls-canvas-rgb), 0) calc(var(--uf) * 230)),
      linear-gradient(90deg, rgba(var(--ls-canvas-rgb), .7), rgba(var(--ls-canvas-rgb), 0) 58%),
      linear-gradient(270deg, rgba(var(--ls-canvas-rgb), .5), rgba(var(--ls-canvas-rgb), 0) 36%);
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 56) calc(var(--uf) * 64) calc(var(--uf) * 18);
  }

  .sheet {
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
    flex: 1;
    min-height: 0;
    margin-bottom: calc(var(--uf) * 22);
  }

  .list {
    position: relative;
    z-index: 50;
    display: flex;
    align-self: stretch;
    flex: none;
    width: calc(var(--uf) * 800);
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .preview {
    flex: 1;
    align-self: stretch;
    min-width: 0;
    cursor: grab;
  }

  .preview.dragging {
    cursor: grabbing;
  }

  .preview.zoomed {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: 40;
  }

  .menu.zoomed .side {
    opacity: 0;
    pointer-events: none;
  }

  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }

  /* With a column of categories the plate is wider: the list keeps its own width beside it. */
  .list.railed {
    width: calc(var(--uf) * 960);
  }

  .list > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  .body {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  /* The categories: each a line with how many it holds, the one shown lit, with a bar at its left. */
  .rail {
    display: flex;
    flex: none;
    flex-direction: column;
    width: calc(var(--u) * 268);
    min-height: 0;
    padding: calc(var(--u) * 10) 0;
    overflow-x: hidden;
    overflow-y: auto;
    box-sizing: border-box;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .12) 12%, rgba(255, 255, 255, .12) 88%, rgba(255, 255, 255, 0)) right top / 1px 100% no-repeat,
      linear-gradient(90deg, rgba(0, 0, 0, .18), rgba(0, 0, 0, 0));
    scrollbar-width: none;
  }

  .rail::-webkit-scrollbar {
    display: none;
  }

  .cat {
    position: relative;
    display: flex;
    flex: none;
    align-items: center;
    height: calc(var(--u) * 42);
    margin: 0;
    padding: 0 calc(var(--u) * 16) 0 calc(var(--u) * 22);
    border: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-body);
    letter-spacing: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    background: transparent;
    cursor: pointer;
    transition:
      color var(--ls-t1) ease,
      background-color var(--ls-t1) ease;
  }

  .cat:hover {
    color: var(--ls-ink);
    background-color: rgba(255, 255, 255, .04);
  }

  .cat.here {
    color: var(--ls-ink);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .16), rgba(var(--ls-gold-rgb), .04) 70%, rgba(var(--ls-gold-rgb), 0));
  }

  .cat.here::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * 8);
    bottom: calc(var(--u) * 8);
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .8);
  }

  .cat.none {
    color: var(--ls-faint);
  }

  .cat :global(.art) {
    flex: none;
    margin-right: calc(var(--u) * 10);
  }

  .word {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .many {
    flex: none;
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .cat.here .many {
    color: var(--ls-gold-lit);
  }

  /* Custom keyword section heading in the category rail (CraftingCategories JSONs). */
  .rail-section {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 14) calc(var(--u) * 16) calc(var(--u) * 5) calc(var(--u) * 18);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-ink);
    opacity: .85;
    user-select: none;
  }

  .rail-section :global(.art) {
    flex: none;
    margin-right: calc(var(--u) * 7);
  }

  .rail-section span {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .cat.grouped {
    padding-left: calc(var(--u) * 28);
  }

  .main {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  /* Over the list: what it lists, and its order, which a click turns. */
  .heads {
    display: flex;
    flex: none;
    align-items: center;
    height: calc(var(--u) * 34);
    padding: 0 var(--ls-s4) 0 calc(var(--u) * 96);
    background: linear-gradient(90deg, rgba(255, 255, 255, .1), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .heads > .what {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .heads > .column {
    flex: none;
    margin-left: auto;
    padding-left: var(--ls-s4);
  }

  /* The order, beside what is listed, with a small mark between them. */
  .sorted {
    display: flex;
    flex: none;
    align-items: center;
    margin: 0 0 0 var(--ls-s4);
    padding-left: var(--ls-s4);
    background: linear-gradient(rgba(255, 255, 255, .18), rgba(255, 255, 255, .18)) left center / 1px calc(var(--u) * 12) no-repeat;
    padding-top: calc(var(--u) * 4);
    padding-bottom: calc(var(--u) * 4);
    border: 0;
    font: inherit;
    letter-spacing: inherit;
    cursor: pointer;
  }

  .sorted:hover .cap {
    color: var(--ls-ink);
  }

  .caret {
    width: 0;
    height: 0;
    margin-left: calc(var(--u) * 8);
    border-top: calc(var(--u) * 6) solid var(--ls-mute);
    border-right: calc(var(--u) * 5) solid transparent;
    border-left: calc(var(--u) * 5) solid transparent;
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  .count {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  /* At the right of a row: how many one making gives, or how far an item is improved. */
  .yield {
    flex: none;
    margin-left: var(--ls-s4);
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-body);
    color: var(--ls-gold-lit);
  }

  .quality {
    display: flex;
    flex: none;
    margin-left: var(--ls-s4);
  }

  /* The right column: what is asked at its top, and the card and the plate under it on the foot of the sheet.
     When both plates are tall the card gives way: its texts are cut short, and what a recipe needs is all
     there. */
  .side {
    display: flex;
    flex: none;
    flex-direction: column;
    align-self: stretch;
    justify-content: flex-end;
    width: calc(var(--uf) * 540);
    min-height: 0;
    animation: ls-fade var(--ls-t3) ease both;
  }

  .task {
    display: flex;
    flex: none;
    align-items: center;
    justify-content: flex-end;
    margin-bottom: auto;
    padding-bottom: var(--ls-s4);
    font-size: var(--ls-text-body);
    text-align: right;
    color: var(--ls-ink-2);
    text-shadow: 0 1px calc(var(--u) * 6) rgba(0, 0, 0, .9);
    animation: ls-fade var(--ls-t2) ease both;
  }

  .task .rule {
    flex: 1;
    max-width: calc(var(--u) * 120);
    height: 1px;
    margin-right: var(--ls-s4);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .7));
  }

  .ask {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .card {
    display: flex;
    flex: 0 1 auto;
    flex-direction: column;
    min-height: 0;
  }

  .card > :global(.itemcard) {
    flex: 0 1 auto;
    min-height: 0;
  }

  .card :global(.itemcard > .panel) {
    min-height: 0;
  }

  .bench {
    flex: none;
    margin-top: calc(var(--uf) * 14);
  }

  .head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    padding: calc(var(--u) * 18) var(--ls-s5) calc(var(--u) * 8);
  }

  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .head .cap {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .state {
    flex: none;
    margin-left: var(--ls-s4);
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-gain);
  }

  .state.short {
    color: var(--ls-loss);
  }

  .state.quiet {
    color: var(--ls-mute);
  }

  .ready .state {
    color: var(--ls-gold-lit);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-gold-rgb), .7);
  }

  /* Ready to craft: the plate's rim takes the gold. */
  .ready :global(.panel) {
    box-shadow: 0 0 calc(var(--u) * 26) rgba(var(--ls-gold-rgb), .22);
  }

  /* What a recipe needs: how many, of what, and how many the player carries; one to a line, or two abreast
     when there are many. */
  .needs {
    display: flex;
    flex-wrap: wrap;
    margin: 0;
    padding: 0 var(--ls-s5) calc(var(--u) * 16);
    list-style: none;
  }

  .need {
    display: flex;
    align-items: center;
    width: 100%;
    height: calc(var(--u) * 38);
    box-sizing: border-box;
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
    background: linear-gradient(90deg, rgba(255, 255, 255, .09), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .need:last-child {
    background: none;
  }

  .needs.two .need {
    width: 50%;
    font-size: var(--ls-text-small);
  }

  .needs.two .need:nth-child(odd) {
    padding-right: calc(var(--u) * 14);
  }

  .word {
    margin-left: .3em;
  }

  .needs.two .word {
    display: none;
  }

  .need :global(.art) {
    flex: none;
    margin-right: calc(var(--u) * 10);
  }

  .wants {
    flex: none;
    min-width: calc(var(--u) * 26);
    margin-right: calc(var(--u) * 8);
    font-family: var(--ls-font-display);
    color: var(--ls-ink);
  }

  .name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  /* A count of any length leaves the name half the line. */
  .have {
    flex: none;
    max-width: 50%;
    margin-left: calc(var(--u) * 12);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .need.short .name,
  .need.short .wants,
  .need.short .have {
    color: var(--ls-loss);
  }

  .more {
    padding: 0 var(--ls-s5) calc(var(--u) * 16);
    margin-top: calc(var(--u) * -6);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  /* What is chosen: alchemy's three places for ingredients, or at enchanting each part of the work with what is
     chosen for it. A part is also the mouse's way to its category; a chosen ingredient, the way to let it go. */
  .slot {
    display: flex;
    align-items: center;
    width: 100%;
    min-height: calc(var(--u) * 58);
    margin: 0;
    padding: calc(var(--u) * 6) var(--ls-s5);
    border: 0;
    box-sizing: border-box;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    color: var(--ls-ink);
    background: linear-gradient(90deg, rgba(255, 255, 255, .09), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left top / 100% 1px no-repeat;
  }

  button.slot {
    cursor: pointer;
    transition: background-color var(--ls-t1) ease;
  }

  button.slot:hover,
  button.slot.here {
    background-color: rgba(var(--ls-ice-rgb), .07);
  }

  .slot:last-child {
    margin-bottom: calc(var(--u) * 8);
  }

  .slot :global(.art) {
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  /* An empty place for an ingredient: a ring the size of an icon, waiting. */
  .socket {
    flex: none;
    width: calc(var(--u) * 30);
    height: calc(var(--u) * 30);
    margin: 0 calc(var(--u) * 19) 0 calc(var(--u) * 5);
    border: 1px dashed rgba(var(--ls-ice-rgb), .35);
    border-radius: 50%;
  }

  .what {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  .what .name {
    flex: none;
    font-size: var(--ls-text-body);
    line-height: 1.3;
  }

  .name.none {
    color: var(--ls-faint);
  }

  /* At the left of the foot: the skill the work trains, its level and the way to the next, then what is
     carried and the gold. */
  .skill {
    display: flex;
    align-items: center;
    margin-right: var(--ls-s6);
  }

  .trade {
    margin-left: calc(var(--u) * 8);
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .level {
    margin-left: calc(var(--u) * 12);
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 24);
    color: var(--ls-ink);
  }

  .level.next {
    margin-left: calc(var(--u) * 10);
    font-size: calc(var(--u) * 18);
    color: var(--ls-mute);
  }

  .gauge {
    width: calc(var(--u) * 190);
    margin-left: calc(var(--u) * 12);
  }

  .stat {
    display: flex;
    align-items: center;
    margin-right: var(--ls-s5);
    font-size: calc(var(--u) * 18);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .stat.over {
    color: var(--ls-loss);
  }

  .sum {
    margin-left: calc(var(--u) * 9);
    white-space: nowrap;
  }

  /* What the player is asked. */
  .amount {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-display);
    line-height: 1.1;
    text-align: center;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 24) rgba(var(--ls-ice-rgb), .45);
  }

  .strength {
    text-align: center;
  }

  .slide {
    display: flex;
    justify-content: center;
    margin: var(--ls-s4) var(--ls-s5) 0;
  }

  .slide :global(.slider) {
    width: 100%;
  }

  .range {
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-small);
    text-align: center;
    color: var(--ls-mute);
  }

  .entry {
    display: block;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 10) 0;
    border: 0;
    outline: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-heading);
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .9) 20%, rgba(var(--ls-ice-rgb), .9) 80%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .05));
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .32);
  }
</style>
