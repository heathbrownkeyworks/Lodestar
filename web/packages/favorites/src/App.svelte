<script>
  // The Favorites menu: the favorites three abreast under their tabs (everything, three kinds and the eight
  // groups), using a favorite, putting one on a hotkey, putting one in a group or taking it out, and using a
  // whole group. Under the favorites, the eight hotkeys and what is on each.
  // The page asks its surface for the list with 'favorites', when it comes up and after each change, and sends
  // 'use|<index>', 'hotkey|<index>|<key 0 to 7>', 'group|<index>|<group 0 to 7>', 'usegroup|<group 0 to 7>'
  // and, for the three settings under a group's tab that say how the group is used, 'groupset|<group 0 to
  // 7>|<what>': 0 other armor comes off or stays, 1 the hands are emptied first or not, 2 the hands are set
  // from what the player holds.
  // Typing narrows the favorites to those whose name holds what was typed (filter.svelte.js), under every tab.
  // Until the game quits the page remembers the tab it was left on, and under each tab the favorite selected
  // and the list's scroll (memory.js).
  // Everything else is the menu shell's.
  import { onMount, untrack } from 'svelte';
  import { connectMenu, figure, keyLabel, padLabel, pointerMoved, Filter, recall, remember, placeOf } from '@lodestar/ui';
  import { unit as unitPx, onUnit } from '@lodestar/ui/unit';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Hint from '@lodestar/ui/Hint.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import ItemCard from '@lodestar/ui/ItemCard.svelte';

  // The favorites stand this many abreast, at a fixed row height (--u units) so the grid virtualizes cleanly.
  const COLUMNS = 3;
  const ROW_HEIGHT = 54;
  const OVERSCAN = 2;

  // What the game's equipState numbers say.
  const states = ['', 'In use', 'Left hand', 'Right hand', 'Both hands'];

  // The key that puts the selected favorite in a group, or takes it out. The pad's is 'secondary' (X).
  const groupKey = 'KeyF';

  // The key that uses the group whose tab is up. The pad's is 'tertiary' (Y).
  const useKey = 'KeyR';

  // The keys that turn the tabs. The pad's are the shoulders.
  const tabKeys = ['KeyZ', 'KeyC'];

  // The groups are numbered as the hotkeys are not, so that neither is taken for the other.
  const numerals = ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII'];

  // What kind of thing a favorite is, for its icon and the word under its name: by the tab it is listed
  // under, which is all the game says today, or more closely by its form type (RE::FormType) when the game
  // sends one.
  const kinds = {
    gear: { art: 'equipped', word: 'Gear' },
    aid: { art: 'cat-potions', word: 'Aid' },
    magic: { art: 'cat-magic', word: 'Magic' },
  };
  const forms = {
    22: { art: 'cat-magic', word: 'Spell' },
    23: { art: 'cat-scrolls', word: 'Scroll' },
    26: { art: 'cat-apparel', word: 'Apparel' },
    30: { art: 'cat-ingredients', word: 'Ingredient' },
    31: { art: 'torch', word: 'Light' },
    41: { art: 'cat-weapons', word: 'Weapon' },
    42: { art: 'arrow', word: 'Ammunition' },
    46: { art: 'cat-potions', word: 'Potion' },
    119: { art: 'cat-shouts', word: 'Shout' },
  };
  const other = { art: 'cat-misc', word: '' };
  const whatOf = (row) => {
    const base = forms[row.type] ?? kinds[row.kind] ?? other;
    const word = row.consumableClass || base.word;
    return row.art || row.consumableClass ? { art: row.art || base.art, word } : base;
  };
  const nameOf = (row) => String(row.text ?? '').trim() || 'Unnamed';

  const tabs = [
    { id: 0, label: 'All', art: 'cat-favorites' },
    { id: 1, label: 'Gear', art: 'equipped', kind: 'gear' },
    { id: 2, label: 'Aid', art: 'cat-potions', kind: 'aid' },
    { id: 3, label: 'Magic', art: 'cat-magic', kind: 'magic' },
    ...numerals.map((label, group) => ({ id: 4 + group, label, group })),
  ];

  let up = $state(false);
  let rows = $state(null); // null until the plugin has answered
  let sets = $state([]); // how each of the eight groups is used
  let tab = $state(0);
  let at = $state(0); // the selected favorite, of those the tab shows; after them, the group's settings
  let picking = $state(false); // choosing a group for the selected favorite
  let pick = $state(0); // the group under the selection while choosing
  let notice = $state('');
  let keys = $state({});
  let closeKeys = []; // the game's Favorites key closes the menu as it opened it
  let hotkeys = $state([]); // the keys of the eight hotkeys, in order: they also name the eight groups
  let list = $state();
  let u = $state(1); // pixels to a screen unit (--u)
  let listHeight = $state(0);
  let listWidth = $state(0);
  let scrollTop = $state(0);
  let byPointer = false;
  let scrollTo = null; // the scroll in pixels the list is to be given once it is drawn, coming back to a tab
  let pointed = null; // what the selected favorite is (idOf), for finding it again as the list narrows
  let listRev = null;
  let waiting = false;
  let waitTimer = null;
  let refreshTimers = [];
  let showTooltip = $state(true);
  let card = $state(null);
  let cardOf = $state(-1);
  let cardTimer = null;
  let requestedCard = -1;
  let menu;

  function clearRefreshes() {
    for (const id of refreshTimers) clearTimeout(id);
    refreshTimers = [];
  }

  const filter = new Filter({ armed: () => up && !picking, onchange: refilter });

  const inTab = (row, t) => (t.kind ? row.kind === t.kind : t.group === undefined || row.groups.includes(t.group));
  const ofTab = $derived(rows?.filter((row) => inTab(row, tabs[tab])) ?? null);
  const shown = $derived(ofTab && (filter.text.trim() ? ofTab.filter((row) => filter.test(nameOf(row))) : ofTab));

  // What a favorite is, for finding it again in a list sent since, and where the page is, for what it
  // remembers.
  const idOf = (row) => `${row.kind}|${row.text}`;
  const place = $derived(`favorites/${tab}`);
  const selected = $derived(shown?.[at]);
  const group = $derived(tabs[tab].group); // the group whose tab is up, if one is
  const sizes = $derived(numerals.map((_, g) => rows?.filter((row) => row.groups.includes(g)).length ?? 0));
  const onKeys = $derived(numerals.map((_, key) => rows?.find((row) => row.hotkey === key)));

  // Under a group's tab, below its favorites: how the group is used. Each changes with accept.
  const options = $derived.by(() => {
    const set = sets[group];
    if (!set || !rows) return [];
    const name = (index) => rows.find((row) => row.index === index)?.text;
    const hands = [name(set.main) && `Right: ${name(set.main)}`, name(set.off) && `Left: ${name(set.off)}`].filter(Boolean);
    return [
      { what: 2, text: 'Set hands from what you hold', value: hands.join(', ') || 'In the order added' },
      { what: 0, text: 'Take off other armor', on: set.unequipArmor },
      { what: 1, text: 'Empty both hands first', on: set.unequipHands },
    ];
  });
  const count = $derived((shown?.length ?? 0) + options.length); // what the selection moves over
  const option = $derived(shown ? options[at - shown.length] : undefined); // the selected setting, if it is one

  const rowStride = $derived(Math.max(1, ROW_HEIGHT * u));
  const colWidth = $derived(listWidth > 0 ? listWidth / COLUMNS : 0);
  const totalRows = $derived(shown?.length ? Math.ceil(shown.length / COLUMNS) : 0);
  const totalHeight = $derived(totalRows * rowStride);
  const trackHeight = $derived(totalHeight > 0 ? Math.ceil(totalHeight) : 0);
  const maxScroll = $derived(listHeight > 0 && totalHeight - listHeight >= 1 ? Math.max(0, trackHeight - listHeight) : 0);
  const scroll = $derived(maxScroll > 0 && totalHeight > 0 ? { top: scrollTop / totalHeight, size: listHeight / totalHeight } : null);
  const firstRow = $derived(Math.max(0, Math.floor(scrollTop / rowStride) - OVERSCAN));
  const lastRow = $derived(Math.min(totalRows, Math.ceil((scrollTop + (listHeight || rowStride * 12)) / rowStride) + OVERSCAN));
  const firstIndex = $derived(firstRow * COLUMNS);
  const visibleRows = $derived(shown ? shown.slice(firstIndex, Math.min(shown.length, lastRow * COLUMNS)) : []);
  const light = $derived.by(() => {
    if (!selected || colWidth <= 0) return null;
    const row = Math.floor(at / COLUMNS);
    const col = at % COLUMNS;
    return {
      x: col * colWidth,
      y: row * rowStride,
      w: colWidth,
      h: rowStride,
    };
  });

  // The hand of the group whose tab is up that a favorite is, if it is one.
  function hand(row) {
    const set = sets[group];
    return row.index === set?.main ? 'Main hand' : row.index === set?.off ? 'Off hand' : '';
  }

  function onShow(state, bound) {
    keys = bound;
    closeKeys = state.closeKeys ?? [];
    hotkeys = state.hotkeys ?? [];
    rows = null;
    tab = recall('favorites')?.tab ?? 0;
    at = 0;
    scrollTop = 0;
    scrollTo = null;
    byPointer = false;
    picking = false;
    notice = '';
    listRev = null;
    waiting = false;
    showTooltip = state.showTooltip !== false;
    card = null;
    cardOf = -1;
    requestedCard = -1;
    clearTimeout(cardTimer);
    clearTimeout(waitTimer);
    clearRefreshes();
    up = true;
    menu.send('favorites');
  }

  function onHide() {
    clearTimeout(cardTimer);
    clearTimeout(waitTimer);
    clearRefreshes();
    up = false;
    picking = false;
    waiting = false;
    card = null;
    cardOf = -1;
    requestedCard = -1;
  }

  function onUpdate(message) {
    if ('showTooltip' in message) {
      showTooltip = !!message.showTooltip;
      if (!showTooltip) {
        clearTimeout(cardTimer);
        card = null;
        cardOf = -1;
        requestedCard = -1;
      }
    }
    if ('card' in message && typeof message.cardOf === 'number') {
      if (selected?.index === message.cardOf) {
        card = message.card;
        cardOf = message.cardOf;
      }
    }
    if (!message.favorites) return;
    if (message.rev !== undefined) listRev = message.rev;
    waiting = false;
    requestedCard = -1;
    clearTimeout(waitTimer);
    const first = !rows;
    rows = message.favorites;
    sets = message.sets ?? [];
    if (first) findPlace();
    else at = Math.min(at, Math.max(0, count - 1));
    if (message.full !== undefined) notice = `Group ${numerals[message.full] ?? message.full + 1} is full.`;
  }

  // The game acts on its own time, so the list is asked for again once it has had a moment, and once more in
  // case that was too soon.
  function change(message, lock = false) {
    if (lock && listRev !== null) {
      if (waiting) return;
      waiting = true;
      clearTimeout(waitTimer);
      waitTimer = setTimeout(() => { waiting = false; }, 320);
    }
    menu.send(message);
    clearRefreshes();
    refreshTimers.push(setTimeout(() => up && menu.send('favorites'), 60));
    refreshTimers.push(setTimeout(() => up && menu.send('favorites'), 300));
  }

  const rev = () => (listRev !== null ? `@${listRev}` : '');
  const use = (row) => change(`use|${row.index}${rev()}`, true);

  function toTab(to) {
    tab = (to + tabs.length) % tabs.length;
    findPlace();
    notice = '';
  }

  // The favorite the tab was left on, and its scroll, or the first.
  function findPlace() {
    at = Math.max(0, placeOf(place, shown, idOf));
    scrollTo = recall(place)?.top ?? 0;
  }

  // What was typed changed: the selected favorite stays selected while its name still matches, and the
  // selection goes to the first that does when it no longer does.
  function refilter() {
    if (!shown) return;
    at = Math.max(0, shown.findIndex((row) => idOf(row) === pointed));
  }

  // The tab the page is on, to come back to.
  $effect(() => {
    if (rows) remember('favorites', { tab });
  });

  // While a group is being chosen, Escape and the pad's B leave the choosing, not the menu.
  function choose(on) {
    picking = on;
    menu.holdEscape(on);
  }

  $effect(() => {
    if (picking && !selected) choose(false);
  });

  // In or out of a group: the plugin answers with the list.
  function toGroup(to) {
    if (selected) menu.send(`group|${selected.index}|${to}${rev()}`);
    choose(false);
  }

  // The group key over a favorite: under a group's tab it goes out of that group, elsewhere the player says
  // which group.
  function groupKeyed() {
    if (!selected) return;
    if (group !== undefined) return toGroup(group);
    pick = 0;
    choose(true);
  }

  // One of the settings of the group whose tab is up: the plugin answers with the list.
  const setGroup = (o) => menu.send(`groupset|${group}|${o.what}`);

  // Everything in the group whose tab is up, at once.
  function useGroup() {
    if (group !== undefined && shown?.length) change(`usegroup|${group}`);
  }

  // What is on a hotkey, from the strip under the list: the selection goes to it.
  function find(row) {
    if (!shown?.includes(row)) {
      if (filter.active) filter.clear();
      if (!rows?.filter((one) => inTab(one, tabs[tab])).includes(row)) tab = 0;
    }
    const target = rows?.filter((one) => inTab(one, tabs[tab])) ?? [];
    at = Math.max(0, target.indexOf(row));
  }

  // The selection steps over the favorites, three abreast, and the group's settings in a row under them. Left
  // and right go on into the next row. Up from the top and down from the foot come round, but not for a held
  // key.
  function move(action, repeat) {
    const n = shown?.length ?? 0;
    if (!count) return;
    if (action === 'left') return void (at = Math.max(0, at - 1));
    if (action === 'right') return void (at = Math.min(count - 1, at + 1));
    const down = action === 'down';
    const last = (column) => Math.min(n - 1, Math.floor((n - 1) / COLUMNS) * COLUMNS + column);
    if (at >= n) {
      if (n && !repeat) at = down ? Math.min(at - n, n - 1) : last(at - n);
      return;
    }
    const column = at % COLUMNS;
    const to = at + (down ? COLUMNS : -COLUMNS);
    if (to >= 0 && to < n) at = to;
    else if (down && Math.floor(at / COLUMNS) < Math.floor((n - 1) / COLUMNS)) at = n - 1; // the last row is short
    else if (options.length && (down || !repeat)) at = n + Math.min(column, options.length - 1);
    else if (!repeat) at = down ? Math.min(column, n - 1) : last(column);
  }

  // PageUp and PageDown: a window of favorites at a time, to the list's ends and no further.
  function page(by) {
    const n = shown?.length ?? 0;
    const room = listHeight || list?.clientHeight || 0;
    if (!n || at >= n || !room) return;
    const windowRows = Math.max(1, Math.floor(room / rowStride) - 1);
    at = Math.max(0, Math.min(n - 1, at + by * windowRows * COLUMNS));
  }

  // The keys that are this menu's alone. The menu shell's own keys come through onAction.
  function onKey(event) {
    if (!up) return;
    if (event.code === 'PageUp' || event.code === 'PageDown') return void (picking || page(event.code === 'PageUp' ? -1 : 1));
    if (event.repeat) return;
    if (closeKeys.includes(event.code)) return menu.close();
    const digit = hotkeys.findIndex((codes) => codes.includes(event.code));
    if (picking) {
      if (digit >= 0) toGroup(digit);
      else if (event.code === groupKey) choose(false);
      return;
    }
    notice = '';
    if (tabKeys.includes(event.code)) toTab(tab + (event.code === tabKeys[0] ? -1 : 1));
    else if (event.code === groupKey) groupKeyed();
    else if (event.code === useKey) useGroup();
    else if (digit >= 0 && selected) change(`hotkey|${selected.index}|${digit}${rev()}`);
  }

  function onAction(action, event) {
    if (!up) return;
    // The pad's triggers page the list as PageUp and PageDown do: their event reads as that key's.
    if (action === 'pageUp' || action === 'pageDown') return onKey(event);
    notice = '';
    if (picking) {
      if (action === 'left' || action === 'right') {
        pick = (pick + (action === 'left' ? 7 : 1)) % 8;
      } else if (action === 'accept' && !event.repeat) {
        toGroup(pick);
      } else if (['cancel', 'back', 'secondary'].includes(action) && !event.repeat) {
        choose(false);
      }
    } else if (action === 'cancel') {
      if (!event.repeat) menu.close();
    } else if (action === 'previousTab' || action === 'nextTab') {
      toTab(tab + (action === 'previousTab' ? -1 : 1));
    } else if (['up', 'down', 'left', 'right'].includes(action)) {
      move(action, event.repeat);
    } else if (event.repeat) {
      return;
    } else if (action === 'accept') {
      if (selected) use(selected);
      else if (option) setGroup(option);
    } else if (action === 'secondary') {
      groupKeyed();
    } else if (action === 'tertiary') {
      useGroup();
    }
  }

  function measure() {
    u = unitPx();
    if (list) {
      listHeight = list.clientHeight;
      listWidth = list.clientWidth;
    }
  }

  function setScroll(next) {
    const clamped = Math.min(maxScroll, Math.max(0, Math.round(next)));
    scrollTop = clamped;
    if (list) list.scrollTop = clamped;
  }

  // Scrolls the list just far enough to have a favorite inside its window, with the row beyond it showing
  // too while there is one: the ends of the window fade.
  function show(which) {
    if (!list || !listHeight || which < 0) return;
    const row = Math.floor(which / COLUMNS);
    const y = row * rowStride;
    const h = rowStride;
    const margin = listHeight > h * 3 ? h : 0;
    if (y - margin < scrollTop) setScroll(Math.floor(y - margin));
    else if (y + h + margin > scrollTop + listHeight) setScroll(Math.ceil(y + h + margin - listHeight));
  }

  // Track container dimensions whenever .list mounts or resizes.
  $effect(() => {
    const el = list;
    if (!el) return;
    measure();
    const watch = window.ResizeObserver ? new ResizeObserver(measure) : null;
    watch?.observe(el);
    return () => watch?.disconnect();
  });

  // Fewer items or taller window than before: clamp scrollTop within range.
  $effect(() => {
    if (untrack(() => scrollTop) > maxScroll) setScroll(maxScroll);
  });

  // Keeps the selected favorite inside the list's window, with every new list too.
  $effect(() => {
    const chosen = selected ? at : -1;
    void shown;
    void listHeight;
    void rowStride;
    const el = list;
    if (!el) return;
    untrack(() => {
      if (scrollTo !== null) {
        setScroll(scrollTo);
        scrollTo = null;
      }
      if (byPointer) {
        byPointer = false;
      } else if (chosen >= 0) {
        show(chosen);
      }
      pointed = selected ? idOf(selected) : pointed;
      if (selected) remember(place, { id: idOf(selected), at, top: scrollTop });
    });
  });

  // The wheel moves the list's window, and the selection goes to the favorite that comes under the pointer.
  function wheel(event) {
    if (picking || !list || !shown?.length) return;
    setScroll(scrollTop + Math.sign(event.deltaY) * rowStride * 3);
    if (colWidth > 0) {
      const box = list.getBoundingClientRect();
      const col = Math.min(COLUMNS - 1, Math.max(0, Math.floor((event.clientX - box.left) / colWidth)));
      const row = Math.floor((event.clientY - box.top + scrollTop) / rowStride);
      const to = row * COLUMNS + col;
      if (to >= 0 && to < shown.length && to !== at) {
        byPointer = true;
        at = to;
      }
    }
    if (selected) remember(place, { id: idOf(selected), at, top: scrollTop });
  }

  const kicker = $derived(group === undefined ? 'Quick use' : `Group ${numerals[group]}`);
  const none = $derived(
    tab === 0
      ? { title: 'No favorites yet.', note: 'Mark an item or a spell as a favorite and it stands here.' }
      : group !== undefined
        ? { title: 'Nothing in this group yet.', note: 'A favorite goes into a group from any other tab.' }
        : { title: 'Nothing of this kind.', note: '' },
  );

  const hints = $derived(filter.typing ? filter.hints() : [
    ...(selected ? [{ action: 'accept', label: 'Use', onpick: () => use(selected) }] : []),
    ...(option ? [{ action: 'accept', label: 'Change', onpick: () => setGroup(option) }] : []),
    ...(selected ? [{ action: 'secondary', keys: [keyLabel(groupKey)], label: group === undefined ? 'Group' : 'Out of group', onpick: groupKeyed }] : []),
    ...(group !== undefined && shown?.length ? [{ action: 'tertiary', keys: [keyLabel(useKey)], label: 'Use group', onpick: useGroup }] : []),
    ...(selected && hotkeys.length ? [{ keys: ['1-8'], pad: [], label: 'Hotkey' }] : []),
    ...(filter.active ? [filter.clearHint()] : []),
    { action: 'cancel', label: 'Close', onpick: () => menu.close() },
  ]);

  // Fetch tooltip card for the currently selected favorite when tooltips are enabled.
  $effect(() => {
    const active = up && showTooltip;
    const item = selected;
    const idx = item?.index ?? -1;
    if (!active || idx < 0) {
      clearTimeout(cardTimer);
      untrack(() => {
        if (card !== null) card = null;
        cardOf = -1;
        requestedCard = -1;
      });
      return;
    }
    untrack(() => {
      if (idx === cardOf && idx === requestedCard) return;
      if (idx !== cardOf) card = null;
      clearTimeout(cardTimer);
      cardTimer = setTimeout(() => {
        if (up && showTooltip && selected?.index === idx) {
          requestedCard = idx;
          menu.send(`card|${idx}`);
        }
      }, 40);
    });
  });

  onMount(() => {
    measure();
    const unwatchUnit = onUnit(measure);
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    return () => {
      unwatchUnit();
      clearTimeout(cardTimer);
      clearTimeout(waitTimer);
      clearRefreshes();
      window.removeEventListener('keydown', onKey);
    };
  });
</script>

{#if up}
  <Screen ambient>
    <div class="menu">
      <div class="sheet" class:with-card={showTooltip}>
        <div class="plate" class:with-card={showTooltip}>
          <Panel art="favorite" {kicker} title="Favorites" flush>
            {#snippet aside()}
              {#if shown}<span class="count">{figure(shown.length)}</span>{/if}
            {/snippet}
            <div class="tabs">
              <div class="kinds">
                <TabBar tabs={tabs.slice(0, 4)} selected={tab} onselect={toTab} size="small" keys={[keyLabel(tabKeys[0])]} pad={['LB']} />
              </div>
              <span class="groups">Groups</span>
              <div class="sets">
                <TabBar
                  tabs={tabs.slice(4).map((t) => ({ ...t, count: sizes[t.group] || null }))}
                  selected={tab}
                  onselect={toTab}
                  size="small"
                  keys={['', keyLabel(tabKeys[1])]}
                  pad={['', 'RB']}
                />
              </div>
            </div>

            {#if shown}
              <div class="find"><FilterField {filter} count={shown.length} total={ofTab.length} /></div>
              <div class="window">
                {#if shown.length}
                  <div class="list" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999} bind:this={list} onwheel={wheel}>
                    <div class="track" style:height="{trackHeight}px">
                      {#if light}
                        <div class="light" style:width="{light.w}px" style:height="{light.h}px" style:transform="translate({light.x}px, {light.y}px)">
                          <span class="bar"></span>
                        </div>
                      {/if}
                      <div class="slice" style:transform="translateY({firstRow * rowStride}px)">
                        {#each visibleRows as row, offset (row.index)}
                          {@const i = firstIndex + offset}
                          {@const what = whatOf(row)}
                          <button
                            class="tile"
                            class:selected={at === i}
                            style:height="{rowStride}px"
                            onmousemove={(event) => {
                              if (pointerMoved(event) && at !== i) {
                                byPointer = true;
                                at = i;
                              }
                            }}
                            onclick={() => use(row)}
                          >
                            <Row
                              art={what.art}
                              artSize={40}
                              label={nameOf(row)}
                              find={filter.text}
                              sub={[what.word, states[row.equipState], hand(row)].filter(Boolean).join(' · ')}
                              mark={row.equipState ? 'check' : ''}
                              equipped={row.equipState > 0}
                              selected={at === i}
                              read={!!row.read}
                              badges={[...(row.quest ? ['quest-marker'] : []), ...(row.stolen ? ['stolen'] : [])]}
                              tone={row.stolen ? 'stolen' : (row.tint ?? '')}
                            >
                              {#snippet trail()}
                                {#each row.groups as g (g)}{#if g !== group}<span class="in">{numerals[g]}</span>{/if}{/each}
                                {#if row.hotkey >= 0}<span class="on"><KeyCap label={String(row.hotkey + 1)} /></span>{/if}
                              {/snippet}
                            </Row>
                          </button>
                        {/each}
                      </div>
                    </div>
                  </div>
                  {#if scroll}
                    <Scrollbar
                      top={scroll.top}
                      size={scroll.size}
                      onseek={(top) => {
                        setScroll(top * totalHeight);
                        if (selected) remember(place, { id: idOf(selected), at, top: scrollTop });
                      }}
                    />
                  {/if}
                {:else if filter.text.trim() && ofTab.length}
                  <div class="none"><Empty icon="search" title="No favorite is called that." note="Esc clears the filter." /></div>
                {:else}
                  <div class="none"><Empty art="empty-favorites" title={none.title} note={none.note} /></div>
                {/if}
              </div>

              {#if options.length}
                <div class="options">
                  {#each options as o, i (o.what)}
                    {@const n = shown.length + i}
                    <!-- svelte-ignore a11y_click_events_have_key_events -->
                    <div class="option" class:selected={at === n} role="button" tabindex="-1" onmousemove={(event) => pointerMoved(event) && (at = n)} onclick={() => setGroup(o)}>
                      <span class="words">
                        <span class="what">{o.text}</span>
                        {#if o.value}<span class="value">{o.value}</span>{/if}
                      </span>
                      {#if o.on !== undefined}<span class="switch"><Toggle checked={o.on} selected={at === n} label={o.text} /></span>{/if}
                    </div>
                  {/each}
                </div>
              {/if}

              <div class="keys">
                {#each onKeys as row, key (key)}
                  <button class="key" class:lit={row && row === selected} class:free={!row} disabled={!row} onclick={() => find(row)}>
                    <KeyCap label={String(key + 1)} />
                    {#if row}
                      <span class="art"><Art name={whatOf(row).art} size={30} /></span>
                      <span class="name">{nameOf(row)}</span>
                    {:else}
                      <span class="name">Free</span>
                    {/if}
                  </button>
                {/each}
              </div>
            {/if}
          </Panel>
        </div>
        {#if showTooltip}
          <div class="inspector">
            {#if selected}
              <ItemCard card={cardOf === selected.index ? card : null} row={selected} kind={whatOf(selected)} />
            {/if}
          </div>
        {/if}
      </div>

      <div class="foot">
        <HintBar bound={keys} {hints}>
          {#snippet left()}
            {#if notice}<span class="notice"><Art name="warning" size={32} glow />{notice}</span>{/if}
          {/snippet}
        </HintBar>
      </div>
    </div>

    <Dialog open={picking && !!selected} art="favorite" title="Which group?" buttons={[]} width={900}>
      {#if selected}
        <div class="asked">Group for {nameOf(selected)}</div>
        <div class="slots">
          {#each numerals as numeral, g (g)}
            <button class="slot" class:selected={pick === g} class:holds={selected.groups.includes(g)} onmouseenter={() => (pick = g)} onclick={() => toGroup(g)}>
              <span class="numeral">{numeral}</span>
              <span class="size">{selected.groups.includes(g) ? 'In it' : sizes[g] ? figure(sizes[g]) : 'Empty'}</span>
            </button>
          {/each}
        </div>
        <div class="how">
          <Hint label="In or out" keys={hotkeys.length ? ['1-8', keyLabel(keys.accept?.[0])] : [keyLabel(keys.accept?.[0])]} pad={[padLabel('accept')]} />
          <span class="dot"></span>
          <Hint label="Back" keys={[keyLabel(keys.cancel?.[0])]} pad={[padLabel('cancel')]} onpick={() => choose(false)} />
        </div>
      {/if}
    </Dialog>
  </Screen>
{/if}

<style>
  /* One wide plate in the middle of the screen, and the bar of hints. Where they stand and how large they are
     is the frame's, in full units (--uf); what is in them is in --u, at the UI scale. */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 48) calc(var(--uf) * 64) calc(var(--uf) * 18);
  }

  .sheet {
    display: flex;
    justify-content: center;
    flex: 1;
    min-height: 0;
    margin-bottom: calc(var(--uf) * 22);
  }

  .sheet.with-card {
    gap: calc(var(--uf) * 20);
    align-items: stretch;
  }

  .plate {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 1640);
    max-width: 100%;
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .plate.with-card {
    width: calc(var(--uf) * 1240);
  }

  .inspector {
    display: flex;
    flex: none;
    flex-direction: column;
    justify-content: flex-start;
    width: calc(var(--uf) * 420);
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .plate > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  button {
    margin: 0;
    padding: 0;
    border: 0;
    color: inherit;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    background: none;
    cursor: pointer;
  }

  /* How many the tab shows. */
  .count {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  /* The tabs: everything and the three kinds at the left, the eight groups at the right. */
  .tabs {
    display: flex;
    align-items: center;
    flex: none;
    padding: calc(var(--u) * 6) var(--ls-s4) 0;
  }

  .kinds {
    flex: none;
  }

  .groups {
    flex: 1;
    margin-right: calc(var(--u) * 14);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-align: right;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .sets {
    flex: none;
  }

  /* A group's number is set as an inscription. */
  .sets :global(.label) {
    min-width: calc(var(--u) * 26);
    font-family: var(--ls-font-display);
    text-align: center;
  }

  /* The filter's field, under the tabs. */
  .find {
    display: flex;
    flex-direction: column;
    flex: none;
    margin-top: calc(var(--u) * 4);
  }

  /* The list's window, and its bar when the list is longer. */
  .window {
    display: flex;
    flex: 1;
    min-height: 0;
    padding-top: calc(var(--u) * 6);
  }

  /* Scrolled by the page itself: to keep the selected favorite in view, and by the wheel. */
  .list {
    position: relative;
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  .track {
    position: relative;
    width: 100%;
  }

  .slice {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    z-index: 1;
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
  }

  .list.above {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 34));
  }

  .list.below {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 34));
  }

  .list.above.below {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 34), #000 calc(100% - var(--u) * 34), rgba(0, 0, 0, 0));
  }

  .tile {
    position: relative;
    z-index: 1;
    min-width: 0;
    width: 100%;
    height: calc(var(--u) * 54);
    overflow: hidden;
  }

  /* The groups a favorite is in, but for the one whose tab is up, and the hotkey it is on. */
  .in {
    min-width: calc(var(--u) * 22);
    margin-left: calc(var(--u) * 4);
    padding: 0 calc(var(--u) * 5);
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 13);
    line-height: calc(var(--u) * 22);
    text-align: center;
    color: var(--ls-gold-lit);
    background:
      linear-gradient(rgba(var(--ls-gold-rgb), .5), rgba(var(--ls-gold-rgb), .5)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(var(--ls-gold-rgb), .5), rgba(var(--ls-gold-rgb), .5)) left bottom / 100% 1px no-repeat,
      rgba(var(--ls-gold-rgb), .1);
  }

  .on {
    display: flex;
    margin-left: calc(var(--u) * 10);
    transform: scale(.82);
  }

  /* The light on the selected favorite, as on the row of any list: a wash with ice gathered at its left, a
     line over and under it, and a lit bar at the left. It slides from favorite to favorite, under their
     words. */
  .light {
    position: absolute;
    top: 0;
    left: 0;
    z-index: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 46% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    pointer-events: none;
    transition: transform .14s cubic-bezier(.2, .8, .2, 1);
  }

  .bar {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow:
      0 0 calc(var(--u) * 12) var(--ls-glow-near),
      0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .none {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  /* How the group is used: three settings in a row under its favorites, always in view. */
  .options {
    display: flex;
    flex: none;
    margin: 0 var(--ls-s4);
    padding: calc(var(--u) * 8) 0;
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .4) 12%, rgba(var(--ls-gold-rgb), .4) 88%, rgba(var(--ls-gold-rgb), 0)) left top / 100% 1px no-repeat;
  }

  .option {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    height: calc(var(--u) * 58);
    padding: 0 var(--ls-s4);
    box-sizing: border-box;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
    cursor: pointer;
  }

  .option.selected {
    color: var(--ls-ink);
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 46% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
  }

  .option .words {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  .what,
  .value {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .value {
    font-size: calc(var(--u) * 14.5);
    letter-spacing: .04em;
    color: var(--ls-mute);
  }

  /* The switch only shows: the whole setting takes the click. */
  .switch {
    flex: none;
    margin-left: var(--ls-s3);
    pointer-events: none;
  }

  /* The eight hotkeys and what is on each, along the foot of the plate. */
  .keys {
    display: flex;
    flex: none;
    padding: calc(var(--u) * 10) var(--ls-s4) calc(var(--u) * 14);
    background:
      linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .4) 12%, rgba(var(--ls-gold-rgb), .4) 88%, rgba(var(--ls-gold-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(var(--ls-canvas-rgb), .5), rgba(var(--ls-canvas-rgb), 0));
  }

  .key {
    display: flex;
    align-items: center;
    flex: 1 1 0;
    min-width: 0;
    height: calc(var(--u) * 44);
    padding: 0 calc(var(--u) * 8);
    font-size: calc(var(--u) * 15);
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .key :global(.cap) {
    flex: none;
  }

  .key .art {
    flex: none;
    margin-left: calc(var(--u) * 8);
  }

  .key .name {
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--u) * 8);
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .key.free {
    color: var(--ls-faint);
    cursor: default;
  }

  .key.lit {
    color: var(--ls-ink);
    background: radial-gradient(ellipse 60% 120% at 50% 100%, rgba(var(--ls-ice-rgb), .22), rgba(var(--ls-ice-rgb), 0));
  }

  /* A word from the game, at the left of the hints: a group that is full. */
  .notice {
    display: flex;
    align-items: center;
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
  }

  .notice :global(.art) {
    margin-right: calc(var(--u) * 10);
  }

  /* Which group, of the eight. */
  .asked {
    display: -webkit-box;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    line-height: 1.4;
    text-align: center;
    color: var(--ls-ink);
    overflow-wrap: break-word;
  }

  .slots {
    display: flex;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .slot {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 86);
    height: calc(var(--u) * 92);
    margin: 0 calc(var(--u) * 5);
    color: var(--ls-ink-2);
    background:
      linear-gradient(rgba(var(--ls-gold-rgb), .34), rgba(var(--ls-gold-rgb), .34)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(var(--ls-gold-rgb), .34), rgba(var(--ls-gold-rgb), .34)) left bottom / 100% 1px no-repeat,
      rgba(var(--ls-canvas-rgb), .5);
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .numeral {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    line-height: 1.2;
  }

  .size {
    margin-top: calc(var(--u) * 4);
    font-size: var(--ls-text-caption);
    letter-spacing: .08em;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  /* The groups the favorite is in already. */
  .slot.holds {
    color: var(--ls-gold-lit);
  }

  .slot.holds .size {
    color: var(--ls-gold-lit);
  }

  .slot.selected {
    color: var(--ls-ink);
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 90% 90% at 50% 100%, rgba(var(--ls-ice-rgb), .3), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    transform: translateY(calc(var(--u) * -3));
  }

  .how {
    display: flex;
    align-items: center;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .dot {
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 16);
    border-radius: 50%;
    background: var(--ls-mute);
  }
</style>
