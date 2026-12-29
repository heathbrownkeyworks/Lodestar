<script>
  // B612's trait pick (Biggie Traits): the traits the mod sent as a list, and the one in focus with its picture
  // and its text beside it. The player chooses between `min` and `max` of them and confirms, or lets the dice.
  //   menu       the plugin's { traits, min, max, serial } (docs/contracts/uiext.md, kind "traits")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): one message for the plugin: the chosen places in the order chosen, "4,17"
  //   ask        (image): the page needs that picture; it comes back through picture()
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Accept chooses or drops the trait in focus. At the limit, choosing another drops the last one chosen, as the
  // movie did. Right goes to the buttons (Random, Confirm) and left comes back. Confirm waits for `min`.
  // Back answers none when `min` is 0, and does nothing when it is not (the movie confirmed in that case, which
  // a player who only wants out would not want). Typing narrows the list (Space starts it).
  import { onMount, untrack } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { parts } from './bold.js';

  let { menu, sent = false, say, ask, hints = $bindable([]) } = $props();

  const ROW = 52;
  const SHOWN = 9;

  const traits = $derived(menu.traits ?? []);
  const min = $derived(Math.max(0, menu.min ?? 0));
  const max = $derived(Math.max(0, menu.max ?? 1));

  let chosen = $state([]); // the places chosen, in the order chosen
  let at = $state(0);
  let zone = $state('list'); // 'list', or 'buttons'
  let button = $state(1); // 0 Random, 1 Confirm
  let list = $state();
  let area = $state();
  let pictures = $state({}); // image -> a url the page can draw, or null for one that would not load
  const asked = new Set();
  let kept = -1;

  const filter = new Filter({ armed: () => !sent, onchange: () => (at = Math.max(0, rows.indexOf(kept))) });
  const rows = $derived(filter.text.trim() ? traits.map((_, place) => place).filter((place) => filter.test(traits[place].title)) : traits.map((_, place) => place));
  const here = $derived(rows[at]);
  const trait = $derived(traits[here]);
  const ready = $derived(chosen.length >= min);

  $effect(() => {
    if (here !== undefined) kept = here;
  });

  // The picture of the trait in focus, once for each.
  $effect(() => {
    const image = trait?.image;
    if (!image || asked.has(image)) return;
    asked.add(image);
    ask?.(image);
  });

  // The plugin's answer to ask().
  export function picture({ key, url }) {
    pictures[key] = url ?? null;
  }

  // The mod sent the traits again while the pick was up: what was chosen stays while it is still there.
  let before = untrack(() => menu.traits);
  $effect.pre(() => {
    const now = menu.traits;
    untrack(() => {
      if (now === before) return;
      const same = (place) => now?.[place]?.title === before?.[place]?.title;
      chosen = chosen.filter(same);
      before = now;
      at = Math.min(at, Math.max(0, rows.length - 1));
    });
  });

  function toggle(place) {
    if (sent || place === undefined || max < 1) return;
    const was = chosen.indexOf(place);
    if (was >= 0) chosen = chosen.filter((other) => other !== place);
    else if (chosen.length >= max) chosen = [...chosen.slice(0, -1), place];
    else chosen = [...chosen, place];
  }

  function confirm() {
    if (!sent && ready) say?.(chosen.join(','), true);
  }

  // The dice: as many as the limit allows, at least what is needed, none twice.
  function random() {
    if (sent || !traits.length || max < 1) return;
    const most = Math.min(max, traits.length);
    const count = Math.min(most, Math.max(min, 1) + Math.floor(Math.random() * (most - Math.max(min, 1) + 1)));
    const pool = traits.map((_, place) => place);
    const picked = [];
    while (picked.length < count) picked.push(pool.splice(Math.floor(Math.random() * pool.length), 1)[0]);
    chosen = picked;
    say?.(picked.join(','), true);
  }

  function back() {
    if (!sent && min === 0) say?.('', true);
  }

  export function act(action, event) {
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) back();
      return;
    }
    if (zone === 'list') {
      if (list?.act(action, event)) return;
      if (event.repeat) return;
      if (action === 'accept') toggle(here);
      else if (action === 'right') zone = 'buttons';
      return;
    }
    if (event.repeat) return;
    if (action === 'left') {
      if (button === 0) zone = 'list';
      else button = 0;
    } else if (action === 'right') button = 1;
    else if (action === 'up') zone = 'list';
    else if (action === 'accept') (button === 0 ? random : confirm)();
  }

  // PageUp, PageDown, Home and End move through the list; the wheel over the text scrolls it.
  function onKey(event) {
    if (sent || zone !== 'list') return;
    const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (move && list?.act(move, event)) event.preventDefault();
  }

  $effect(() => {
    hints = filter.typing
      ? filter.hints()
      : [
          zone === 'list' && here !== undefined && { action: 'accept', label: chosen.includes(here) ? 'Drop' : 'Choose', onpick: () => toggle(here) },
          zone === 'buttons' && { action: 'accept', label: button === 0 ? 'Random' : 'Confirm', onpick: button === 0 ? random : confirm },
          { action: zone === 'list' ? 'right' : 'left', label: zone === 'list' ? 'Buttons' : 'Traits', onpick: () => (zone = zone === 'list' ? 'buttons' : 'list') },
          filter.active && filter.clearHint(),
          min === 0 && { action: 'cancel', label: 'None', onpick: back },
        ].filter(Boolean);
  });

  onMount(() => {
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });

  const counter = $derived(`${chosen.length} of ${max} chosen${min > 0 ? `, at least ${min}` : ', none is fine'}`);
</script>

<Dialog art="perk" kicker="{traits.length} {traits.length === 1 ? 'trait' : 'traits'}" title="Choose your traits" width={1180}>
  <div class="pick">
    <section class="list">
      <FilterField {filter} count={rows.length} total={traits.length} inset={38} />
      <div class="rows" style:height="calc(var(--u) * {SHOWN * ROW})">
        <List
          bind:this={list}
          items={rows}
          bind:selected={at}
          rowHeight={ROW}
          key={(place) => place}
          same={(place) => traits[place]?.title}
          quiet={zone !== 'list'}
          label="Traits"
          onselect={() => (zone = 'list')}
          onpick={(place) => toggle(place)}
        >
          {#snippet row(place, spot)}
            <Row label={traits[place].title} find={filter.text} selected={spot.selected && zone === 'list'}>
              {#snippet lead()}<span class="pip" class:on={chosen.includes(place)}>{chosen.includes(place) ? chosen.indexOf(place) + 1 : ''}</span>{/snippet}
            </Row>
          {/snippet}
          {#snippet empty()}
            {#if filter.text.trim()}
              <Empty icon="search" title="No trait is called that." note="Esc clears the filter." />
            {:else}
              <Empty icon="info" title="No traits." note="The mod sent none." />
            {/if}
          {/snippet}
        </List>
      </div>
    </section>

    <section class="detail">
      {#if trait}
        <div class="frame">
          {#if pictures[trait.image]}
            <img class="picture" src={pictures[trait.image]} alt="" draggable="false" />
          {:else}
            <span class="blank"><Icon name={trait.image && pictures[trait.image] === undefined ? 'time' : 'lodestar'} size={46} /></span>
          {/if}
        </div>
        <div class="words">
          <h3 class:chosen={chosen.includes(here)}>{trait.title}</h3>
          <div class="text">
            <ScrollArea bind:this={area}>
              {#each parts(trait.description) as piece}{#if piece.bold}<b>{piece.text}</b>{:else}{piece.text}{/if}{/each}
            </ScrollArea>
          </div>
        </div>
      {/if}
    </section>
  </div>

  <div class="foot">
    <div class="counter" class:short={!ready}>{counter}</div>
    <div class="buttons">
      <Button label="Random" kind="ghost" selected={zone === 'buttons' && button === 0} onpick={random} />
      <Button label="Confirm" kind="action" selected={zone === 'buttons' && button === 1} disabled={!ready} onpick={confirm} />
    </div>
  </div>
</Dialog>

<style>
  .pick {
    display: flex;
    gap: var(--ls-s5);
    margin: 0 calc(var(--u) * -12);
    text-align: left;
  }

  .list {
    flex: 0 0 44%;
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .rows {
    display: flex;
    min-height: 0;
  }

  /* Whether a trait is chosen: a box, with the place it was chosen in. */
  .pip {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 24);
    height: calc(var(--u) * 24);
    font-size: var(--ls-text-caption);
    color: var(--ls-ice);
    border: 1px solid var(--ls-metal-soft);
  }

  .pip.on {
    border-color: rgba(var(--ls-ice-rgb), .7);
    background: var(--ls-ice-veil);
  }

  .detail {
    flex: 1;
    display: flex;
    gap: var(--ls-s4);
    min-width: 0;
    padding-right: calc(var(--u) * 12);
  }

  .frame {
    flex: none;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 240);
    height: calc(var(--u) * 240);
    background: rgba(255, 255, 255, .03);
    border: 1px solid var(--ls-hairline);
    color: var(--ls-faint);
    overflow: hidden;
  }

  .picture {
    width: 100%;
    height: 100%;
    object-fit: contain;
  }

  .words {
    flex: 1;
    min-width: 0;
    display: flex;
    flex-direction: column;
  }

  h3 {
    margin: 0 0 var(--ls-s2);
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track);
    line-height: var(--ls-leading-heading);
    overflow-wrap: break-word;
    color: var(--ls-ink);
  }

  h3.chosen {
    color: var(--ls-ice);
  }

  .text {
    height: calc(var(--u) * 360);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
    overflow-wrap: break-word;
  }

  .text b {
    color: var(--ls-ink);
    font-weight: 600;
  }

  .foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-top: var(--ls-s4);
    padding: 0 var(--ls-s3);
  }

  .counter {
    font-size: var(--ls-text-small);
    letter-spacing: .04em;
    color: var(--ls-mute);
  }

  .counter.short {
    color: var(--ls-warm);
  }

  .buttons {
    display: flex;
  }

  .buttons :global(.button) {
    margin-left: var(--ls-s3);
  }
</style>
