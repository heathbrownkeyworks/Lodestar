<script>
  // Skyrim Character Sheet (Nexus 56069) in Lodestar's look. The mod's menus, ShowStats and ShowFactions, open as
  // they always do and stay open and unseen under this page; the plugin reads what the mod wrote into their movies
  // and sends it here (docs/contracts/charactersheet.md, docs/design/12-character-sheet.md).
  //
  // One page for both screens, as tabs. Stats is six columns of the mod's rows under a line of the character's
  // facts, Factions three. The sheet only reads: the keys move through it. Left and right go along the columns, and
  // past the first or the last into the other screen, so the nine columns read as one strip; Q and E (LB and RB)
  // go to the other screen at once. Up, down and the triggers move along a column. Typing narrows every column to
  // the rows that hold the words. Escape, Tab, the pad's B and the mod's own key close it.
  //
  // The same page is the second view, which draws the mod's panel beside the inventory (Strip.svelte); it hears
  // 'panel' and shows the sheet only when it is shown one.
  import { onMount } from 'svelte';
  import { connectMenu, keyLabel, Filter, bridge } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Title from '@lodestar/ui/Title.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Column from './Column.svelte';
  import Strip from './Strip.svelte';
  import { headings, screens, factNames } from './words.js';

  let up = $state(false);
  let keys = $state({});
  let sheet = $state.raw(null); // the plugin's state: { serial, screen, closeKeys, facts, columns }
  let focus = $state(0); // the column the keys are in, as a place in `shown`
  let chosen = $state({}); // the chosen row of each column: { 'stats/defence': 3 }
  let busy = $state(false); // the other screen was asked for and has not come
  let panel = $state.raw(null); // { columns } for the panel view, or null
  let cols = $state([]);
  let landOn = 'first'; // where the focus goes when the other screen comes: its first column or its last
  let waiting = 0;
  let menu;
  const held = new Set();

  const screen = $derived(sheet?.screen ?? 'stats');
  const other = $derived(screens.find((s) => s.id !== screen));
  const placeOf = (id) => `charactersheet/${screen}/${id}`;
  const chosenKey = (id) => `${screen}/${id}`;

  // The columns as drawn: each with the rows the filter leaves.
  const filter = new Filter({ armed: () => up && !!sheet, onchange: () => (focus = Math.max(0, navigable()[0] ?? 0)) });
  const shown = $derived(
    (sheet?.columns ?? []).map((col) => ({
      col,
      title: col.title || headings[col.id] || col.id,
      // The mod may write two rows of one name: each is known by its place in the movie's list.
      rows: col.rows.map((row, id) => ({ ...row, id })).filter((row) => filter.test(`${row.name} ${row.value}`)),
    })),
  );
  const total = $derived((sheet?.columns ?? []).reduce((n, col) => n + col.rows.length, 0));
  const count = $derived(shown.reduce((n, c) => n + c.rows.length, 0));

  // The columns the keys can stand in: those with a row left.
  const navigable = () => shown.map((c, i) => (c.rows.length ? i : -1)).filter((i) => i >= 0);

  const here = $derived(shown[focus]);
  const row = $derived(here?.rows[Math.min(chosen[chosenKey(here?.col.id)] ?? 0, Math.max(0, (here?.rows.length ?? 1) - 1))] ?? null);

  // Every column has a chosen row to bind to before it is drawn.
  function seed(state) {
    for (const col of state.columns) chosen[`${state.screen}/${col.id}`] ??= 0;
    return state;
  }

  function onShow(state, bound) {
    keys = bound;
    sheet = seed(state?.columns ? state : { serial: 0, screen: 'stats', closeKeys: [], facts: [], columns: [] });
    up = true;
    busy = false;
    held.clear();
    focus = navigable()[0] ?? 0;
    // Escape and the pad's B are the page's: they close the sheet.
    menu.holdEscape(true);
  }

  function onUpdate(message) {
    if (message.columns && message.screen) {
      const changed = message.screen !== sheet?.screen;
      sheet = seed(message);
      busy = false;
      clearTimeout(waiting);
      if (changed) {
        const at = navigable();
        focus = (landOn === 'last' ? at.at(-1) : at[0]) ?? 0;
      }
    }
  }

  function close() {
    if (up) menu.close();
  }

  // The other screen is asked for. The page stays as it is, dimmed, until the plugin has read it.
  function toScreen(id, land = 'first') {
    if (!up || !sheet || busy || id === screen) return;
    landOn = land;
    busy = true;
    menu.send(`screen|${sheet.serial}|${id}`);
    // The plugin says nothing when it cannot: the page does not stay dimmed for ever.
    clearTimeout(waiting);
    waiting = setTimeout(() => (busy = false), 3000);
  }

  // A column to the left or the right. Past the edge it goes on into the other screen.
  function toColumn(by) {
    const at = navigable();
    const to = by > 0 ? at.find((i) => i > focus) : at.filter((i) => i < focus).at(-1);
    if (to !== undefined) focus = to;
    else if (by > 0 && screen === 'stats') toScreen('factions', 'first');
    else if (by < 0 && screen === 'factions') toScreen('stats', 'last');
  }

  function onAction(action, event) {
    if (!up || !sheet) return;
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) close();
    } else if (action === 'up' || action === 'down' || action === 'pageUp' || action === 'pageDown') {
      cols[focus]?.act(action, event);
    } else if (action === 'left' || action === 'right') {
      if (!event.repeat) toColumn(action === 'left' ? -1 : 1);
    } else if (action === 'previousTab' || action === 'nextTab') {
      if (!event.repeat) toScreen(action === 'previousTab' ? 'stats' : 'factions', action === 'previousTab' ? 'last' : 'first');
    }
  }

  // Q and E are not bound to a menu action in the game: the sheet's own screen keys. The mod's open key, held
  // as the combination the mod has it (U, or Ctrl and U), closes the sheet as it opens it. PageUp and PageDown
  // go to the chosen column.
  function onKeyDown(event) {
    held.add(event.code);
    if (!up || !sheet || filter.typing) return;
    if (event.code === 'KeyQ' || event.code === 'KeyE') {
      event.preventDefault();
      if (!event.repeat) toScreen(event.code === 'KeyQ' ? 'stats' : 'factions', event.code === 'KeyQ' ? 'last' : 'first');
    } else if (event.code === 'PageUp' || event.code === 'PageDown') {
      event.preventDefault();
      cols[focus]?.act(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    } else if ((sheet.closeKeys ?? []).some((combo) => combo.includes(event.code) && combo.every((code) => held.has(code)))) {
      event.preventDefault();
      if (!event.repeat) close();
    }
  }

  const onKeyUp = (event) => held.delete(event.code);

  const hints = $derived.by(() => {
    if (filter.typing) return filter.hints();
    const single = (sheet?.closeKeys ?? []).find((combo) => combo.length === 1)?.[0];
    return [
      navigable().length > 0 && { action: ['left', 'right'], label: 'Column', onpick: () => toColumn(1) },
      other && { keys: ['Q', 'E'], pad: ['LB', 'RB'], label: other.label, onpick: () => toScreen(other.id) },
      row && { keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'Scroll' },
      filter.active && filter.clearHint(),
      { action: 'cancel', label: 'Close', keys: single ? [keyLabel(single), ...(keys.cancel ?? []).map(keyLabel)] : undefined, onpick: close },
    ].filter(Boolean);
  });

  function onHide() {
    up = false;
    busy = false;
    held.clear();
    clearTimeout(waiting);
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    bridge.onRaw('panel', (raw) => {
      if (!raw) {
        panel = null;
        return;
      }
      try {
        panel = JSON.parse(raw);
      } catch {
        panel = null;
      }
    });
    const onBlur = () => held.clear();
    window.addEventListener('keydown', onKeyDown);
    window.addEventListener('keyup', onKeyUp);
    window.addEventListener('blur', onBlur);
    return () => {
      clearTimeout(waiting);
      window.removeEventListener('keydown', onKeyDown);
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('blur', onBlur);
    };
  });
</script>

<div class="charactersheet" class:up>
  <Screen ambient>
    <div class="menu">
      <div class="top">
        <Title name="Character" art="level" />
        <div class="tabs">
          <TabBar tabs={screens} selected={screen} size="small" keys={['Q', 'E']} pad={['LB', 'RB']} onselect={(id) => toScreen(id, id === 'stats' ? 'last' : 'first')} />
        </div>
      </div>

      {#if sheet}
        {#if screen === 'stats' && sheet.facts.length}
          <div class="facts">
            {#each sheet.facts as fact (fact.id)}
              <div class="fact {fact.id}">
                <span class="k">{fact.name || factNames[fact.id]}</span>
                <span class="v">{fact.value}</span>
              </div>
            {/each}
          </div>
        {/if}

        <div class="body" class:busy>
          {#if total > 0}
              <div class="filter">
                <FilterField {filter} {count} {total} label={screen === 'factions' ? 'Find a faction' : 'Find a stat'} inset={20} />
              </div>
              <div class="cols">
                {#each shown as item, i (item.col.id)}
                  <Column
                    bind:this={cols[i]}
                    col={item.col}
                    rows={item.rows}
                    title={item.title}
                    focused={i === focus}
                    bind:selected={chosen[chosenKey(item.col.id)]}
                    find={filter.text}
                    place={placeOf(item.col.id)}
                    onfocus={() => (focus = i)}
                  />
                {/each}
              </div>
              <div class="detail">
                {#if row}
                  <span class="where">{here.title}</span>
                  <span class="what">{row.name}</span>
                  <span class="line"></span>
                  <span class="worth">{row.value}</span>
                {/if}
              </div>
          {:else}
              <div class="none">
                <Panel>
                  <Empty
                    art={screen === 'factions' ? 'quest-companions' : 'stat-general'}
                    title={screen === 'factions' ? 'You belong to no faction yet.' : 'The sheet has nothing to show.'}
                    note={screen === 'factions' ? 'Join a guild, serve a hold as thane or win a Daedric prince’s favour, and it is written here.' : 'The mod gave the sheet no stats.'}
                  />
                </Panel>
              </div>
          {/if}
        </div>
      {/if}

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  </Screen>
</div>

<Strip columns={panel?.columns ?? null} />

<style>
  .charactersheet {
    display: none;
  }

  .charactersheet.up {
    display: block;
  }

  /* As the Journal's frame: the name at the top, the plates, and the hints at the foot. */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 40) calc(var(--uf) * 72) calc(var(--uf) * 18);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .top {
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
    flex: none;
    min-height: calc(var(--uf) * 92);
  }

  .tabs {
    padding-bottom: calc(var(--u) * 8);
  }

  /* The character's facts: the name large, the rest as small capitals over their figures. */
  .facts {
    display: flex;
    align-items: flex-end;
    flex: none;
    gap: calc(var(--u) * 44);
    margin-top: calc(var(--uf) * 18);
    padding: 0 calc(var(--u) * 6);
  }

  .fact {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .fact .k {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    white-space: nowrap;
  }

  .fact .v {
    font-size: var(--ls-text-subhead);
    font-weight: 400;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .fact.name .v {
    font-size: var(--ls-text-heading);
    font-weight: 300;
    letter-spacing: .04em;
  }

  .fact.name {
    margin-right: auto;
  }

  .body {
    position: relative;
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
    margin: calc(var(--uf) * 18) 0 calc(var(--uf) * 14);
    transition: opacity var(--ls-t2) ease;
  }

  .body.busy {
    opacity: .45;
  }

  .filter {
    display: flex;
    flex: none;
    margin-bottom: calc(var(--u) * 8);
  }

  .filter :global(.filter) {
    flex: 0 1 calc(var(--uf) * 520);
  }

  .cols {
    display: flex;
    flex: 1;
    min-height: 0;
    gap: calc(var(--uf) * 14);
  }

  .none {
    display: flex;
    flex: 1;
  }

  .none :global(.panel) {
    flex: 1;
  }

  .none :global(.body) {
    align-items: center;
    justify-content: center;
  }

  /* The chosen row in full, for a name or a figure the column had to cut. */
  .detail {
    display: flex;
    align-items: baseline;
    flex: none;
    gap: var(--ls-s3);
    min-height: calc(var(--u) * 34);
    margin-top: calc(var(--u) * 10);
    padding: 0 calc(var(--u) * 6);
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .detail .where {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    white-space: nowrap;
  }

  .detail .what {
    color: var(--ls-ink);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    min-width: 0;
  }

  .detail .line {
    flex: 1;
    min-width: calc(var(--u) * 12);
    height: 1px;
    margin-bottom: calc(var(--u) * 6);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, 0));
  }

  .detail .worth {
    flex: none;
    max-width: 60%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
  }

  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }
</style>
