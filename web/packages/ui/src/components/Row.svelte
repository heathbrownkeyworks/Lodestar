<script>
  // What a row of a list usually shows: a mark, an icon, a name with a quieter line under it, and what it is
  // worth at the right.
  //   mark       the icon of a state the row is in, at the far left: 'check' for worn, 'marker' for tracked
  //   icon       the kind of thing it is, as a line icon
  //   art        or as a painted one (Art.svelte), which takes the line icon's place
  //   artSize    the painted icon's size in screen units, for a list whose rows are not the usual height
  //   label      its name. One line: a longer name ends in an ellipsis.
  //   find       what the list's filter has typed: the letters of the name it matched are lit (Marked.svelte)
  //   badges     painted marks after the name: ['stolen', 'enchanted', 'new']
  //   note       a few quiet words after the name: a count
  //   sub        a quieter line under the name: what kind of thing it is
  //   stats      columns at the right, each a number and a small painted icon: [{ art, value, tone }]
  //              tone 'gain' or 'loss' colours a number that is better or worse than what is worn
  //   value      or plain words at the right: a place, a price
  //   selected   the row is the chosen one
  //   dim        it cannot be used now
  //   read       a book the player has already read: slightly dimmed name with a small eye icon beside it
  //   equipped   it is worn or in hand: a gold bar at its left edge and a faint gold wash across it, chosen
  //              or not
  //   tone       'warm', 'loss', 'gain' or 'ice' colours the name: stolen, lost, new; 'enchanted' or
  //              'consumable' an item's (its tint: an enchanted weapon or armor blue, a potion, a scroll or
  //              a book that teaches green); 'stolen' a stolen item's, in the theme's red
  //   trail      snippet: what stands before the columns, at the right
  //   lead       snippet: what stands in the icon's place, for a row whose icon is drawn by its page
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';
  import Marked from './Marked.svelte';

  let {
    mark = '',
    icon = '',
    art = '',
    artSize = 44,
    label = '',
    find = '',
    badges = [],
    note = '',
    sub = '',
    stats = [],
    value = '',
    selected = false,
    dim = false,
    read = false,
    equipped = false,
    tone = '',
    trail,
    lead,
  } = $props();
</script>

<div class="row {tone}" class:selected class:dim class:read class:equipped>
  <span class="mark" data-part="mark">{#if mark}<Icon name={mark} size={16} />{/if}</span>
  {#if lead}<span class="art">{@render lead()}</span>{:else if art}<span class="art"><Art name={art} size={artSize} glow lit={selected} /></span>{:else if icon}<span class="icon"><Icon name={icon} size={22} /></span>{/if}
  <span class="text">
    <span class="line">
      <span class="label" data-part="label">{#if find}<Marked text={label} {find} />{:else}{label}{/if}</span>
      {#if read}<span class="read-eye" data-part="read" title="Read" aria-label="Read"><Icon name="eye" size={16} /></span>{/if}
      {#each badges as badge}<span class="badge"><Art name={badge} size={24} /></span>{/each}
      {#if note}<span class="note">{note}</span>{/if}
    </span>
    {#if sub}<span class="sub" data-part="sub">{sub}</span>{/if}
  </span>
  <span class="end">
    {@render trail?.()}
    {#each stats as stat}
      <span class="stat {stat.tone ?? ''}">{#if stat.art}<span class="number">{stat.value}</span><Art name={stat.art} size={22} />{/if}</span>
    {/each}
    {#if value !== ''}<span class="value" data-part="value">{value}</span>{/if}
  </span>
</div>

<style>
  .row {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    min-width: 0;
    height: 100%;
    box-sizing: border-box;
    padding: 0 var(--ls-s4) 0 calc(var(--u) * 10);
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
    white-space: nowrap;
    /* A faint line under every row, which fades at both ends. */
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  /* Worn or in hand: a faint gold wash across the row, gathered at its left, under the line every row has.
     Gold itself, not the theme's metal (--ls-gold-*, steel since 2026-11-23): what is worn stands apart from
     the silver and ice of the rest. */
  .equipped {
    background:
      linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(226, 178, 92, .2), rgba(226, 178, 92, .08) 45%, rgba(226, 178, 92, .05));
  }

  /* And a bright gold bar at its left edge, over the chosen row's own bar when it is chosen too. */
  .equipped::before {
    content: '';
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 4);
    background: linear-gradient(180deg, #f6dc9a, #cf9a44);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(226, 178, 92, .6), 0 0 calc(var(--u) * 24) rgba(226, 178, 92, .25);
  }

  .mark {
    display: flex;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 22);
    margin-right: calc(var(--u) * 6);
    color: var(--ls-ice);
  }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  .icon {
    flex: none;
    margin-right: calc(var(--u) * 12);
    color: var(--ls-mute);
    transition: color var(--ls-t2) ease;
  }

  /* The name and what is under it. The chosen row's steps a little to the right. */
  .text {
    display: flex;
    flex: 0 1 auto;
    flex-direction: column;
    justify-content: center;
    min-width: 0;
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .line {
    display: flex;
    align-items: center;
    min-width: 0;
  }

  .label {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    line-height: 1.25;
    transition: color var(--ls-t2) ease, opacity var(--ls-t2) ease;
  }

  .read-eye {
    display: inline-flex;
    align-items: center;
    flex: none;
    margin-left: calc(var(--u) * 7);
    color: var(--ls-mute);
    opacity: .85;
    transition: color var(--ls-t2) ease, opacity var(--ls-t2) ease;
  }

  .badge {
    flex: none;
    margin-left: calc(var(--u) * 6);
  }

  .note {
    flex: none;
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .sub {
    overflow: hidden;
    text-overflow: ellipsis;
    font-size: calc(var(--u) * 14.5);
    line-height: 1.25;
    letter-spacing: .04em;
    color: var(--ls-faint);
    transition: color var(--ls-t2) ease;
  }

  .end {
    display: flex;
    align-items: center;
    flex: 1 0 auto;
    justify-content: flex-end;
    margin-left: var(--ls-s4);
  }

  /* A column: every row's is the same width, so the numbers line up down the list. */
  .stat {
    display: flex;
    align-items: center;
    justify-content: flex-end;
    flex: none;
    min-width: calc(var(--u) * 78);
    margin-left: calc(var(--u) * 10);
    white-space: nowrap;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .number {
    margin-right: calc(var(--u) * 6);
  }

  .stat.gain {
    color: var(--ls-gain);
  }

  .stat.loss {
    color: var(--ls-loss);
  }

  .value {
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .selected .text {
    transform: translateX(calc(var(--u) * 5));
  }

  .selected .label {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
  }

  .selected .sub {
    color: var(--ls-mute);
  }

  .selected .icon {
    color: var(--ls-ice);
  }

  .selected .value,
  .selected .stat {
    color: var(--ls-ink);
  }

  .selected .stat.gain {
    color: var(--ls-gain);
  }

  .selected .stat.loss {
    color: var(--ls-loss);
  }

  .warm .label {
    color: var(--ls-warm);
  }

  .loss .label {
    color: var(--ls-loss);
  }

  .gain .label {
    color: var(--ls-gain);
  }

  .ice .label {
    color: var(--ls-ice);
  }

  .enchanted .label {
    color: var(--ls-enchanted);
  }

  .consumable .label {
    color: var(--ls-consumable);
  }

  .stolen .label {
    color: var(--ls-stolen);
  }

  .read .label {
    opacity: .62;
  }

  .read.selected .label {
    opacity: .82;
  }

  .read.selected .read-eye {
    color: var(--ls-ink-2);
    opacity: .92;
  }

  .dim {
    opacity: .45;
  }
</style>
