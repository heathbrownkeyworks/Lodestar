<script>
  // The Cheat Menu: AddItemMenu built into Lodestar (docs/contracts/cheats.md). Its screens stand one on another,
  // and Escape (the pad's B) steps back one; from the first it ends the menu. The menu opens on Mod Search or on
  // Item Search, as the key or the Tab menu's row that opened it says.
  //   Mod Search    every entry the plugin lists, in one of four orders: B (the pad's X) goes round them, as the
  //                 mod's sort key did. Space (the pad's Y) opens Item Search, as the mod's search key did.
  //   Item Search   a box with the last search in it. Enter searches; F1 pastes the clipboard into it.
  //   Results       the plugins whose file name holds the text, and "Items named …" after them. When no
  //                 plugin's does, the page goes straight to the items named so; when nothing matches at all,
  //                 the box says so.
  //   Items         the items of an entry as the inventory shows its own, the middle of the screen left clear
  //                 for the game's 3D model of the selected item (Items.svelte): the list in four columns, which
  //                 C and V (the pad's stick buttons) sort, the game's card for the selected item and the
  //                 Currently Equipped card over it. Accept asks how many (HowMany.svelte) and adds them; R (the
  //                 pad's Y) adds every item of the list as filtered, so many of each; F1 copies the item's name.
  //                 Stepping back from it to another screen takes the model away ('nomodel'); closing the menu
  //                 does that itself, so nothing is sent then.
  // Every list filters as the player types. Space is Mod Search's own key, so typing starts with / on every
  // screen (filter.svelte.js): B, Space, R, C, V and F1 are the menu's while nothing is being typed, and B,
  // Space, R, C and V letters while it is.
  // The page sends its surface 'mods|<order>', 'order|<order>', 'search|<text>', 'lastsearch|<text>',
  // 'items|<entry id>', 'named|<text>', 'paste', 'add|<formId>|<count>', 'addall|<count>|<form IDs>',
  // 'copy|<formId>', 'card|<formId>' and 'nomodel'; everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { bridge, connectMenu, resetFilters } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import ModList from './ModList.svelte';
  import Search from './Search.svelte';
  import Items from './Items.svelte';

  const orders = [
    { id: 'load', label: 'Load order' },
    { id: 'loadDesc', label: 'Load order reversed' },
    { id: 'name', label: 'Name A–Z' },
    { id: 'nameDesc', label: 'Name Z–A' },
  ];

  // Mod Search's keys, as the mod had them: the sort key and the search key. F1, the mod's clipboard key,
  // pastes in the search box.
  const orderKey = 'KeyB';
  const searchKey = 'Space';

  // The longest text the search box takes, typed or pasted.
  const MOST = 80;

  let up = $state(false);
  let shows = $state(0); // counts the times the page came up: every screen is drawn anew
  let keys = $state({});
  let order = $state('load');
  let mods = $state.raw(null); // Mod Search's entries: null until the plugin has answered
  let text = $state(''); // what is in the search box
  let status = $state(''); // the search box's line: '', 'searching' or 'none'
  let searched = $state(''); // the text whose answer is awaited, or which found nothing
  // The screens, the first at the bottom: { kind: 'mods' }, { kind: 'search' }, { kind: 'results', text,
  // plugins, named }, { kind: 'items', id, text, title, kicker, art, plugin, list }.
  let stack = $state.raw([]);
  let screenHints = $state.raw([]); // what the keys do on the screen that is up, as it says
  let modList = $state();
  let results = $state();
  let searchBox = $state();
  let itemsView = $state();
  let adding = $state(false); // an Add all was sent and the plugin has not said it is done
  let menu;

  const screen = $derived(stack.at(-1));
  let hasSearch = $state(false); // Item Search's box is drawn from the time its screen is first up, and kept
  const orderName = $derived(orders.find((each) => each.id === order)?.label ?? '');

  function onShow(state, bound) {
    keys = bound;
    // Space is the search key here, so a list's filter starts with / (filter.svelte.js).
    resetFilters({ ...bound, search: [searchKey] });
    order = orders.some((each) => each.id === state.order) ? state.order : 'load';
    text = state.lastSearch ?? '';
    status = '';
    searched = '';
    mods = null;
    // The menu closed since the last show, which ended an Add all that ran.
    adding = false;
    stack = [{ kind: state.search === 'item' ? 'search' : 'mods' }];
    if (stack[0].kind === 'search') hasSearch = true;
    up = true;
    shows += 1;
    if (stack[0].kind === 'mods') menu.send(`mods|${order}`);
  }

  function go(next) {
    if (next.kind === 'search') hasSearch = true;
    stack = [...stack, next];
    menu.holdEscape(true);
  }

  // One screen back, and from the first out. Off the items screen, the 3D model of its selected item goes.
  function back() {
    if (stack.length <= 1) return menu.close();
    if (screen.kind === 'items') menu.send('nomodel');
    stack = stack.slice(0, -1);
    menu.holdEscape(stack.length > 1);
    status = '';
    searched = '';
  }

  function nextOrder() {
    const at = orders.findIndex((each) => each.id === order);
    order = orders[(at + 1) % orders.length].id;
    menu.send(`order|${order}`);
    menu.send(`mods|${order}`);
  }

  function toSearch() {
    status = '';
    go({ kind: 'search' });
  }

  function search() {
    if (!text.trim() || status === 'searching') return;
    searched = text;
    status = 'searching';
    menu.send(`lastsearch|${JSON.stringify(text)}`);
    menu.send(`search|${JSON.stringify(text)}`);
  }

  function paste() {
    menu.send('paste');
  }

  // A row of a list: an entry's items, or the items named so.
  function open(row) {
    if (row.named) return openNamed(screen.text);
    go({ kind: 'items', id: row.id, title: row.name, kicker: 'Items', art: row.art, plugin: row.plugin, list: null });
    menu.send(`items|${row.id}`);
  }

  function openNamed(named) {
    go({ kind: 'items', id: 'named', text: named, title: `Items named “${named}”`, kicker: 'Item Search', art: 'search', list: null });
    menu.send(`named|${JSON.stringify(named)}`);
  }

  function onUpdate(message) {
    if (message.mods) {
      mods = message.mods;
    } else if (message.search) {
      const found = message.search;
      if (screen?.kind !== 'search' || status !== 'searching' || found.text !== searched) return;
      if (found.plugins?.length) {
        status = '';
        go({ kind: 'results', text: found.text, plugins: found.plugins, named: found.named ?? 0 });
      } else if (found.named > 0) {
        status = '';
        openNamed(found.text);
      } else {
        status = 'none';
      }
    } else if (message.items) {
      const answer = message.items;
      if (screen?.kind !== 'items' || answer.entry !== screen.id || (screen.id === 'named' && answer.text !== screen.text)) return;
      stack = [...stack.slice(0, -1), { ...screen, list: answer.list ?? [] }];
    } else if (message.added) {
      if (screen?.kind === 'items') itemsView?.added(message.added);
    } else if (message.card) {
      if (screen?.kind === 'items') itemsView?.carded(message.card);
    } else if (message.addedAll) {
      adding = false;
    } else if (typeof message.clipboard === 'string') {
      if (screen?.kind !== 'search' || !message.clipboard) return;
      text = message.clipboard.slice(0, MOST);
      status = '';
    }
  }

  function add(item, count) {
    menu.send(`add|${item.formId}|${count}`);
  }

  function addAll(forms, count) {
    if (adding) return;
    adding = true;
    menu.send(`addall|${count}|${JSON.stringify(forms)}`);
  }

  function copy(item) {
    menu.send(`copy|${item.formId}`);
  }

  // The selected item's card, and its 3D model in the middle of the screen.
  function card(formId) {
    menu.send(`card|${formId}`);
  }

  // The list on the screen that is up, if one is.
  const listUp = () => (screen?.kind === 'mods' ? modList : screen?.kind === 'results' ? results : null);

  function onAction(action, event) {
    if (!up || !screen) return;
    // The items screen has the keys first: a question over it takes Escape.
    if (screen.kind === 'items' && itemsView?.act(action, event)) return;
    if (action === 'back' || action === 'cancel') {
      if (!event.repeat) back();
      return;
    }
    if (screen.kind === 'search') {
      if (action === 'accept' && !event.repeat) search();
      return;
    }
    if (listUp()?.act(action, event) || event.repeat) return;
    if (screen.kind === 'mods' && action === 'secondary') nextOrder();
  }

  // The keys that are no menu action. The search box has its own (Search.svelte), and a filter being typed in
  // has taken its letters before they come here.
  function onKey(event) {
    if (!up || event.target instanceof HTMLInputElement) return;
    if (screen?.kind === 'items') return void itemsView?.key(event);
    if (listUp()?.key(event)) return;
    if (screen?.kind !== 'mods' || event.repeat || event.ctrlKey || event.altKey || event.metaKey) return;
    if (event.code === orderKey) {
      nextOrder();
    } else if (event.code === searchKey) {
      // Not to be typed into the box that comes up for it.
      event.preventDefault();
      toSearch();
    }
  }

  // The pad's controls that are no menu action: the items screen sorts with the stick buttons.
  function onPad(input) {
    if (!up || screen?.kind !== 'items') return false;
    return itemsView?.pad(input) ?? false;
  }

  const leave = $derived(
    stack.length > 1 ? { action: 'back', keys: ['Esc'], label: 'Back', onpick: back } : { action: 'cancel', keys: ['Esc'], label: 'Close', onpick: back },
  );
  const modHints = $derived([
    { action: 'secondary', keys: ['B'], label: `Order: ${orderName}`, onpick: nextOrder },
    // No pad button: a pad reaches Item Search from the Tab menu.
    { keys: ['Space'], pad: [], label: 'Search', onpick: toSearch },
  ]);
  const searchHints = $derived([
    { action: 'accept', keys: ['Enter'], label: 'Search', onpick: search },
    { keys: ['F1'], pad: [], label: 'Paste', onpick: paste },
    leave,
  ]);
  const hints = $derived(screen?.kind === 'search' ? searchHints : screenHints);

  // Back on Item Search after a screen over it: the box has the keys again, its text selected. Under another
  // screen it has none.
  $effect(() => {
    if (screen?.kind === 'search') searchBox?.focus();
    else searchBox?.release();
  });

  function onHide() {
    up = false;
    adding = false;
    status = '';
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    bridge.onPad(onPad);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

{#if up}
  <!-- The items screen darkens the world itself, leaving the middle bright for the model. -->
  <Screen scrim={screen.kind !== 'items'} ambient>
    <div class="cheats">
      {#key shows}
        {#if screen.kind === 'mods'}
          <div class="sheet">
            <ModList
              bind:this={modList}
              bind:hints={screenHints}
              entries={mods}
              art="mods"
              kicker="Cheat Menu"
              title="Mod Search"
              place="cheats/mods"
              none={{ title: 'No plugin holds an item.', note: 'None of the plugins loaded has anything the Cheat Menu can add.' }}
              onpick={open}
              extra={modHints}
              {leave}
            />
          </div>
        {:else if screen.kind === 'results'}
          {#key screen.text}
            <div class="sheet">
              <ModList
                bind:this={results}
                bind:hints={screenHints}
                entries={screen.plugins}
                named={screen.named > 0 ? { text: screen.text, count: screen.named } : null}
                art="search"
                kicker="Item Search"
                title={`Results for “${screen.text}”`}
                place={`cheats/results/${screen.text}`}
                onpick={open}
                {leave}
              />
            </div>
          {/key}
        {:else if screen.kind === 'items'}
          <Items bind:this={itemsView} bind:hints={screenHints} entry={screen} {adding} onadd={add} onaddall={addAll} oncopy={copy} oncard={card} {leave} />
        {/if}
      {/key}

      <!-- Never taken away once drawn, not even by the next show: hidden under every other screen (Search.svelte
           says why). The menu may have closed while it had the keys, and Escape in the host blurs nothing. -->
      {#if hasSearch}
        <div class="ask" class:away={screen.kind !== 'search'}>
          <Search bind:this={searchBox} bind:text most={MOST} {status} {searched} onpaste={paste} onback={back} ontype={() => status === 'none' && (status = '')} />
        </div>
      {/if}

      <div class="foot"><HintBar {hints} bound={keys} /></div>
    </div>
  </Screen>
{/if}

<style>
  /* Every length is in units of a 1080-line screen, so the menu is the same size on any display: --uf, the full
     unit, for the frame (where the screens stand and how large they are, the bar at the foot), and --u, the
     full unit at the UI scale, for what is in it (icons, words, rows). */
  .cheats {
    --uf: calc(100vh / 1080);
    --u: calc(var(--uf) * var(--ls-scale, .8));
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  /* A list's screen: a sheet down the middle of the screen, above the bar at the foot. */
  .sheet {
    position: absolute;
    top: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 112);
    left: 50%;
    display: flex;
    width: calc(var(--uf) * 1100);
    margin-left: calc(var(--uf) * -550);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .sheet > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  /* Item Search's box: a plate of its own, a little above the middle of the screen. */
  .ask {
    position: absolute;
    top: 30%;
    left: 50%;
    width: calc(var(--uf) * 860);
    margin-left: calc(var(--uf) * -430);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .ask.away {
    display: none;
  }

  .foot {
    position: absolute;
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 64);
  }
</style>
