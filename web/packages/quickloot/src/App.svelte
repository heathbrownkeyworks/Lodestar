<script>
  // Quick loot (docs/contracts/quickloot.md): the panel by the crosshair that lists what a container or a body
  // holds. The plugin sends the whole state on 'quickloot' (an empty text hides it) and up and down on 'lootkey';
  // the page says which item is selected with 'select|<index>' on 'lootselect'. The page never takes the keys.
  // The panel's look follows QuickLoot IE's layout in Lodestar's plate: the target's
  // name over the list, the number columns at the right, the carry weight under it, and the keys under the plate.
  import { bridge, connectCore, figure, keyLabel } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Hint from '@lodestar/ui/Hint.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import { onMount } from 'svelte';
  import { HEADS, cell, columnsOf } from './columns.js';
  import { sortItems } from './sort.js';

  let loot = $state.raw(null); // the state as the plugin sent it, or null while hidden
  let sorted = $state.raw([]); // its items in the settings' order
  let at = $state(0); // the selected row, in that order
  let top = $state(0); // the first row shown

  const settings = $derived(loot?.settings ?? {});
  const columns = $derived(columnsOf(settings.columns));
  const maxRows = $derived(Math.max(1, settings.maxRows ?? 7));
  const rows = $derived(Math.max(settings.minRows ?? 0, Math.min(sorted.length, maxRows)));
  const hasScroll = $derived(sorted.length > maxRows);
  const shown = $derived(sorted.slice(top, top + maxRows));
  const selected = $derived(sorted[at]?.index ?? -1);

  // Puts the selection on row `row` (kept inside the list), scrolls it into view, and tells the plugin.
  function choose(row, most) {
    at = Math.max(0, Math.min(row, sorted.length - 1));
    if (at < top) top = at;
    else if (at >= top + most) top = at - most + 1;
    top = Math.max(0, Math.min(top, sorted.length - most));
    if (sorted.length) bridge.send('lootselect', `select|${sorted[at].index}`);
  }

  // A new state. A new target starts at its top row. The same target keeps its selected item while it has it,
  // and otherwise the same row (the last, when the list is shorter now).
  bridge.onRaw('quickloot', (raw) => {
    const before = loot;
    const had = selected;
    loot = raw ? JSON.parse(raw) : null;
    sorted = loot ? sortItems(loot.items, loot.settings?.sort) : [];
    if (!loot || !sorted.length) return;
    const same = before && before.id === loot.id;
    const kept = same ? sorted.findIndex((item) => item.index === had) : -1;
    if (!same) top = 0;
    choose(!same ? 0 : kept >= 0 ? kept : at, Math.max(1, loot.settings?.maxRows ?? 7));
  });

  // The wheel, or up and down, which the plugin has taken from the game. The ends hold.
  bridge.onRaw('lootkey', (word) => {
    if (!loot || !sorted.length) return;
    const row = at + (word === 'down' ? 1 : word === 'up' ? -1 : 0);
    if (row < 0 || row >= sorted.length || row === at) return;
    choose(row, maxRows);
  });

  onMount(() => connectCore());

  // The line icon of an item the plugin names no painted icon for, by its form type (RE::FormType).
  const LINE = { 41: 'weapon', 26: 'armor', 30: 'ingredient', 27: 'book', 45: 'key', 46: 'potion', 42: 'ammo', 52: 'gem', 23: 'book' };
  const lineOf = (item) => LINE[item.type] ?? 'items';

  // What each item is marked with after its name.
  function badgesOf(item) {
    const out = [];
    if (item.stolen) out.push('stolen');
    if (item.enchanted === 2) out.push('enchanted');
    else if (item.enchanted === 1) out.push('disenchant');
    if (item.book === 'unread') out.push('new');
    if (item.quest) out.push('quest-marker');
    return out;
  }

  // The hints under the plate: Take, Take All and Search, or Steal and Steal All; on an empty target only
  // Search, on the activate key, which opens the container as the game would.
  const hints = $derived.by(() => {
    if (!loot) return [];
    const keys = (list) => (list ?? []).map(keyLabel);
    if (loot.empty) return [{ label: 'Search', keys: keys(loot.keys?.take), pad: [loot.pad?.take ?? 'A'] }];
    if (loot.stealBlocked) return [{ label: 'Sneak to steal', keys: [], pad: [] }];
    const selectedItem = sorted[at];
    const takeKeys = keys(loot.keys?.take);
    return [
      { label: loot.steal ? 'Steal' : 'Take', keys: takeKeys, pad: [loot.pad?.take ?? 'A'] },
      ...(selectedItem?.readableBook && loot.device !== 'pad'
        ? [{ label: 'Read', keys: ['Shift', ...(takeKeys.length ? [takeKeys[0]] : ['E'])], pad: [] }]
        : []),
      { label: loot.steal ? 'Steal All' : 'Take All', keys: keys(loot.keys?.takeAll), pad: [loot.pad?.takeAll ?? 'X'] },
      { label: 'Search', keys: keys(loot.keys?.search), pad: [loot.pad?.search ?? 'Back'] },
    ];
  });

  // Where the panel stands: horizontally at the anchor's point, and vertically pinned at its top edge so
  // adding rows or showing the comparison line grows strictly downward (only explicit bottom* anchors stay
  // pinned to the bottom edge so they never clip off-screen). Middle anchors offset upward by half a typical
  // 7-row panel (278u) so existing center/offsetY placements keep the same starting position on screen.
  const place = $derived.by(() => {
    const anchor = settings.anchor ?? 'center';
    const across = /Left$|^left$/.test(anchor) ? 0 : /Right$|^right$/.test(anchor) ? 1 : 0.5;
    const down = /^top/.test(anchor) ? 0 : /^bottom/.test(anchor) ? 1 : 0.5;
    const scale = settings.scale ?? 1;
    const x = settings.offsetX ?? 0;
    const y = settings.offsetY ?? 0;
    const topExpr =
      down === 0.5
        ? `calc(50% - var(--u) * ${278 * scale} + var(--uf) * ${y})`
        : `calc(${down * 100}% + var(--uf) * ${y})`;
    const pinY = down === 1 ? 1 : 0;
    return [
      `left: calc(${across * 100}% + var(--uf) * ${x})`,
      `top: ${topExpr}`,
      `transform: translate(${-across * 100}%, ${-pinY * 100}%) scale(${scale})`,
      `transform-origin: ${across * 100}% ${pinY * 100}%`,
      `opacity: ${((loot?.empty ? settings.emptyOpacity : settings.opacity) ?? 100) / 100}`,
    ].join('; ');
  });

  const kindArt = $derived(loot?.steal ? 'stolen' : 'chest');

  // The compare line under the list: what the player has on where the selected item would go ('vs'), and what
  // taking it and putting it on changes: its damage or armor, weight and value, each green when better (more
  // damage, armor or value, less weight) and red when worse. None for an item with nothing to weigh it against.
  const versus = $derived.by(() => {
    const item = sorted[at];
    const on = item?.vs;
    if (!on || !loot || loot.empty) return null;
    const gains = [];
    const weigh = (art, by, lighter = false) => {
      if (typeof by !== 'number' || !isFinite(by)) return;
      const step = Math.round(by * 100) / 100;
      if (step === 0) return;
      gains.push({ art, text: `${step > 0 ? '+' : '−'}${figure(Math.abs(step))}`, better: lighter ? step < 0 : step > 0 });
    };
    weigh(item.type === 41 ? 'damage' : 'armor-rating', item.stat - on.stat);
    weigh('weight', item.weight - on.weight, true);
    weigh('gold', item.value - on.value);
    return { ...on, gains };
  });
</script>

{#if loot}
  <div class="loot" class:crime={loot.steal} role="region" aria-label={loot.title} style={place}>
    <Panel title={loot.title} art={kindArt} flush>
      {#if loot.empty}
        <p class="empty">Empty</p>
      {:else}
        {#if columns.length}
          <div class="heads" class:scrollable={hasScroll} aria-hidden="true">
            {#each columns as column}<span class="num head">{HEADS[column]}</span>{/each}
          </div>
        {/if}
        <div class="window" style="height: calc(var(--row) * {rows})">
          <div class="list" role="list">
            {#each shown as item (item.index)}
              <div class="item" role="listitem" aria-current={item.index === selected ? 'true' : undefined}>
                <Row
                  art={item.art ?? ''}
                  artSize={34}
                  label={item.text}
                  note={item.count > 1 ? `(${item.count})` : ''}
                  badges={badgesOf(item)}
                  read={item.book === 'read'}
                  selected={item.index === selected}
                  tone={item.stolen ? 'stolen' : (item.tint ?? '')}
                >
                  {#snippet lead()}
                    {#if item.art}<Art name={item.art} size={34} glow lit={item.index === selected} />{:else}<span class="line-icon"><Icon name={lineOf(item)} size={22} /></span>{/if}
                  {/snippet}
                  {#snippet trail()}
                    {#each columns as column}<span class="num" data-part={column}>{cell(item, column)}</span>{/each}
                  {/snippet}
                </Row>
              </div>
            {/each}
            {#if top > 0}<span class="more up" aria-label="More above"></span>{/if}
            {#if top + maxRows < sorted.length}<span class="more down" aria-label="More below"></span>{/if}
          </div>
          {#if hasScroll}
            <div class="rail" data-part="scrollbar" aria-hidden="true">
              <Scrollbar top={top / sorted.length} size={maxRows / sorted.length} />
            </div>
          {/if}
        </div>
        {#if versus}
          <div class="versus">
            <div class="cap">Currently Equipped</div>
            <div class="on">
              {#if versus.art}<Art name={versus.art} size={28} />{/if}
              <span class="name {versus.tint ?? ''}">{versus.text}</span>
              <span class="gains">
                {#each versus.gains as gain (gain.art)}
                  <span class="gain" class:better={gain.better} class:worse={!gain.better}><Art name={gain.art} size={20} />{gain.text}</span>
                {:else}
                  <span class="same">No change</span>
                {/each}
              </span>
            </div>
          </div>
        {/if}
      {/if}
      <footer>
        <Art name="carry" size={26} />
        <span>{Math.round(loot.carry?.now ?? 0)} / {Math.round(loot.carry?.most ?? 0)}</span>
      </footer>
    </Panel>
    <div class="hints">
      {#each hints as hint (hint.label)}<Hint label={hint.label} keys={hint.keys} pad={hint.pad} device={loot.device ?? 'keys'} />{/each}
    </div>
  </div>
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    overflow: hidden;
    background: transparent;
  }

  .loot {
    --row: calc(var(--u) * 52);
    --num: calc(var(--u) * 66);
    position: fixed;
    width: calc(var(--u) * 700);
    font-family: var(--ls-font);
    transition: opacity var(--ls-t2) ease;
  }

  /* A line icon stands in the room a painted one takes, so every name starts in line. */
  .line-icon {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 34);
    height: calc(var(--u) * 34);
    color: var(--ls-mute);
  }

  .heads {
    display: flex;
    justify-content: flex-end;
    padding: var(--ls-s2) var(--ls-s4) var(--ls-s1);
    font-size: var(--ls-text-small);
    letter-spacing: .12em;
    color: var(--ls-faint);
  }

  /* Match the scrollbar rail width so column headers stay aligned over the item numbers. */
  .heads.scrollable {
    padding-right: calc(var(--ls-s4) + var(--u) * 20);
  }

  .num {
    flex: none;
    width: var(--num);
    margin-left: calc(var(--u) * 8);
    text-align: right;
    font-variant-numeric: tabular-nums;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .head {
    color: var(--ls-faint);
  }

  .window {
    display: flex;
    align-items: stretch;
  }

  .list {
    position: relative;
    flex: 1;
    min-width: 0;
    height: 100%;
    overflow: hidden;
  }

  .rail {
    display: flex;
    flex: none;
    padding-right: calc(var(--u) * 6);
    pointer-events: none;
  }

  .item {
    position: relative;
    height: var(--row);
  }

  /* The selected row: a wash of ice from the left, and a lit bar at its edge, so it reads at a glance over any
     world behind the plate. */
  .item[aria-current='true'] {
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .2), rgba(var(--ls-ice-rgb), .07) 55%, rgba(var(--ls-ice-rgb), 0));
  }

  .item[aria-current='true']::before {
    content: '';
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: rgb(var(--ls-ice-rgb));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .6);
  }

  /* The marks that say the list goes on past what is shown: a small caret at the list's foot or head. */
  .more {
    position: absolute;
    left: calc(var(--u) * 18);
    width: 0;
    height: 0;
    border-left: calc(var(--u) * 6) solid transparent;
    border-right: calc(var(--u) * 6) solid transparent;
  }

  .more.down {
    bottom: calc(var(--u) * 3);
    border-top: calc(var(--u) * 7) solid var(--ls-ink-2);
  }

  .more.up {
    top: calc(var(--u) * 3);
    border-bottom: calc(var(--u) * 7) solid var(--ls-ink-2);
  }

  .empty {
    margin: 0;
    padding: var(--ls-s4) var(--ls-s5);
    font-size: var(--ls-text-body);
    letter-spacing: .08em;
    color: var(--ls-mute);
  }

  /* The compare line: a caption over what is equipped there, and what changes at the right. */
  .versus {
    padding: var(--ls-s2) var(--ls-s5) var(--ls-s3);
    border-top: 1px solid rgba(var(--ls-ink-rgb), .08);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .07), rgba(var(--ls-gold-rgb), 0) 70%);
    animation: ls-fade var(--ls-t2) ease both;
  }

  .versus .cap {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .on {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 10);
    margin-top: calc(var(--u) * 4);
    min-width: 0;
  }

  .on .name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .on .name.enchanted {
    color: var(--ls-enchanted);
  }

  .on .name.consumable {
    color: var(--ls-consumable);
  }

  .gains {
    display: flex;
    flex: none;
    gap: calc(var(--u) * 8);
  }

  .gain {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 4);
    padding: calc(var(--u) * 2) calc(var(--u) * 8) calc(var(--u) * 2) calc(var(--u) * 5);
    border-radius: calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    font-weight: 600;
    font-variant-numeric: tabular-nums;
  }

  .gain.better {
    color: var(--ls-gain);
    background: rgba(var(--ls-gain-rgb), .12);
    border: 1px solid rgba(var(--ls-gain-rgb), .28);
  }

  .gain.worse {
    color: var(--ls-loss);
    background: rgba(var(--ls-loss-rgb), .12);
    border: 1px solid rgba(var(--ls-loss-rgb), .28);
  }

  .same {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  footer {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 10);
    padding: var(--ls-s2) var(--ls-s5) var(--ls-s3);
    border-top: 1px solid rgba(var(--ls-ink-rgb), .08);
    font-size: var(--ls-text-body);
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
  }

  /* The keys under the plate, on a shade of their own so they read over snow as over a dungeon. */
  .hints {
    display: flex;
    justify-content: center;
    gap: var(--ls-s5);
    width: fit-content;
    margin: var(--ls-s3) auto 0;
    padding: calc(var(--u) * 6) var(--ls-s4);
    border-radius: calc(var(--u) * 6);
    background: rgba(var(--ls-canvas-rgb), .72);
    box-shadow: 0 0 calc(var(--u) * 18) rgba(var(--ls-canvas-rgb), .5);
  }

  /* Stealing: the plate takes the crime's red, as the prompt does for a deed that is a crime. */
  .crime :global([data-part='frame']) {
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 30) rgba(var(--ls-loss-rgb), .32);
  }

  .crime .hints :global(.label) {
    color: rgb(var(--ls-loss-rgb));
  }
</style>
