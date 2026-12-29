<script>
  // What the editor has done, oldest first: every stroke, mask, clear and import, with the head as it was
  // before them at the top. `at` is the last applied: it is marked, and what comes after it (undone, and can be
  // done again) is dimmed. A click goes to any of them.
  //   history   { at, limit, items: [{ brush, vertices, mirror, part, kind }] }
  //   ongo      (at): go to the item at `at`, -1 for the head as it was
  //   ready     the editor is made: before, an empty history says nothing
  import List from '@lodestar/ui/List.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Glyph from './Glyph.svelte';
  import { BRUSHES, MARKS, brushName, count } from './glyphs.js';

  let { history = { at: -1, limit: 0, items: [] }, ongo, ready = true } = $props();

  const items = $derived(history.items?.length ? [{ start: true }, ...history.items] : []);
  const at = $derived(history.at ?? -1);

  // The light follows the applied item whenever the history changes, so it is in view; the mouse moves it.
  let light = $state(0);
  $effect(() => {
    light = at + 1;
  });

  const KINDS = { clear: 'Cleared', import: 'Imported' };
  const labelOf = (item) => KINDS[item.kind] ?? brushName(item.brush);
  const glyphOf = (item) => (item.kind === 'clear' ? MARKS.clear : item.kind === 'import' ? MARKS.import : (BRUSHES[item.brush]?.glyph ?? MARKS.file));
</script>

<div class="history">
  <List
    bind:selected={light}
    {items}
    rowHeight={60}
    label="Sculpt history"
    quiet
    onpick={(_, index) => ongo?.(index - 1)}
  >
    {#snippet row(item, { index })}
      {@const step = index - 1}
      <div class="step" class:start={item.start} class:now={step === at} class:undone={step > at}>
        <span class="number">{item.start ? '' : index}</span>
        <span class="mark"><Glyph paths={item.start ? MARKS.start : glyphOf(item)} size={22} /></span>
        <span class="names">
          <span class="what">
            {item.start ? 'As the head was' : labelOf(item)}
            {#if item.mirror && !item.start && item.kind !== 'clear' && item.kind !== 'import'}<span class="m" title="Mirrored">M</span>{/if}
          </span>
          <span class="sub">
            {#if item.start}Before the first change{:else}{count(item.vertices ?? 0)} vertices{#if item.part}<span class="dot"></span><span class="part">{item.part}</span>{/if}{/if}
          </span>
        </span>
        {#if step === at}<span class="tag">Now</span>{:else if step > at}<span class="tag faint">Undone</span>{/if}
      </div>
    {/snippet}
  </List>
  {#if !items.length && ready}
    <div class="none">
      <Empty icon="lodestar" title="Nothing sculpted yet" note="Drag across the head with the left mouse button. Every stroke lands here, and you can go back to any of them." />
    </div>
  {/if}
</div>

<style>
  .history {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .none {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
  }

  .step {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    width: 100%;
    height: 100%;
    padding: 0 var(--ls-s4) 0 var(--ls-s3);
    box-sizing: border-box;
    transition: opacity var(--ls-t2) ease;
  }

  .step.undone {
    opacity: .42;
  }

  .number {
    flex: none;
    width: calc(var(--u) * 34);
    text-align: right;
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-faint);
  }

  .mark {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 36);
    height: calc(var(--u) * 36);
    color: var(--ls-ink-2);
    border: 1px solid var(--ls-hairline);
    border-radius: 50%;
    box-sizing: border-box;
  }

  .now .mark {
    color: var(--ls-ice);
    border-color: rgba(var(--ls-ice-rgb), .7);
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .45);
  }

  .names {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
  }

  .what {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .now .what {
    color: var(--ls-ink);
  }

  .m {
    padding: 0 calc(var(--u) * 5);
    font-size: calc(var(--u) * 12);
    font-weight: 500;
    line-height: calc(var(--u) * 17);
    color: var(--ls-ice);
    border: 1px solid rgba(var(--ls-ice-rgb), .45);
    border-radius: var(--ls-radius);
  }

  .sub {
    display: flex;
    align-items: center;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-faint);
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 3);
    height: calc(var(--u) * 3);
    margin: 0 calc(var(--u) * 7);
    background: var(--ls-metal-soft);
    transform: rotate(45deg);
  }

  .part {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .tag {
    flex: none;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
  }

  .tag.faint {
    color: var(--ls-faint);
  }
</style>
