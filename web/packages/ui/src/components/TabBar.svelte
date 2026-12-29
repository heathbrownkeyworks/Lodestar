<script>
  // The sections of a menu, side by side. The lit line under the chosen one slides to it, with the lodestar's
  // mark at its middle; the chosen tab stands in a lit niche and its icon is lit in its stone's colour.
  //   tabs       [{ id, label, icon, art, count, disabled }]: icon a line icon, art a painted one in its
  //              place; disabled a tab that cannot be gone to now
  //   stacked    the icon stands over the word, for a row of many: the kinds of thing in a list
  //   tight      with stacked: only the chosen tab's word shows, so a row of many fits a narrow plate
  //   align      'center', or 'start' for the tabs to stand from the left end: the kinds of thing in a list,
  //              over the rows' own icons
  //   selected   the chosen tab's id
  //   onselect   (id): the mouse chose one. The keys and the pad are the page's: it sets selected.
  //   size       'large' for a menu's sections, 'small' for the parts of one section
  //   keys, pad  what steps back and on, as printed, for the hints at the two ends: ['Q', 'E'], ['LB', 'RB']
  //   device     'auto', 'keys' or 'pad' (Hint.svelte)
  import { onMount, tick } from 'svelte';
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';
  import Hint from './Hint.svelte';

  let { tabs = [], selected = $bindable(), onselect, size = 'large', stacked = false, tight = false, align = 'center', keys = [], pad = ['LB', 'RB'], device = 'auto' } = $props();

  const artSize = $derived(stacked ? (size === 'large' ? 56 : tight ? 46 : 40) : size === 'large' ? 46 : 28);

  let strip;
  let mark = $state({ x: 0, w: 0, shown: false });

  // The line goes under the chosen tab's words.
  function place() {
    const label = strip?.querySelector('[aria-selected="true"] .label');
    if (!label) {
      mark = { ...mark, shown: false };
      return;
    }
    const here = label.getBoundingClientRect();
    const frame = strip.getBoundingClientRect();
    mark = { x: here.left - frame.left, w: here.width, shown: true };
  }

  $effect(() => {
    selected;
    tabs;
    tick().then(place);
  });

  onMount(() => {
    document.fonts?.ready?.then(place);
    window.addEventListener('resize', place);
    // The strip takes its size late: when the page first comes up, and when a theme sets the tabs in another
    // typeface. Without this the line could stay at no width under the first tab.
    const watch = typeof ResizeObserver === 'function' ? new ResizeObserver(place) : null;
    watch?.observe(strip);
    return () => {
      window.removeEventListener('resize', place);
      watch?.disconnect();
    };
  });

  function choose(id) {
    selected = id;
    onselect?.(id);
  }
</script>

<nav class="tabs {size} {align}" class:stacked class:tight>
  {#if keys[0] || pad[0]}<Hint keys={keys.slice(0, 1)} pad={pad.slice(0, 1)} {device} />{/if}
  <div class="strip" role="tablist" bind:this={strip}>
    {#each tabs as tab (tab.id)}
      <button class="tab" data-part="tab" role="tab" aria-selected={tab.id === selected} disabled={tab.disabled} onclick={() => choose(tab.id)}>
        {#if tab.art}<span class="icon art"><Art name={tab.art} size={artSize} glow lit={tab.id === selected} /></span>
        {:else if tab.icon}<span class="icon"><Icon name={tab.icon} size={size === 'large' ? 24 : 20} /></span>{/if}
        <span class="label">{tab.label}</span>
        {#if tab.count != null}<span class="count">{tab.count}</span>{/if}
      </button>
    {/each}
    <span class="mark" data-part="underline" class:shown={mark.shown} style:transform="translateX({mark.x}px) scaleX({mark.w / 100})"></span>
    <span class="pip" class:shown={mark.shown} style:transform="translateX({mark.x + mark.w / 2}px) rotate(45deg)"></span>
  </div>
  {#if keys[1] || pad[1]}<Hint keys={keys.slice(1, 2)} pad={pad.slice(1, 2)} {device} />{/if}
</nav>

<style>
  .tabs {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
  }

  .strip {
    position: relative;
    display: flex;
    align-items: stretch;
    margin: 0 var(--ls-s4);
  }

  /* From the left end: the first tab's icon stands over the rows' icons. */
  .start {
    justify-content: flex-start;
  }

  .start .strip {
    margin-left: 0;
  }

  .tab {
    position: relative;
    display: flex;
    align-items: center;
    margin: 0;
    padding: calc(var(--u) * 10) calc(var(--u) * 30) calc(var(--u) * 14);
    border: 0;
    font: inherit;
    font-size: calc(var(--u) * 22);
    font-weight: 400;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    background: none;
    cursor: pointer;
    white-space: nowrap;
    transition: color var(--ls-t2) ease;
  }

  .tab:disabled {
    opacity: .35;
    cursor: default;
  }

  .small .tab {
    padding: calc(var(--u) * 8) calc(var(--u) * 18) calc(var(--u) * 10);
    font-size: calc(var(--u) * 16);
    font-weight: 500;
  }

  /* The icon over the word. */
  .stacked .tab {
    flex-direction: column;
    justify-content: flex-end;
    padding: calc(var(--u) * 8) calc(var(--u) * 16) calc(var(--u) * 12);
    font-size: calc(var(--u) * 13);
    font-weight: 500;
    letter-spacing: .12em;
  }

  .stacked.large .tab {
    padding: calc(var(--u) * 10) calc(var(--u) * 26) calc(var(--u) * 14);
    font-size: calc(var(--u) * 17);
  }

  /* The chosen tab's own light, a niche: a wash rising from the line, and a line up each side that fades out. */
  .tab::before {
    content: '';
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(0deg, rgba(255, 255, 255, .42), rgba(255, 255, 255, 0)) left bottom / 1px 70% no-repeat,
      linear-gradient(0deg, rgba(255, 255, 255, .42), rgba(255, 255, 255, 0)) right bottom / 1px 70% no-repeat,
      radial-gradient(ellipse 70% 90% at 50% 100%, rgba(var(--ls-ice-rgb), .2), rgba(var(--ls-ice-rgb), 0)),
      linear-gradient(0deg, rgba(255, 255, 255, .09), rgba(255, 255, 255, 0) 80%);
    opacity: 0;
    transition: opacity var(--ls-t3) ease;
  }

  /* A small diamond between one section and the next. */
  .large .tab + .tab::after {
    content: '';
    position: absolute;
    top: 50%;
    left: 0;
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin: calc(var(--u) * -2.5) 0 0 calc(var(--u) * -2.5);
    background: var(--ls-metal-soft);
    transform: rotate(45deg);
  }

  .tab:hover {
    color: var(--ls-ink-2);
  }

  .tab[aria-selected='true'] {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 18) rgba(var(--ls-ice-rgb), .55);
  }

  .tab[aria-selected='true']::before {
    opacity: 1;
  }

  .tab:active .label {
    transform: translateY(1px);
  }

  .icon {
    position: relative;
    margin-right: calc(var(--u) * 12);
  }

  /* A painted icon is quiet until its tab is the chosen one, or the pointer is on it. */
  .art {
    opacity: .72;
    transition: opacity var(--ls-t2) ease;
  }

  .tab:hover .art {
    opacity: .85;
  }

  .tab[aria-selected='true'] .art {
    opacity: 1;
  }

  .stacked .icon {
    margin: 0 0 calc(var(--u) * 5);
  }

  /* Icons side by side, and the chosen one's word under it. */
  .tight .tab {
    padding: calc(var(--u) * 8) calc(var(--u) * 9) calc(var(--u) * 30);
  }

  .tight .icon {
    margin: 0;
  }

  .tight .label {
    position: absolute;
    left: 50%;
    bottom: calc(var(--u) * 9);
    transform: translateX(-50%);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .tight .tab[aria-selected='true'] .label {
    opacity: 1;
  }

  .tight .tab:active .label {
    transform: translateX(-50%) translateY(1px);
  }

  .label {
    position: relative;
  }

  .count {
    position: relative;
    margin-left: calc(var(--u) * 10);
    padding: 0 calc(var(--u) * 6);
    font-size: calc(var(--u) * 13);
    font-weight: 600;
    letter-spacing: .04em;
    line-height: calc(var(--u) * 20);
    color: var(--ls-canvas);
    background: var(--ls-ice);
  }

  /* 100px wide, and scaled to the width of the words. */
  .mark {
    position: absolute;
    left: 0;
    bottom: 0;
    width: 100px;
    height: 2px;
    background: var(--ls-gradient-flat);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 26) var(--ls-glow-far);
    transform-origin: left center;
    opacity: 0;
    transition: transform var(--ls-t3) var(--ls-ease-out), opacity var(--ls-t2) ease;
  }

  .mark.shown {
    opacity: 1;
  }

  /* The lodestar's mark, at the middle of the line. */
  .pip {
    position: absolute;
    left: 0;
    bottom: 0;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin: 0 0 calc(var(--u) * -2.5) calc(var(--u) * -3.5);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-near), 0 0 calc(var(--u) * 22) var(--ls-glow-far);
    opacity: 0;
    transition: transform var(--ls-t3) var(--ls-ease-out), opacity var(--ls-t2) ease;
  }

  .pip.shown {
    opacity: 1;
  }

  /* On a stacked tab the count sits at the icon's corner. */
  .stacked .count {
    position: absolute;
    top: calc(var(--u) * 4);
    right: calc(var(--u) * 6);
    margin: 0;
  }

  /* The whole strip stands on a hairline. */
  .strip::after {
    content: '';
    position: absolute;
    left: calc(var(--u) * -40);
    right: calc(var(--u) * -40);
    bottom: 0;
    height: 1px;
    background: var(--ls-rule-soft);
  }

  /* From the left end, the hairline starts under the first tab and fades out to the right. */
  .start .strip::after {
    left: 0;
    background: var(--ls-rule-lead);
  }
</style>
