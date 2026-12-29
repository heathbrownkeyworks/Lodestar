<script>
  // A mod's page as its script built it: the options in SkyUI's two columns, even places down the left and odd
  // ones down the right, each row as tall as the next so a row's two options stand side by side as the mod's
  // author laid them. A picture the mod shows in place of options (its logo) stands in the middle. The page
  // scrolls itself, as a list does: the host draws no scroll bar.
  //   page       the page as the plugin sends it: { title, options, content }
  //   places     page.options by place (nav.js)
  //   selected   the place the selection is on, or -1
  //   active     the keys are in the options, not in the list of pages
  //   modName    for a logo that cannot be drawn
  //   busy       the places of options chosen that the mod is still working on
  //   onpick     (place): the mouse clicked an option
  //   onhover    (place): the pointer came onto an option
  import { onMount } from 'svelte';
  import { listWindow, pointerMoved } from '@lodestar/ui';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import Seal from './Seal.svelte';
  import { runs, breaksIn, formatValue, hex, keyOf, letterOf } from './text.js';
  import { standable } from './nav.js';

  let { page, places = [], selected = -1, busy = [], active = false, modName = '', onpick, onhover } = $props();

  // Every row of the page, as pairs: [left, right], up to the last option.
  const rows = $derived.by(() => {
    const out = [];
    for (let i = 0; i < places.length; i += 2) out.push([places[i], places[i + 1]]);
    return out;
  });

  const content = $derived(page?.content);
  const hasOptions = $derived(places.some((o) => o && o.type > 0));

  let frame = $state();
  let bar = $state(null);

  // Keeps the selected option's row in the window, with a row of room beyond it while there is one.
  $effect(() => {
    if (!frame || selected < 0) return;
    const row = frame.querySelector(`[data-row="${Math.floor(selected / 2)}"]`);
    if (!row) return;
    const room = row.offsetHeight;
    const top = row.offsetTop - frame.offsetTop;
    if (top - room < frame.scrollTop) frame.scrollTop = Math.max(0, top - room);
    else if (top + 2 * room > frame.scrollTop + frame.clientHeight) frame.scrollTop = top + 2 * room - frame.clientHeight;
    bar = listWindow(frame);
  });

  $effect(() => {
    void rows;
    if (frame) requestAnimationFrame(() => (bar = listWindow(frame)));
  });

  function wheel(event) {
    if (!frame) return;
    const row = frame.querySelector('[data-row]');
    frame.scrollTop += Math.sign(event.deltaY) * (row?.offsetHeight ?? 50) * 3;
    bar = listWindow(frame);
  }

  function seek(top) {
    frame.scrollTop = top * frame.scrollHeight;
    bar = listWindow(frame);
  }

  onMount(() => {
    const resize = () => (bar = listWindow(frame));
    window.addEventListener('resize', resize);
    return () => window.removeEventListener('resize', resize);
  });
</script>

{#snippet text(markup, breakable = false)}
  {#each runs(markup) as run}<span class="run" class:bold={run.bold} class:italic={run.italic} style:color={run.color || null}>{breakable ? breaksIn(run.text) : run.text}</span>{/each}
{/snippet}

{#snippet cell(option)}
  {#if !option || option.type === 0}
    <div class="cell empty"></div>
  {:else if option.type === 1}
    <div class="cell header" class:hidden={option.flags & 2} class:disabled={option.flags & 1}>
      <span class="head">{@render text(option.text, true)}</span>
    </div>
  {:else}
    {@const here = option.index === selected}
    <!-- svelte-ignore a11y_click_events_have_key_events -->
    <div
      class="cell option"
      class:selected={here}
      class:quiet={here && !active}
      class:working={busy.includes(option.index)}
      aria-busy={busy.includes(option.index)}
      class:hidden={option.flags & 2}
      class:disabled={option.flags & 1}
      role="button"
      tabindex="-1"
      aria-label={option.text}
      onmousemove={(event) => pointerMoved(event) && standable(option) && onhover?.(option.index)}
      onclick={() => standable(option) && onpick?.(option.index)}
    >
      <span class="light"><span class="bar"></span></span>
      <span class="label">{@render text(option.text)}</span>
      <span class="control">
        {#if option.type === 3}
          <span class="still"><Toggle checked={option.number === 1} selected={here} busy={busy.includes(option.index)} disabled={!!(option.flags & 1)} label={option.text} /></span>
        {:else if option.type === 4}
          <span class="value number">{formatValue(option.value, option.number)}</span>
          <span class="mark"><Icon name="right" size={14} /></span>
        {:else if option.type === 5}
          <span class="value">{@render text(option.value)}</span>
          <span class="mark"><Icon name="down" size={14} /></span>
        {:else if option.type === 6}
          <span class="swatch" style:background={hex(option.number)}></span>
          <span class="value code">{hex(option.number).toUpperCase()}</span>
        {:else if option.type === 7}
          {@const key = keyOf(option.key)}
          {#if key}<KeyCap label={key.label} pad={key.pad} />{:else}<span class="value none">Not set</span>{/if}
        {:else if option.type === 8}
          <span class="value typed">{@render text(option.value)}</span>
        {:else if option.value}
          <span class="value">{@render text(option.value)}</span>
        {/if}
      </span>
    </div>
  {/if}
{/snippet}

<div class="options">
  {#if content}
    <div class="content" class:alone={!hasOptions}>
      {#if content.url}
        <img src={content.url} alt="" style:max-width={content.width ? `calc(var(--u) * ${content.width})` : null} />
      {:else}
        <!-- A picture the page cannot draw (a Flash movie): the mod's seal and name in its place. -->
        <div class="stand-in">
          <Seal text={letterOf(modName)} size={120} lit glow />
          <div class="stand-name">{modName}</div>
        </div>
      {/if}
    </div>
  {/if}
  {#if hasOptions}
    <div class="window">
      <div class="frame" bind:this={frame} onwheel={wheel}>
        {#each rows as [left, right], r (r)}
          <div class="row" data-row={r}>
            {@render cell(left)}
            {@render cell(right)}
          </div>
        {/each}
      </div>
      {#if bar}<Scrollbar top={bar.top} size={bar.size} onseek={seek} />{/if}
    </div>
  {/if}
</div>

<style>
  .options {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  /* The mod's picture: in the middle of the page when it stands alone, above the options when it does not. */
  .content {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    padding: var(--ls-s4) 0;
  }

  .content.alone {
    flex: 1;
  }

  .content img {
    display: block;
    max-height: calc(var(--u) * 520);
    max-width: 100%;
  }

  .content:not(.alone) img {
    max-height: calc(var(--u) * 180);
  }

  .stand-in {
    display: flex;
    flex-direction: column;
    align-items: center;
  }

  .stand-name {
    margin-top: var(--ls-s5);
    font-size: var(--ls-text-title);
    font-weight: 300;
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
  }

  .window {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .frame {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    padding-right: var(--ls-s4);
  }

  /* A row: a place of each column, side by side, the gutter between them. */
  .row {
    display: flex;
  }

  .cell {
    position: relative;
    display: flex;
    align-items: center;
    flex: 1 1 0;
    min-width: 0;
    min-height: calc(var(--u) * 54);
    box-sizing: border-box;
  }

  .cell + .cell {
    margin-left: calc(var(--u) * 36);
  }

  .hidden {
    visibility: hidden;
  }

  /* An empty place is padded as an option is, so both columns keep the same width on every row. */
  .empty {
    padding: 0 var(--ls-s4);
  }

  /* A header: small capitals in the theme's ice over a rule that fades out, at the foot of its place. */
  .header {
    align-items: flex-end;
    padding: 0 var(--ls-s4) calc(var(--u) * 9) var(--ls-s4);
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0.45), rgba(var(--ls-ice-rgb), 0.12) 60%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat;
  }

  /* A header longer than its column wraps, between any two letters if it has no spaces: mods write column legends
     into headers ("Curr.father]SpermCount[Concept.%]Ttl.Births", Fertility Mode), and none of it may be cut. */
  .head {
    overflow-wrap: anywhere;
    line-height: 1.35;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
  }

  /* An option: its name at the left, what it is set to at the right, as a setting of the game's (Field.svelte). */
  .option {
    padding: calc(var(--u) * 6) var(--ls-s4);
    cursor: pointer;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, 0.07) 12%, rgba(255, 255, 255, 0.07) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .light {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), 0.24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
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

  .selected .light {
    opacity: 1;
  }

  /* The keys are in the list of pages: the option they left keeps a dimmer light. */
  .quiet .light {
    opacity: 0.4;
  }

  .label {
    position: relative;
    flex: 1 1 auto;
    min-width: 0;
    margin-right: var(--ls-s4);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
    transition:
      color var(--ls-t2) ease,
      transform var(--ls-t2) var(--ls-ease-out);
  }

  .selected .label {
    color: var(--ls-ink);
    transform: translateX(calc(var(--u) * 5));
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), 0.5);
  }

  .control {
    position: relative;
    display: flex;
    align-items: center;
    flex: 0 1 auto;
    min-width: 0;
    max-width: 55%;
    color: var(--ls-ink-2);
  }

  /* What the option is set to: in the theme's ice when chosen, as the game's settings show a value. */
  .value {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .selected .value {
    color: var(--ls-ink);
  }

  .number {
    font-variant-numeric: tabular-nums;
  }

  .none {
    color: var(--ls-faint);
    font-style: italic;
  }

  .typed {
    padding: 0 calc(var(--u) * 4) calc(var(--u) * 2);
    border-bottom: 1px solid rgba(var(--ls-ice-rgb), 0.35);
  }

  .code {
    margin-left: calc(var(--u) * 10);
    letter-spacing: 0.04em;
  }

  .mark {
    display: flex;
    margin-left: calc(var(--u) * 8);
    color: var(--ls-mute);
  }

  .selected .mark {
    color: var(--ls-ice);
  }

  .swatch {
    flex: none;
    width: calc(var(--u) * 34);
    height: calc(var(--u) * 20);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.55);
    border-radius: calc(var(--u) * 3);
    box-shadow: 0 0 0 1px rgba(0, 0, 0, 0.6);
  }

  /* A text option the mod is still working on: its value waits, dimmed, until the mod is done. */
  .cell.working .value {
    animation: working 0.9s ease-in-out infinite alternate;
  }

  @keyframes working {
    from {
      opacity: 1;
    }
    to {
      opacity: 0.4;
    }
  }

  /* The toggle shows its state; the row, not the toggle, takes the click. */
  .still {
    display: flex;
    pointer-events: none;
  }

  .disabled .label,
  .disabled .control {
    opacity: 0.45;
  }

  .bold {
    font-weight: 600;
  }

  .italic {
    font-style: italic;
  }
</style>
