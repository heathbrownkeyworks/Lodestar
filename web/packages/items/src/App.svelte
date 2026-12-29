<script>
  // The page of every item menu (inventory, magic, container, barter, gift): the list, the selected item's
  // card, and what the menu can do with an item. Each menu has its own view of this page, and says which it
  // is each time it comes up: its name ('menu'), its 'title', and whether its items can be dropped ('drop'),
  // put in a hand ('hands'), made a favorite ('favorite'), or change hands between the player and someone or
  // something else ('transfer', with 'takeAll', and 'verbs': what that is called for an item that is not the
  // player's, then for one that is). A menu with 'sides' lists both, each item saying whether it is the
  // player's ('mine'), and the page shows one side at a time. A menu that trades sends each side's gold with
  // its list ('gold', 'theirGold'), and its items' 'value' is the price.
  // The list is shown a category at a time, from the game's filter flags (kinds.js); "All" is the whole list.
  // Every menu but magic lists its items in four columns, Name, Type, Weight and Value (columns.js), sorted by
  // name A to Z until the player sorts by another: a click on a heading, C for the next column and V to turn it
  // about, or the pad's left and right stick buttons. Each menu keeps its own sort until the game quits.
  // Of a stack of more than five the player is asked how many, as in the game's own menus; but in a menu that
  // says 'weightless' a plain press takes every one of what weighs nothing.
  // The middle of the screen is left clear for the game's 3D model of the selected item.
  // Typing narrows the list to the items whose name holds what was typed (filter.svelte.js), over every
  // category and both sides. Until the game quits the page remembers the side and category it was left on,
  // and each list's selected item and scroll (memory.js): it comes back to them when it comes up again for
  // the same menu and title, and to each category's own as it steps through them.
  // The page asks its surface for the list with 'items' when it comes up; the surface sends it again whenever
  // the game has listed its items anew. The page sends 'select|<index>' as its selection moves (-1 for none),
  // 'use|<index>|<hand>' (-1 the item's own way, 0 the right hand and 1 the left), 'drop|<index>|<count>',
  // 'favorite|<index>', 'transfer|<index>|<count>' (0 for as many as a plain press moves in the game's own
  // menu) and 'takeall'. An index is the item's place in the game's list, which does not outlast a new list:
  // after a change nothing more is sent about an item until the new list is in.
  // Everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu, keyLabel, figure, Filter, recall, remember, placeOf, bridge } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import ItemCard from '@lodestar/ui/ItemCard.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { flagsOf, kindOf, kindsOf } from './kinds.js';
  import { FIRST_SORT, nextSort, sortBy, sortRows, soundSort, turnSort, typeOf } from './columns.js';
  import Heads from './Heads.svelte';
  import { versusOf } from './versus.js';

  // What the game's equipState numbers say.
  const states = ['', 'In use', 'Left hand', 'Right hand', 'Both hands'];

  // The keys that are these menus' alone. The pad's are 'secondary' (X) to drop or take everything,
  // 'tertiary' (Y) to favorite, and the shoulders to turn to the other side.
  const dropKey = 'KeyR';
  const favoriteKey = 'KeyF';
  const sideKey = 'KeyQ';
  const handKeys = ['Digit2', 'Digit1']; // the hand the game numbers 0 (the right), then 1 (the left)
  // Weapons (41), castable spells (22, excluding powers 0x80), scrolls (23), carried torches (31), and shields.
  const isRing = (row) => Boolean(row && row.type === 26 && row.art === 'ring');
  const mpRing = (row) => Boolean(info.myPreciouses && isRing(row) && row.enabled);
  const canEquipHand = (row) => {
    if (!row || !row.enabled) return false;
    if (mpRing(row)) return true;
    if (row.type === 41 || row.type === 23 || row.type === 31) return true;
    if (row.type === 22) return !(flagsOf(row, info.sides) & 0x80);
    if (row.type === 26 && row.art === 'shield') return true;
    return false;
  };
  // The sort: the next column, and the column sorted by turned about. On the pad, the stick buttons.
  const sortKey = 'KeyC';
  const turnKey = 'KeyV';
  // 3D item preview zoom toggle (and drag/scroll on the open middle area).
  const zoomKey = 'KeyZ';
  // Follower item comparison toggle in ContainerMenu kNPCMode.
  const compareKey = 'KeyT';

  // A stack of more than this many is asked about.
  const ASK_ABOVE = 5;

  // If the game has not sent a new list this long after a change, the page asks for it.
  const ASK_MS = 400;

  // How each menu heads its list: a painted icon, and the small words over the title.
  const heads = {
    inventory: { art: 'hub-items', kicker: 'Carried' },
    magic: { art: 'hub-magic', kicker: 'Known' },
    container: { art: 'chest', kicker: 'Looting' },
    barter: { art: 'merchant', kicker: 'Trading with' },
    gift: { art: 'person', kicker: 'A gift' },
  };
  // A container, by how the game opened it ('mode').
  const modes = [heads.container, { art: 'chest', kicker: 'Stealing from' }, { art: 'pocket', kicker: 'Pickpocketing' }, { art: 'follower', kicker: 'Trading with' }];

  const noMenu = { menu: '', title: '', model: false, drop: false, hands: false, favorite: false, protectFavorites: false, readBook: false, compareTarget: '', charge: false, unlock: false, transfer: false, sides: false, takeAll: false, verbs: ['Take', 'Give'] };
  let up = $state(false);
  let info = $state(noMenu); // the menu this view is
  let all = $state(null); // null until the plugin has answered; by name
  let side = $state(0); // in a menu with two sides: 0 the other's, 1 the player's
  let compareTarget = $state('self'); // 'self' (You) | 'other' (Follower) when info.compareTarget is set
  let notice = $state('');
  let noticeTimer = 0;
  let kind = $state('all'); // the category shown
  let gold = $state(null); // { mine, theirs } in a menu that trades
  let dragonSouls = $state(null); // unspent dragon souls in the magic menu
  let chargeKeys = $state(['KeyT']); // keyboard keys bound to Inventory ChargeItem
  let charging = $state(null); // { row, currentCharge, gems, empty }: soul gem recharge picker or empty notice
  let chargeAt = $state(0); // highlighted soul gem row in the recharge picker
  let gemListEl = $state();
  let fingerSelect = $state(null); // My Precious...es finger assignment dialog
  let fingerAt = $state(0);
  let fingerListEl = $state();
  let mpModKeyDown = $state(false);
  let mpModPadDown = $state(false);
  let asking = $state(null); // { row, count }: what the player is asked about before it is sold for less than its price
  let askAt = $state(0); // the chosen answer to that
  let unlocking = $state(null); // { row, word, canSpend }: shout word unlock confirmation or no-soul notice
  let unlockAt = $state(0); // the chosen answer to that
  let amount = $state(null); // { row, what: 'drop' or 'transfer', value } while the player is asked how many
  let at = $state(0);
  let card = $state(null); // { of: index, card, equipped }: the game's card for the selected item, and what the
  // player has equipped where it would go (null: nothing to compare it with)
  let keys = $state({});
  let closeKeys = [];
  let list = $state();
  let listedAt = 0;
  let listRev = null;
  let waiting = false; // a change was sent and its new list is not in yet
  let askTimer = 0;
  let waitTimer = 0;
  let chosen = null; // what the selected item is (idOf), for finding it again as the list narrows
  let sort = $state(FIRST_SORT); // { by, way }: the columns' sort (columns.js)
  let scrolls = $state(false); // the list scrolls: the headings leave room for its bar
  let zoomed = $state(false); // 3D item preview is zoomed in
  let dragging = $state(false); // mouse drag rotating the 3D item preview
  let dragX = 0;
  let dragY = 0;
  let pendingDx = 0;
  let pendingDy = 0;
  let dragRaf = 0;
  let menu;

  const filter = new Filter({ armed: () => up && !asking && !amount && !unlocking && !charging && !fingerSelect && !zoomed, onchange: refilter });

  const onSide = $derived(all && (info.sides ? all.filter((row) => row.mine === (side === 1)) : all));
  const kinds = $derived(kindsOf(info.menu, onSide ?? [], info.sides));
  const flag = $derived(kinds.find((each) => each.id === kind)?.flag ?? 0);
  const ofKind = $derived(onSide && (flag ? onSide.filter((row) => flagsOf(row, info.sides) & flag) : onSide));
  // The magic menu lists its spells as it always has: by name, with no columns.
  const columns = $derived(info.menu !== 'magic');
  const typeOfRow = (row) => typeOf(row, flagsOf(row, info.sides));
  const sorted = $derived(ofKind && (columns ? sortRows(ofKind, sort, nameOf, typeOfRow) : ofKind));
  const rows = $derived(sorted && (filter.text.trim() ? sorted.filter((row) => filter.test(nameOf(row))) : sorted));
  const selected = $derived(rows?.[at]);
  const head = $derived.by(() => {
    // A gift is given, or taken when the items are not the player's.
    if (info.menu === 'gift' && all?.length) return { ...heads.gift, kicker: all[0].mine === false ? 'A gift from' : 'A gift for' };
    return (info.menu === 'container' ? modes[info.mode] : heads[info.menu]) ?? heads.inventory;
  });

  // What an item is, for finding it again in a list the game has sent since: its index is not kept.
  const idOf = (row) => `${row.type}|${row.text}`;

  // Where the page is, for what it remembers: the menu and whose items these are, then the side and the
  // category.
  const where = $derived(`items/${info.menu}/${info.title}`);
  const place = $derived(`${where}/${side}/${kind}`);

  // Tells the game what is selected: it shows that item's model, and the surface answers with its card.
  function point(row = rows?.[at]) {
    card = null;
    chosen = row ? idOf(row) : null;
    menu.send(`select|${row?.index ?? -1}`);
  }

  // The selection goes to the item it was left on in the list now shown, or to the first.
  function findPlace() {
    at = Math.max(0, placeOf(place, rows, idOf));
  }

  // What was typed changed: the selected item stays selected while its name still matches (without re-sending
  // select or reloading its 3D model), and the selection goes to the first that does when it no longer does.
  function refilter() {
    if (!rows) return;
    const found = rows.findIndex((row) => idOf(row) === chosen);
    at = Math.max(0, found);
    if (found < 0) point();
  }

  function onShow(state, bound) {
    keys = bound;
    info = { ...noMenu, ...state };
    // A close key that is also cancel comes as cancel, and is not answered twice.
    closeKeys = (state.closeKeys ?? []).filter((code) => !(bound?.cancel ?? []).includes(code));
    all = null;
    // Back where it was left, for the same menu and title: another's items start on their side, at "All".
    const left = recall(`items/${info.menu}/${info.title}`);
    sort = soundSort(recall(`items-sort/${info.menu}`));
    side = left?.side ?? 0;
    kind = left?.kind ?? 'all';
    compareTarget = info.compareTarget ? (side === 1 ? 'other' : 'self') : 'self';
    notice = '';
    clearTimeout(noticeTimer);
    gold = null;
    dragonSouls = null;
    chargeKeys = Array.isArray(state.chargeKeys) && state.chargeKeys.length ? state.chargeKeys : ['KeyT'];
    charging = null;
    chargeAt = 0;
    fingerSelect = null;
    fingerAt = 0;
    mpModKeyDown = false;
    mpModPadDown = false;
    asking = null;
    unlocking = null;
    amount = null;
    stopDrag(false);
    zoomed = false;
    card = null;
    at = 0;
    listRev = null;
    waiting = false;
    clearTimeout(askTimer);
    clearTimeout(waitTimer);
    up = true;
    menu.send('items');
  }

  function onHide() {
    clearTimeout(askTimer);
    clearTimeout(waitTimer);
    clearTimeout(noticeTimer);
    notice = '';
    stopDrag(false);
    zoomed = false;
    up = false;
    waiting = false;
    asking = null;
    unlocking = null;
    charging = null;
    fingerSelect = null;
    mpModKeyDown = false;
    mpModPadDown = false;
    amount = null;
  }

  function flushDrag() {
    dragRaf = 0;
    const dx = Math.round(pendingDx);
    const dy = Math.round(pendingDy);
    pendingDx -= dx;
    pendingDy -= dy;
    if ((dx !== 0 || dy !== 0) && up && info.model && selected) {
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
    if (!up || !info.model || !selected || asking || amount || unlocking || charging || fingerSelect) return;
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
    if (!up || !info.model || !selected || asking || amount || unlocking || charging || fingerSelect || !event.deltaY) return;
    event.preventDefault();
    setZoom(event.deltaY < 0);
  }

  function setZoom(next) {
    if (!up || !info.model || !selected || asking || amount || unlocking || charging || fingerSelect) return;
    if (next === zoomed) return;
    menu.send(`previewZoom|${next ? 1 : 0}`);
  }

  function toggleZoom() {
    if (!up || !info.model || !selected || asking || amount || unlocking || charging || fingerSelect) return;
    menu.send('previewZoom');
  }

  function syncEscape() {
    menu?.holdEscape(zoomed || !!asking || !!amount || !!unlocking || !!charging || !!fingerSelect);
  }

  function onUpdate(message) {
    if (message.items) {
      listedAt = performance.now();
      if (message.rev !== undefined) listRev = message.rev;
      waiting = false;
      clearTimeout(askTimer);
      clearTimeout(waitTimer);
      gold = message.theirGold === undefined ? null : { mine: message.gold, theirs: message.theirGold };
      if (typeof message.dragonSouls === 'number') dragonSouls = message.dragonSouls;
      // The selection stays where it was in the list: after a drop, on the item that moved up.
      const first = !all;
      all = [...message.items].sort((a, b) => String(a.text ?? '').localeCompare(String(b.text ?? '')) || a.index - b.index);
      // Keep open dialogs attached to the refreshed row instead of closing them mid-interaction.
      if (amount) {
        const fresh = all.find((row) => idOf(row) === idOf(amount.row) && row.mine === amount.row.mine && row.count > 0);
        if (fresh) amount = { ...amount, row: fresh, value: Math.min(amount.value, fresh.count) };
        else settle(false);
      }
      if (asking) {
        const fresh = all.find((row) => idOf(row) === idOf(asking.row) && row.mine === asking.row.mine && row.count > 0);
        if (fresh) asking = { ...asking, row: fresh };
        else {
          asking = null;
          menu.holdEscape(false);
        }
      }
      if (unlocking) {
        const fresh = all.find((row) => idOf(row) === idOf(unlocking.row));
        if (fresh) unlocking = { ...unlocking, row: fresh, canSpend: (dragonSouls ?? 0) > 0 };
        else {
          unlocking = null;
          menu.holdEscape(false);
        }
      }
      if (charging) {
        charging = null;
        syncEscape();
      }
      // A category the last of which is gone gives way to the whole list.
      if (!kinds.some((each) => each.id === kind)) kind = 'all';
      if (first) findPlace();
      else at = Math.min(at, Math.max(0, rows.length - 1));
      point();
    } else if (message.card && message.of === selected?.index) {
      card = {
        of: message.of,
        card: message.card,
        equipped: message.equipped ?? null,
        targetEquipped: message.targetEquipped ?? null,
        targetStat: typeof message.targetStat === 'number' ? message.targetStat : null,
      };
    } else if (typeof message.notice === 'string' && message.notice) {
      showNotice(message.notice);
    } else if (message.soulGems && message.soulGems.of === selected?.index) {
      if (message.soulGems.empty || !Array.isArray(message.soulGems.items) || !message.soulGems.items.length) {
        charging = { row: selected, currentCharge: Math.round(card?.card?.charge ?? 0), gems: [], empty: true };
      } else {
        charging = { row: selected, currentCharge: message.soulGems.currentCharge ?? 0, gems: message.soulGems.items, empty: false };
      }
      chargeAt = 0;
      syncEscape();
    } else if (message.fingerSelect !== undefined) {
      if (message.fingerSelect && Array.isArray(message.fingerSelect.rows)) {
        fingerSelect = message.fingerSelect;
        fingerAt = Math.min(Math.max(0, message.fingerSelect.selectedIndex ?? 0), Math.max(0, message.fingerSelect.rows.length - 1));
        waiting = false;
      } else {
        fingerSelect = null;
      }
      syncEscape();
    }
    if (typeof message.zoomed === 'boolean') {
      zoomed = message.zoomed;
      syncEscape();
    }
  }

  function showNotice(text) {
    notice = text;
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(() => (notice = ''), 2200);
  }

  // The Currently Equipped card over the selected item's (versus.js).
  const versus = $derived(
    card?.of === selected?.index && selected
      ? versusOf(card, selected, info.menu, {
          target: info.compareTarget ? compareTarget : 'self',
          targetName: info.compareTarget,
        })
      : null,
  );
  const dropBlocked = (row) => Boolean(info.protectFavorites && row?.favorite);
  const sellBlocked = (row) => Boolean(info.menu === 'barter' && info.protectFavorites && row?.mine && row?.favorite);
  const readBook = (row) => info.readBook && row?.readableBook && menu.send(`readbook|${row.index}${rev()}`);
  const toggleCompare = () => {
    if (info.compareTarget) compareTarget = compareTarget === 'other' ? 'self' : 'other';
  };

  // For a shout in the magic menu: the first known-but-locked word reported on its card, or null.
  const nextLocked = $derived.by(() => {
    if (!info.unlock || !selected || card?.of !== selected.index) return null;
    const c = card.card;
    if (!c) return null;
    for (const slot of [0, 1, 2]) {
      const dragon = typeof c[`dragonWord${slot}`] === 'string' ? c[`dragonWord${slot}`].trim() : '';
      const meaning = typeof c[`word${slot}`] === 'string' ? c[`word${slot}`].trim() : '';
      if ((dragon || meaning) && !c[`unlocked${slot}`]) return { slot, dragon, meaning };
    }
    return null;
  });

  // A change the game answers with a new list, on its own time.
  function change(message) {
    if (waiting) return;
    waiting = true;
    const sentAt = performance.now();
    menu.send(message);
    clearTimeout(askTimer);
    clearTimeout(waitTimer);
    askTimer = setTimeout(() => {
      if (up && listedAt < sentAt) menu.send('items');
    }, ASK_MS);
    waitTimer = setTimeout(() => {
      waiting = false;
    }, 1500);
  }

  const rev = () => (listRev !== null ? `@${listRev}` : '');
  const use = (row, hand = -1, finger = false) => {
    if (!row.enabled || (hand >= 0 && !info.hands)) return;
    const wantFinger = finger || (mpRing(row) && (mpModKeyDown || mpModPadDown));
    const resolvedHand = mpRing(row) && hand < 0 ? 0 : hand;
    change(`use|${row.index}|${resolvedHand}${wantFinger ? '|1' : ''}${rev()}`);
  };
  const drop = (row) => {
    if (!info.drop) return;
    if (dropBlocked(row)) {
      showNotice('Unfavorite before dropping.');
      return;
    }
    if (row.count > ASK_ABOVE) howMany(row, 'drop');
    else change(`drop|${row.index}|1${rev()}`);
  };
  const favorite = (row) => info.favorite && change(`favorite|${row.index}${rev()}`);

  function transfer(row) {
    if (!row.enabled) return;
    if (sellBlocked(row)) {
      showNotice('Unfavorite before selling.');
      return;
    }
    if (row.count > ASK_ABOVE && !(info.weightless && !row.mine && row.weight === 0)) howMany(row, 'transfer');
    else trade(row, 0);
  }

  // A merchant pays no more than the gold they have: the player is asked first. A count of 0 is a plain press.
  function trade(row, count) {
    if (gold && row.mine && row.value * (count || 1) > gold.theirs) {
      asking = { row, count };
      askAt = 0;
      menu.holdEscape(true);
    } else change(`transfer|${row.index}|${count}${rev()}`);
  }

  function answer(yes) {
    const sale = asking;
    asking = null;
    menu.holdEscape(false);
    if (yes && sale) change(`transfer|${sale.row.index}|${sale.count}${rev()}`);
  }

  function tryUnlock(row) {
    if (!nextLocked || !row || waiting) return;
    unlocking = { row, word: nextLocked, canSpend: (dragonSouls ?? 0) > 0 };
    unlockAt = 0;
    menu.holdEscape(true);
  }

  function finishUnlock(yes) {
    const current = unlocking;
    unlocking = null;
    menu.holdEscape(false);
    if (yes && current?.canSpend) change(`unlock|${current.row.index}${rev()}`);
  }

  const wordLabel = (word) => (word.dragon && word.meaning ? `${word.dragon} (${word.meaning})` : word.dragon || word.meaning);

  // For a chargeable enchanted weapon in the inventory menu: Skyrim reports current charge as 0..100%.
  const canCharge = $derived(
    Boolean(
      info.charge &&
        selected &&
        card?.of === selected.index &&
        typeof card.card?.charge === 'number' &&
        isFinite(card.card.charge) &&
        card.card.charge >= 0 &&
        card.card.charge < 100,
    ),
  );
  const selectedGem = $derived(charging && !charging.empty ? (charging.gems[chargeAt] ?? null) : null);
  const chargePreview = $derived(
    charging && selectedGem ? Math.min(100, Math.max(0, charging.currentCharge + (selectedGem.chargeAdded ?? 0))) : (charging?.currentCharge ?? 0),
  );

  function tryCharge(row) {
    if (!canCharge || !row || waiting || charging) return;
    menu.send(`charge|${row.index}${rev()}`);
  }

  function cancelCharge() {
    charging = null;
    syncEscape();
  }

  function confirmCharge(idx = chargeAt) {
    if (!charging) return;
    if (charging.empty) {
      cancelCharge();
      return;
    }
    const gem = charging.gems[idx];
    const row = charging.row;
    charging = null;
    syncEscape();
    if (gem && row) change(`recharge|${row.index}|${gem.index}${rev()}`);
  }

  function gemGainLabel(gem) {
    if (!charging) return '';
    const added = Math.max(0, gem.chargeAdded ?? 0);
    if (charging.currentCharge + added >= 100) return 'Full';
    return `+${figure(Math.round(Math.min(100 - charging.currentCharge, added)))}%`;
  }

  $effect(() => {
    if (charging && !charging.empty && gemListEl) {
      const target = gemListEl.children[chargeAt];
      if (target && typeof target.scrollIntoView === 'function') {
        target.scrollIntoView({ block: 'nearest' });
      }
    }
  });

  function confirmFinger(idx = fingerAt) {
    if (!fingerSelect) return;
    const row = fingerSelect.rows[idx];
    if (!row) return;
    menu.send(`fingerpick|${idx}|${row.target}`);
  }

  function cancelFinger() {
    if (!fingerSelect) return;
    fingerSelect = null;
    syncEscape();
    menu.send('fingercancel');
  }

  function matchesMpKey(eventCode) {
    const target = info.myPreciouses?.keyCode;
    if (!target || !eventCode) return false;
    if (eventCode === target) return true;
    if (target === 'ShiftLeft' || target === 'ShiftRight') return eventCode === 'ShiftLeft' || eventCode === 'ShiftRight';
    if (target === 'ControlLeft' || target === 'ControlRight') return eventCode === 'ControlLeft' || eventCode === 'ControlRight';
    if (target === 'AltLeft' || target === 'AltRight') return eventCode === 'AltLeft' || eventCode === 'AltRight';
    return false;
  }

  $effect(() => {
    if (fingerSelect && fingerListEl) {
      const target = fingerListEl.children[fingerAt];
      if (target && typeof target.scrollIntoView === 'function') {
        target.scrollIntoView({ block: 'nearest' });
      }
    }
  });

  // How many of a stack: the player is asked, starting from all of it.
  function howMany(row, what) {
    amount = { row, what, value: row.count };
    menu.holdEscape(true);
  }

  function step(by) {
    amount.value = Math.min(amount.row.count, Math.max(1, amount.value + by));
  }

  function settle(yes) {
    const { row, what, value } = amount;
    amount = null;
    menu.holdEscape(false);
    if (!yes) return;
    if (what === 'drop') change(`drop|${row.index}|${value}${rev()}`);
    else trade(row, value);
  }

  const verbOf = (row) => info.verbs[row.mine ? 1 : 0];
  const nameOf = (row) => String(row.text ?? '').trim() || 'Unnamed';

  const takeAll = () => info.takeAll && side === 0 && change('takeall');
  const pick = (row) => (info.transfer ? transfer(row) : use(row));

  // A click equips as the game's own menus do. The left button puts a weapon, a spell or a scroll in the right
  // hand, or in the left when it is in the right already (a second sword, or the same spell in both hands); the
  // right button puts it in the left hand. A two-handed weapon or a master spell takes both hands either way.
  // Anything else is used its own way, by either button.
  const handHeld = (row) => mpRing(row) || row.type === 41 || row.type === 23 || (row.type === 22 && kindOf(row, info.menu, info.sides).word !== 'Power');
  const clickHand = (row, button) => (!info.hands || !handHeld(row) ? -1 : mpRing(row) ? (button === 'right' ? 1 : 0) : button === 'right' || row.equipState === 3 ? 1 : 0);
  const clicked = (row) => (info.transfer ? transfer(row) : use(row, clickHand(row, 'left')));
  const rightClicked = (row) => !info.transfer && use(row, clickHand(row, 'right'));
  const second = () => (info.transfer ? takeAll() : info.drop ? selected && drop(selected) : nextLocked && tryUnlock(selected));

  function turn(to) {
    if (!info.sides || side === to) return;
    side = to;
    if (info.compareTarget) compareTarget = side === 1 ? 'other' : 'self';
    kind = 'all';
    findPlace();
    point();
  }

  function toKind(id) {
    if (id === kind) return;
    kind = id;
    findPlace();
    point();
  }

  // The list sorted anew: the selected item stays selected, wherever it now stands.
  function resort(next) {
    if (!columns) return;
    sort = next;
    remember(`items-sort/${info.menu}`, next);
    if (!rows) return;
    const found = rows.findIndex((row) => idOf(row) === chosen);
    at = Math.max(0, found);
    if (found < 0) point();
  }

  const sortNext = () => resort(nextSort(sort));
  const sortTurn = () => resort(turnSort(sort));

  // The side and category the page is on, to come back to.
  $effect(() => {
    if (info.menu) remember(where, { side, kind });
  });

  // The category before or after the one shown, round and round.
  function stepKind(by) {
    const now = kinds.findIndex((each) => each.id === kind);
    toKind(kinds[(now + by + kinds.length) % kinds.length].id);
  }

  function onKey(event) {
    if (matchesMpKey(event.code)) mpModKeyDown = true;
    if (!up || asking || amount || unlocking || charging || fingerSelect) return;
    if (zoomed) {
      if (event.repeat) return;
      if (event.code === zoomKey) {
        event.preventDefault();
        setZoom(false);
      }
      return;
    }
    if (event.code === 'PageUp' || event.code === 'PageDown') return void list?.act(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    if (event.repeat) return;
    if (closeKeys.includes(event.code)) return menu.close();
    if (event.code === dropKey) return second();
    if (event.code === sideKey) return turn(1 - side);
    if (event.code === compareKey && info.compareTarget) return toggleCompare();
    if (event.code === sortKey) return sortNext();
    if (event.code === turnKey) return sortTurn();
    if (!selected) return;
    if (event.shiftKey && (event.code === 'KeyE' || event.code === 'Enter') && info.readBook && selected.readableBook) {
      event.preventDefault();
      return readBook(selected);
    }
    if (chargeKeys.includes(event.code) && canCharge) return tryCharge(selected);
    if (event.code === zoomKey && info.model) return toggleZoom();
    const hand = handKeys.indexOf(event.code);
    if (event.code === favoriteKey) favorite(selected);
    else if (hand >= 0) use(selected, hand);
  }

  function onKeyUp(event) {
    if (matchesMpKey(event.code)) mpModKeyDown = false;
  }

  function onWindowBlur() {
    mpModKeyDown = false;
    mpModPadDown = false;
  }

  function onAction(action, event) {
    if (!up) return;
    if (amount) {
      // A held key goes through a large stack in twenty steps.
      const by = event.repeat ? Math.max(1, Math.round(amount.row.count / 20)) : 1;
      if (action === 'left' || action === 'right') step(action === 'left' ? -by : by);
      else if (event.repeat) return;
      else if (action === 'accept') settle(true);
      else if (action === 'cancel' || action === 'back') settle(false);
    } else if (asking) {
      if (event.repeat) return;
      if (action === 'left' || action === 'right') askAt = action === 'left' ? 0 : 1;
      else if (action === 'accept') answer(askAt === 0);
      else if (action === 'cancel' || action === 'back') answer(false);
    } else if (unlocking) {
      if (event.repeat) return;
      if (unlocking.canSpend && (action === 'left' || action === 'right')) unlockAt = action === 'left' ? 0 : 1;
      else if (action === 'accept') finishUnlock(unlocking.canSpend && unlockAt === 0);
      else if (action === 'cancel' || action === 'back') finishUnlock(false);
    } else if (charging) {
      if (charging.empty) {
        if (event.repeat) return;
        if (action === 'accept' || action === 'cancel' || action === 'back') cancelCharge();
      } else if (action === 'up' || action === 'down') {
        const count = charging.gems.length;
        if (count > 0) chargeAt = (chargeAt + (action === 'up' ? -1 : 1) + count) % count;
      } else if (event.repeat) {
        return;
      } else if (action === 'accept') {
        confirmCharge();
      } else if (action === 'cancel' || action === 'back') {
        cancelCharge();
      }
    } else if (fingerSelect) {
      if (action === 'up' || action === 'down') {
        const count = fingerSelect.rows.length;
        if (count > 0) fingerAt = (fingerAt + (action === 'up' ? -1 : 1) + count) % count;
      } else if (event.repeat) {
        return;
      } else if (action === 'accept') {
        confirmFinger();
      } else if (action === 'cancel' || action === 'back') {
        cancelFinger();
      }
    } else if (zoomed) {
      if (action === 'left' || action === 'right') menu.send(`previewRotate|${action === 'left' ? -24 : 24}|0`);
      else if (action === 'up' || action === 'down') menu.send(`previewRotate|0|${action === 'up' ? -24 : 24}`);
      else if (!event.repeat && (action === 'cancel' || action === 'back')) setZoom(false);
    } else if (action === 'cancel') {
      if (!event.repeat) menu.close();
    } else if (info.hands && (action === 'pageUp' || action === 'pageDown') && canEquipHand(selected)) {
      if (!event.repeat) use(selected, action === 'pageUp' ? 1 : 0);
    } else if (list?.act(action, event)) {
      return;
    } else if (event.repeat) {
      return;
    } else if (action === 'left' || action === 'right') {
      stepKind(action === 'left' ? -1 : 1);
    } else if (action === 'previousTab' || action === 'nextTab') {
      if (info.sides) turn(1 - side);
      else if (action === 'nextTab' && canCharge) tryCharge(selected);
    } else if (action === 'secondary') {
      second();
    } else if (!selected) {
      return;
    } else if (action === 'accept') {
      pick(selected);
    } else if (action === 'tertiary') {
      if (info.compareTarget) toggleCompare();
      else favorite(selected);
    }
  }

  // The pad's stick buttons sort the list; Back (View) toggles 3D item zoom (and RS click also exits zoom).
  function onPad(input) {
    if (info.myPreciouses?.padControl && input.control === info.myPreciouses.padControl) {
      if (input.phase === 'press') mpModPadDown = true;
      else if (input.phase === 'release') mpModPadDown = false;
    }
    if (!up || asking || amount || unlocking || charging || fingerSelect || filter.typing) return false;
    if (zoomed) {
      if (input.control === 'back' || input.control === 'rightThumb') {
        if (input.phase === 'press') setZoom(false);
        return true;
      }
      return false;
    }
    if (input.control === 'back' && info.model && selected) {
      if (input.phase === 'press') toggleZoom();
      return true;
    }
    if (!columns) return false;
    const does = { leftThumb: sortNext, rightThumb: sortTurn }[input.control];
    if (!does) return false;
    if (input.phase === 'press') does();
    return true;
  }

  // A number in a column, or a dash where the game gave none.
  const cell = (value) => (typeof value === 'number' && isFinite(value) ? figure(value) : '–');

  // What a row of the list shows of an item. With columns, the kind is the Type column's, and the weight and
  // the value are theirs: under the name is only whether it is worn or in hand.
  // What a row is marked with after its name, and the colour of its name: a stolen item's red is over its tint.
  const badgesOf = (row) => [
    ...(row.quest ? ['quest-marker'] : []),
    ...(row.enchantStatus === 'learnable' ? ['disenchant'] : row.enchantStatus === 'known' ? ['enchanted'] : []),
    ...(row.teachesSkill ? [row.skillArt || 'skill-up'] : []),
    ...(row.stolen ? ['stolen'] : []),
    ...(row.favorite ? ['favorite'] : []),
  ];
  const toneOf = (row) => (row.stolen ? 'stolen' : (row.tint ?? ''));

  function shown(row) {
    const what = kindOf(row, info.menu, info.sides);
    const teaches = row.teachesSkill ? `Teaches ${row.teachesSkill}` : '';
    if (columns) {
      return {
        art: what.art,
        label: nameOf(row),
        sub: [states[row.equipState], teaches].filter(Boolean).join(' · '),
        note: row.count > 1 ? `(${figure(row.count)})` : '',
        mark: row.equipState ? 'check' : '',
        equipped: row.equipState > 0,
        read: !!row.read,
        find: filter.text,
        badges: badgesOf(row),
        tone: toneOf(row),
      };
    }
    return {
      art: what.art,
      label: nameOf(row),
      sub: [what.word, states[row.equipState], teaches].filter(Boolean).join(' · '),
      note: row.count > 1 ? `(${figure(row.count)})` : '',
      mark: row.equipState ? 'check' : '',
      equipped: row.equipState > 0,
      read: !!row.read,
      find: filter.text,
      badges: badgesOf(row),
      tone: toneOf(row),
      stats: [
        ...(row.weight === undefined ? [] : [{ art: 'weight', value: figure(row.weight) }]),
        ...(row.value === undefined ? [] : [{ art: 'gold', value: figure(row.value) }]),
      ],
    };
  }

  const acceptLabel = $derived(info.transfer ? info.verbs[(info.sides ? side === 1 : selected?.mine) ? 1 : 0] : 'Use');
  const hints = $derived(
    zoomed
      ? [
          { keys: ['Drag', 'WASD'], pad: ['RS'], label: 'Rotate' },
          { keys: [keyLabel(zoomKey), 'Scroll'], pad: ['Back'], label: 'Zoom out', onpick: () => setZoom(false) },
          { action: 'cancel', label: 'Back', onpick: () => setZoom(false) },
        ]
      : filter.typing
        ? filter.hints()
        : [
            ...(selected ? [{ action: 'accept', label: sellBlocked(selected) ? 'Protected' : acceptLabel, onpick: () => pick(selected) }] : []),
            ...(info.readBook && selected?.readableBook ? [{ keys: ['Shift', 'E'], pad: [], label: 'Read', onpick: () => readBook(selected) }] : []),
            ...(info.compareTarget ? [{ keys: [keyLabel(compareKey)], pad: ['Y'], label: `Compare: ${compareTarget === 'other' ? theirs : 'You'}`, onpick: toggleCompare }] : []),
            ...(info.hands && canEquipHand(selected)
              ? [
                  { keys: ['1'], pad: ['LT'], label: 'Left hand', onpick: () => use(selected, 1) },
                  { keys: ['2'], pad: ['RT'], label: 'Right hand', onpick: () => use(selected, 0) },
                ]
              : []),
            ...(mpRing(selected) && !info.myPreciouses?.alwaysChooseFinger
              ? [
                  {
                    keys: info.myPreciouses.keyLabel ? [info.myPreciouses.keyLabel] : [],
                    pad: info.myPreciouses.padLabel ? [info.myPreciouses.padLabel] : [],
                    label: 'Finger',
                    onpick: () => use(selected, 0, true),
                  },
                ]
              : []),
            ...(info.takeAll && side === 0 ? [{ action: 'secondary', keys: [keyLabel(dropKey)], label: 'Take all', onpick: takeAll }] : []),
            ...(info.drop && selected ? [{ action: 'secondary', keys: [keyLabel(dropKey)], label: dropBlocked(selected) ? 'Protected' : 'Drop', onpick: () => drop(selected) }] : []),
            ...(canCharge ? [{ keys: [keyLabel(chargeKeys[0] ?? 'KeyT')], pad: ['RB'], label: 'Recharge', onpick: () => tryCharge(selected) }] : []),
            ...(nextLocked ? [{ action: 'secondary', keys: [keyLabel(dropKey)], label: 'Unlock', onpick: () => tryUnlock(selected) }] : []),
            ...(info.favorite && selected ? [{ action: 'tertiary', keys: [keyLabel(favoriteKey)], label: 'Favorite', onpick: () => favorite(selected) }] : []),
            ...(info.model && selected ? [{ keys: [keyLabel(zoomKey)], pad: ['Back'], label: 'Zoom', onpick: toggleZoom }] : []),
            ...(kinds.length > 1 ? [{ action: ['left', 'right'], label: 'Category' }] : []),
            ...(columns && rows?.length > 1 ? [{ keys: [keyLabel(sortKey), keyLabel(turnKey)], pad: ['LS', 'RS'], label: 'Sort', onpick: sortNext }] : []),
            ...(info.sides ? [{ keys: [keyLabel(sideKey)], pad: ['LB', 'RB'], label: side ? theirs : 'Carried', onpick: () => turn(1 - side) }] : []),
            ...(filter.active ? [filter.clearHint()] : []),
            { action: 'cancel', label: 'Close', onpick: () => menu.close() },
          ],
  );

  // The name of the other side, where there is little room for it.
  const theirs = $derived(info.title && info.title.length <= 16 ? info.title : 'Their side');
  const hasShouts = $derived(all?.some((row) => row.type === 119) ?? false);
  const purse = $derived(
    gold
      ? [{ art: 'gold', text: figure(gold.mine) }]
      : dragonSouls !== null && (dragonSouls > 0 || hasShouts)
        ? [{ art: 'dragon-soul', text: `${figure(dragonSouls)} Dragon ${dragonSouls === 1 ? 'Soul' : 'Souls'}` }]
        : [],
  );
  const verb = $derived(amount ? (amount.what === 'drop' ? 'Drop' : verbOf(amount.row)) : '');

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    window.addEventListener('keyup', onKeyUp);
    window.addEventListener('blur', onWindowBlur);
    bridge.onPad(onPad);
    return () => {
      clearTimeout(askTimer);
      clearTimeout(waitTimer);
      clearTimeout(noticeTimer);
      stopDrag();
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('blur', onWindowBlur);
    };
  });
</script>

{#if up}
  <Screen scrim={false} ambient>
    <div class="shade" class:zoomed></div>
    <div class="menu" class:zoomed>
      <div class="sheet">
        <div class="list">
          <Panel art={head.art} kicker={head.kicker} title={info.title} flush>
            {#snippet aside()}
              {#if gold}
                <span class="theirs"><span class="whose">Their gold</span><span class="sum"><Art name="gold" size={26} />{figure(gold.theirs)}</span></span>
              {:else if rows}
                <span class="count">{figure(rows.length)}</span>
              {/if}
            {/snippet}
            {#if info.sides}
              <div class="sides">
                <TabBar
                  tabs={[
                    { id: 0, label: info.title || 'Theirs', art: head.art },
                    { id: 1, label: 'Carried', art: 'hub-items' },
                  ]}
                  selected={side}
                  onselect={turn}
                  size="small"
                  keys={[]}
                  pad={[]}
                />
              </div>
            {/if}
            {#if kinds.length > 1}
              <div class="kinds">
                <TabBar tabs={kinds.map((each) => ({ id: each.id, label: each.label, art: each.art }))} selected={kind} onselect={toKind} size="small" stacked tight align="start" keys={[]} pad={[]} />
              </div>
            {/if}
            {#if rows}
              <FilterField {filter} count={rows.length} total={ofKind.length} />
              <div class="rows" class:columns>
                {#if columns}<Heads {sort} {scrolls} onsort={(id) => resort(sortBy(sort, id))} />{/if}
                <List bind:this={list} bind:scrolls items={rows} bind:selected={at} key={(row) => row.index} same={idOf} {place} onselect={(row) => point(row)} onpick={clicked} onaltpick={rightClicked} label={info.title}>
                  {#snippet row(item, here)}
                    <Row {...shown(item)} dim={!item.enabled} selected={here.selected}>
                      {#snippet trail()}
                        {#if columns}
                          <span class="cell type">{typeOfRow(item)}</span>
                          <span class="cell number weight">{cell(item.weight)}</span>
                          <span class="cell number value">{cell(item.value)}</span>
                        {/if}
                      {/snippet}
                    </Row>
                  {/snippet}
                  {#snippet empty()}
                    {#if filter.text.trim() && ofKind.length}
                      <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
                    {:else}
                      <Empty art={info.menu === 'magic' ? 'empty-magic' : info.sides && side === 0 ? 'empty-container' : 'empty-items'} title="Nothing here." />
                    {/if}
                  {/snippet}
                </List>
              </div>
            {/if}
          </Panel>
        </div>

        {#if info.model && selected}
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

        {#if selected}
          <div class="cards">
            {#if info.compareTarget}
              <div class="compare-bar" role="group" aria-label="Compare with">
                <span class="compare-label">COMPARE WITH</span>
                <button type="button" class="compare-btn" class:on={compareTarget === 'self'} onclick={() => (compareTarget = 'self')}>You</button>
                <button type="button" class="compare-btn" class:on={compareTarget === 'other'} onclick={() => (compareTarget = 'other')}>{info.compareTarget}</button>
              </div>
            {/if}
            {#if versus}
              {#key `${selected.index}-${compareTarget}`}
                <div class="card versus">
                  <ItemCard card={versus.card} row={versus.row} kind={versus.kind} gains={versus.gains} brief />
                </div>
              {/key}
            {/if}
            <div class="card">
              {#key selected.index}
                <ItemCard card={card?.of === selected.index ? card.card : null} row={selected} kind={kindOf(selected, info.menu, info.sides)} />
              {/key}
            </div>
          </div>
        {/if}
      </div>

      {#if notice}
        <div class="notice-pill" role="status">{notice}</div>
      {/if}

      <div class="foot"><HintBar bound={keys} {hints} stats={purse} /></div>
    </div>

    <Dialog
      open={!!asking}
      art="gold"
      title="Sell for less?"
      buttons={[{ label: 'Sell' }, { label: 'Keep', kind: 'ghost' }]}
      bind:selected={askAt}
      onpick={(to) => answer(to === 0)}
      width={720}
    >
      {#if asking}<div class="asked">{info.title} has only {figure(gold?.theirs)} gold. Sell {nameOf(asking.row)} for that?</div>{/if}
    </Dialog>

    <Dialog
      open={!!unlocking}
      art="dragon-soul"
      title={unlocking?.canSpend ? 'Unlock word?' : 'No dragon souls'}
      buttons={unlocking?.canSpend ? [{ label: 'Unlock' }, { label: 'Back', kind: 'ghost' }] : [{ label: 'OK' }]}
      bind:selected={unlockAt}
      onpick={(to) => finishUnlock(unlocking?.canSpend && to === 0)}
      width={720}
    >
      {#if unlocking}
        {#if unlocking.canSpend}
          <div class="asked">Spend a dragon soul to unlock {wordLabel(unlocking.word)} for {nameOf(unlocking.row)}?</div>
        {:else}
          <div class="asked">Dragon souls are required to unlock shouts.</div>
        {/if}
      {/if}
    </Dialog>

    <Dialog open={!!amount} art={amount ? kindOf(amount.row, info.menu, info.sides).art : ''} buttons={amount ? [{ label: verb }, { label: 'Back', kind: 'ghost' }] : []} selected={0} onpick={(to) => settle(to === 0)} width={720}>
      {#if amount}
        <div class="asked">{verb} how many of {nameOf(amount.row)}?</div>
        <div class="amount">{figure(amount.value)} of {figure(amount.row.count)}</div>
        <div class="slide"><Slider bind:value={amount.value} min={1} max={amount.row.count} selected label="How many" /></div>
      {/if}
    </Dialog>

    <Dialog
      open={!!charging}
      art="soul-gem"
      title={charging?.empty ? 'No filled soul gems' : `Recharge ${charging ? nameOf(charging.row) : ''}`}
      buttons={charging?.empty ? [{ label: 'OK' }] : [{ label: 'Recharge' }, { label: 'Back', kind: 'ghost' }]}
      selected={0}
      onpick={(to) => (charging?.empty ? cancelCharge() : to === 0 ? confirmCharge() : cancelCharge())}
      width={720}
    >
      {#if charging}
        {#if charging.empty}
          <div class="asked">You do not have any filled soul gems.</div>
        {:else}
          <div class="charge-meter">
            <Meter
              slim
              tone="magicka"
              label="Charge"
              text="{figure(Math.round(charging.currentCharge))}% → {figure(Math.round(chargePreview))}%"
              value={charging.currentCharge}
              was={chargePreview}
              max={100}
            />
          </div>
          <div class="gems" bind:this={gemListEl} role="listbox" aria-label="Filled soul gems">
            {#each charging.gems as gem, idx (gem.index)}
              <button
                type="button"
                class="gem"
                class:selected={idx === chargeAt}
                role="option"
                aria-selected={idx === chargeAt}
                onmouseenter={() => (chargeAt = idx)}
                onclick={() => confirmCharge(idx)}
              >
                <span class="gem-ico"><Art name="soul-gem" size={28} glow={idx === chargeAt} /></span>
                <span class="gem-name">{gem.text || 'Soul Gem'}</span>
                <span class="gem-gain">{gemGainLabel(gem)}</span>
              </button>
            {/each}
          </div>
        {/if}
      {/if}
    </Dialog>
    <Dialog
      open={!!fingerSelect}
      art="ring"
      title={fingerSelect?.title || 'Assign Ring'}
      buttons={[
        { label: fingerSelect?.rows?.[fingerAt]?.action || fingerSelect?.equipAction || 'Equip' },
        { label: fingerSelect?.cancelAction || 'Cancel', kind: 'ghost' },
      ]}
      selected={0}
      onpick={(to) => (to === 0 ? confirmFinger() : cancelFinger())}
      width={720}
    >
      {#if fingerSelect}
        {#if fingerSelect.ringName}
          <div class="asked">{fingerSelect.ringName}</div>
        {/if}
        <div class="gems finger-rows" bind:this={fingerListEl} role="listbox" aria-label={fingerSelect.fingerHeader || 'Finger'}>
          {#each fingerSelect.rows as row, idx (row.index)}
            <button
              type="button"
              class="gem"
              class:selected={idx === fingerAt}
              class:disabled={!row.enabled}
              role="option"
              aria-selected={idx === fingerAt}
              onmouseenter={() => (fingerAt = idx)}
              onclick={() => confirmFinger(idx)}
            >
              <span class="gem-ico"><Art name="ring" size={26} glow={idx === fingerAt && row.enabled} /></span>
              <span class="finger-label">{row.finger}</span>
              <span class="gem-name finger-eq">{row.equipped}</span>
              <span class="gem-gain">{row.action}</span>
            </button>
          {/each}
        </div>
      {/if}
    </Dialog>
  </Screen>
{/if}

<style>
  /* The list at the left, the card at the foot of the right, and the bar of hints. The middle is the game's:
     its 3D model of the selected item shows there. Where they stand and how large they are is the frame's, in
     full units (--uf); what is in them is in --u, at the UI scale. */
  /* The world is left bright in the middle, for the model: it is darkened only under the list, the card and
     the bar at the foot. */
  .shade {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .9), rgba(var(--ls-canvas-rgb), 0) calc(var(--uf) * 230)),
      linear-gradient(90deg, rgba(var(--ls-canvas-rgb), .66), rgba(var(--ls-canvas-rgb), 0) 52%),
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

  .menu.zoomed .cards {
    opacity: 0;
    pointer-events: none;
  }

  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }

  .list > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  .sides,
  .kinds {
    flex: none;
    padding: calc(var(--u) * 6) var(--ls-s4) 0;
  }

  /* The categories stand from the left, the first icon over the rows' icons. */
  .kinds {
    padding-left: calc(var(--u) * 29);
  }

  /* A name of any length stays in its tab. */
  .sides :global(.label) {
    max-width: calc(var(--u) * 320);
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  /* The columns' widths, which the headings (Heads.svelte) and the rows share. Name has what is left. They are
     the list's frame (--uf), as wide as the list is at any UI scale: at a larger scale a heading's word may not
     fit, and is written short. */
  .rows.columns {
    --col-type: calc(var(--uf) * 138);
    --col-number: calc(var(--uf) * 80);
  }

  .cell {
    flex: none;
    box-sizing: border-box;
    overflow: hidden;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .cell.type {
    width: var(--col-type);
    padding-left: calc(var(--u) * 12);
    color: var(--ls-mute);
  }

  /* A number stands at the right of its column, under its heading's word: the heading's arrow is past it. */
  .cell.number {
    width: var(--col-number);
    padding-right: calc(var(--u) * 18);
    text-align: right;
    font-variant-numeric: tabular-nums;
  }

  :global(.row.selected) .cell {
    color: var(--ls-ink);
  }

  /* How many there are, or what the other one has to spend. */
  .count {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  .theirs {
    display: flex;
    flex-direction: column;
    align-items: flex-end;
  }

  .whose {
    font-size: var(--ls-text-caption);
    letter-spacing: .18em;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .sum {
    display: flex;
    align-items: center;
    font-size: var(--ls-text-subhead);
    color: var(--ls-ink);
  }

  .sum :global(.art) {
    margin-right: calc(var(--u) * 8);
  }

  /* The selected item's card at the foot of the right, and over it, when there is one, the Currently Equipped
     card: the two stand as one column, the item's card where it always is. */
  .cards {
    display: flex;
    flex-direction: column;
    justify-content: flex-end;
    flex: none;
    width: calc(var(--uf) * 520);
    max-height: 100%;
    min-height: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .card {
    flex: none;
    min-height: 0;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Over the item's card, a little apart, and arriving from above it. */
  .versus {
    flex: 0 1 auto;
    display: flex;
    margin-bottom: calc(var(--uf) * 18);
    animation: versus-in var(--ls-t3) var(--ls-ease-out) both;
  }

  @keyframes versus-in {
    from {
      opacity: 0;
      transform: translateY(calc(var(--uf) * 10));
    }
  }

  /* What the player is asked. */
  .asked {
    font-size: var(--ls-text-subhead);
    line-height: 1.4;
    text-align: center;
    color: var(--ls-ink);
    overflow-wrap: break-word;
  }

  .amount {
    margin-top: var(--ls-s4);
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    text-align: center;
    color: var(--ls-ink);
  }

  .slide {
    margin: var(--ls-s4) var(--ls-s5) 0;
  }

  .charge-meter {
    margin: 0 var(--ls-s4) var(--ls-s4);
  }

  .gems {
    max-height: calc(var(--uf) * 320);
    margin: 0 var(--ls-s2);
    overflow-y: auto;
  }

  .gem {
    display: flex;
    align-items: center;
    width: 100%;
    padding: calc(var(--u) * 10) calc(var(--u) * 14);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 4);
    background: transparent;
    color: var(--ls-ink-2);
    font-family: inherit;
    font-size: var(--ls-text-body);
    text-align: left;
    cursor: pointer;
  }

  .gem + .gem {
    margin-top: calc(var(--u) * 4);
  }

  .gem.selected {
    border-color: rgba(var(--ls-ice-rgb), .42);
    background: var(--ls-wash-soft);
    color: var(--ls-ink);
  }

  .gem-ico {
    flex: none;
    display: flex;
    align-items: center;
    margin-right: calc(var(--u) * 12);
  }

  .gem-name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .gem-gain {
    flex: none;
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    font-weight: 600;
    color: var(--ls-ice);
    font-variant-numeric: tabular-nums;
  }

  .finger-rows {
    margin-top: var(--ls-s4);
  }

  .gem.disabled {
    opacity: .5;
  }

  .finger-label {
    flex: none;
    min-width: calc(var(--u) * 110);
    margin-right: calc(var(--u) * 12);
    font-weight: 600;
    color: var(--ls-ink);
  }

  .finger-eq {
    color: var(--ls-mute);
  }

  .compare-bar {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    margin-bottom: calc(var(--uf) * 10);
    padding: calc(var(--u) * 6) calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-gold-rgb), .32);
    border-radius: calc(var(--u) * 4);
    background: rgba(14, 13, 11, .82);
  }

  .compare-label {
    flex: none;
    margin-right: auto;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    color: var(--ls-mute);
  }

  .compare-btn {
    flex: 0 1 auto;
    max-width: calc(var(--u) * 180);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    height: calc(var(--u) * 26);
    padding: 0 calc(var(--u) * 10);
    border: 1px solid rgba(255, 255, 255, .14);
    border-radius: calc(var(--u) * 3);
    background: rgba(255, 255, 255, .04);
    color: var(--ls-ink-2);
    font-family: var(--ls-font);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    cursor: pointer;
  }

  .compare-btn.on {
    border-color: rgba(var(--ls-ice-rgb), .6);
    background: rgba(var(--ls-ice-rgb), .18);
    color: var(--ls-ink);
  }

  .notice-pill {
    position: absolute;
    left: 50%;
    bottom: calc(var(--uf) * 86);
    z-index: 80;
    transform: translateX(-50%);
    padding: calc(var(--u) * 8) calc(var(--u) * 18);
    border: 1px solid rgba(var(--ls-stone-ruby-rgb), .65);
    border-radius: calc(var(--u) * 4);
    background: rgba(20, 12, 12, .92);
    color: var(--ls-ink);
    font-size: var(--ls-text-small);
    pointer-events: none;
  }
</style>
