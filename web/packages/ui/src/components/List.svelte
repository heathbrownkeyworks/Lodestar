<script>
  // A list of any length. Only the rows in its window are drawn, so a thousand cost what twenty do. The page
  // scrolls it: the host draws no scroll bar, so the list keeps the chosen row in view, takes the wheel and
  // draws its own bar. The light on the chosen row slides from row to row.
  //
  //   items       the rows' data
  //   selected    the chosen row's index (bind it)
  //   row         snippet (item, { index, selected }): what a row shows. Row.svelte is the usual one.
  //   empty       snippet: what shows when there are no items
  //   rowHeight   in screen units (--u, what is in a frame). Every row is this tall.
  //   key         (item): what tells one item from another, when the items change while the list is up
  //   onselect    (item, index): the chosen row changed, by the keys, the pad or the mouse
  //   onpick      (item, index): the mouse clicked a row
  //   onaltpick   (item, index): the right mouse button was pressed on a row. With it, the list keeps the
  //               page's context menu from the right button.
  //   label       what the list is, for the accessibility tree
  //   quiet       the keys are in another list beside this one: the light on the chosen row is dimmer
  //   hoverSelect false keeps pointer hover from moving `selected` (only clicking calls onpick)
  //   place       where this list is, by menu, side and tab: 'inventory/0/all'. The list remembers its chosen
  //               row and its scroll there (memory.js), and finds them again whenever it comes to a place: as
  //               it is made, and as the page gives it another. It tells the page with onselect.
  //   same        (item): what an item is, for finding its row again in a list that has changed since: its
  //               name and kind, a form id. key by default. A row that is gone is found by where it stood.
  //   skip        (item): true for a row that cannot be chosen, a heading over a group of rows. The keys step
  //               over it and the mouse passes it by.
  //   scrolls     bind it to know whether the list scrolls, and so draws its bar: headings over columns
  //               leave its room at their right.
  //
  // The keys and the pad are the page's. It hands them on: list.act(action, event) with 'up', 'down',
  // 'pageUp', 'pageDown', 'first' or 'last' moves the chosen row, and is true when it was the list's to take.
  import { onMount, untrack } from 'svelte';
  import Scrollbar from './Scrollbar.svelte';
  import { pointerMoved } from '../index.js';
  import { recall, remember, placeOf } from '../memory.js';
  import { unit as unitPx, onUnit } from '../unit.js';

  let { items = [], selected = $bindable(0), row, empty, rowHeight = 56, key, onselect, onpick, onaltpick, label = '', quiet = false, hoverSelect = true, place = '', same = key, skip, scrolls = $bindable(false) } = $props();

  const spare = 4; // rows drawn beyond each end of the window, which a glide brings into view
  const glideMs = 140;
  const glideEase = 'cubic-bezier(.2, .8, .2, 1)';

  let frame;
  let glider = $state(); // bound to the rows' box, which is drawn only while there are rows
  let gliding;
  let snapRaf1 = 0;
  let snapRaf2 = 0;
  let byPointer = false;
  let unit = $state(1); // pixels to a screen unit (--u)
  let height = $state(0); // of the window, in pixels
  let top = $state(0); // how far the list is scrolled, in pixels
  let snap = $state(false); // the light jumps, for a move too far to slide

  const tall = $derived(Math.max(1, rowHeight * unit));
  const total = $derived(items.length * tall);
  // How far it scrolls. Rows that overrun the window by less than a pixel (a window of exactly so many rows
  // whose unit is not a whole pixel) are taken to fit: no bar, and no scroll.
  const most = $derived(total - height >= 1 ? total - height : 0);
  $effect(() => {
    scrolls = most > 0;
  });
  const first = $derived(Math.max(0, Math.floor(top / tall) - spare));
  const last = $derived(Math.min(items.length, Math.ceil((top + height) / tall) + spare));
  const shown = $derived(items.slice(first, last));

  function measure() {
    unit = unitPx();
    height = frame?.clientHeight ?? 0;
  }

  // How far the rows are from where they belong, mid-glide.
  function adrift() {
    if (!glider) return 0;
    const matrix = /matrix\(([^)]+)\)/.exec(getComputedStyle(glider).transform);
    return matrix ? parseFloat(matrix[1].split(',')[5]) || 0 : 0;
  }

  function cancelSnap() {
    if (snapRaf1) {
      cancelAnimationFrame(snapRaf1);
      snapRaf1 = 0;
    }
    if (snapRaf2) {
      cancelAnimationFrame(snapRaf2);
      snapRaf2 = 0;
    }
  }

  // The window moves at once, and the rows glide to it from where they were: a short move only, which the
  // spare rows cover.
  function scrollTo(next, glide = true) {
    next = Math.min(most, Math.max(0, next));
    const by = next - top;
    if (!by) return;
    const from = glider?.animate && glide ? by + adrift() : 0;
    gliding?.cancel();
    cancelSnap();
    top = next;
    if (from && Math.abs(from) <= spare * tall) {
      snap = false;
      gliding = glider.animate([{ transform: `translateY(${from}px)` }, { transform: 'translateY(0)' }], { duration: glideMs, easing: glideEase });
    } else {
      snap = true;
      snapRaf1 = requestAnimationFrame(() => {
        snapRaf1 = 0;
        snapRaf2 = requestAnimationFrame(() => {
          snapRaf2 = 0;
          snap = false;
        });
      });
    }
  }

  // The chosen row stays in view, with the next one showing beyond it while there is one.
  $effect(() => {
    const at = selected;
    const size = tall;
    const room = height;
    const count = items.length;
    untrack(() => {
      if (byPointer) {
        byPointer = false;
        return;
      }
      if (!room || at < 0 || at >= count) return;
      const margin = room > size * 3 ? size : 0;
      if (at * size - margin < top) scrollTo(at * size - margin);
      else if ((at + 1) * size + margin > top + room) scrollTo((at + 1) * size + margin - room);
    });
  });

  // Come to a place: the row and the scroll it was left with there. A list with nothing in it has nothing to
  // find, and is found again once it has.
  let placed = '';
  const idOf = (item) => (same ? same(item) : undefined);
  $effect(() => {
    const where = place;
    const count = items.length;
    const room = height;
    untrack(() => {
      if (!where || where === placed || !count || !room) return;
      placed = where;
      const to = placeOf(where, items, idOf);
      if (to < 0) return;
      const target = nearest(to, 1);
      const savedTop = recall(where)?.top;
      top = Math.min(most, Math.max(0, Number.isFinite(savedTop) ? savedTop : 0));
      if (target >= 0 && target !== selected) choose(target);
    });
  });

  // And what it is left with there now.
  $effect(() => {
    const where = place;
    const at = selected;
    const item = items[at];
    const scrolled = top;
    const room = height;
    untrack(() => {
      if (where && where === placed && item && room) remember(where, { id: idOf(item), at, top: scrolled });
    });
  });

  // Fewer items than before: the window may be past the end.
  $effect(() => {
    if (untrack(() => top) > most) top = most;
  });

  // The row a step of `by` from `from` lands on, over rows that cannot be chosen; `from` itself when there is
  // none that way.
  function stepFrom(from, by) {
    for (let at = from + by; at >= 0 && at < items.length; at += by) if (!skip?.(items[at])) return at;
    return from;
  }

  // The nearest row that can be chosen to `at`, looking `by` first: -1 when there is none.
  function nearest(at, by) {
    if (at < 0 || at >= items.length) return -1;
    if (!skip?.(items[at])) return at;
    const on = stepFrom(at, by);
    if (on !== at) return on;
    const back = stepFrom(at, -by);
    return back !== at ? back : -1;
  }

  function choose(next) {
    if (next < 0 || next === selected) return;
    selected = next;
    onselect?.(items[next], next);
  }

  export function act(action, event = {}) {
    const count = items.length;
    if (!count) return false;
    const page = Math.max(1, Math.floor(height / tall) - 1);
    const firstOne = nearest(0, 1);
    const lastOne = nearest(count - 1, -1);
    if (action === 'up') choose(stepFrom(selected, -1) !== selected ? stepFrom(selected, -1) : event.repeat ? firstOne : lastOne);
    else if (action === 'down') choose(stepFrom(selected, 1) !== selected ? stepFrom(selected, 1) : event.repeat ? lastOne : firstOne);
    else if (action === 'pageUp') choose(nearest(Math.max(0, selected - page), -1));
    else if (action === 'pageDown') choose(nearest(Math.min(count - 1, selected + page), 1));
    else if (action === 'first') choose(firstOne);
    else if (action === 'last') choose(lastOne);
    else return false;
    return true;
  }

  // The row under the pointer, or -1.
  function rowAt(event) {
    const at = Math.floor((event.clientY - frame.getBoundingClientRect().top + top) / tall);
    return at >= 0 && at < items.length ? at : -1;
  }

  // The mouse chooses the row it is on, and the list does not scroll for it.
  function point(event) {
    const at = rowAt(event);
    if (at < 0 || at === selected || skip?.(items[at])) return;
    byPointer = true;
    choose(at);
  }

  function onMove(event) {
    if (hoverSelect && pointerMoved(event)) point(event);
  }

  function onWheel(event) {
    scrollTo(top + Math.sign(event.deltaY) * tall * 3);
    if (hoverSelect) point(event);
  }

  function onClick(event) {
    const at = rowAt(event);
    if (at < 0 || skip?.(items[at])) return;
    if (hoverSelect) point(event);
    onpick?.(items[at], at);
  }

  // The right button, on its press, as the sculpt view takes it in the game.
  function onDown(event) {
    if (event.button !== 2 || !onaltpick) return;
    const at = rowAt(event);
    if (at < 0 || skip?.(items[at])) return;
    point(event);
    onaltpick(items[at], at);
  }

  onMount(() => {
    measure();
    const unwatch = onUnit(measure);
    const watch = window.ResizeObserver ? new ResizeObserver(measure) : null;
    watch?.observe(frame);
    return () => {
      cancelSnap();
      gliding?.cancel();
      unwatch();
      watch?.disconnect();
    };
  });
</script>

<div class="list" class:above={top > 1} class:below={top < most - 1} class:click-only={!hoverSelect}>
  <!-- svelte-ignore a11y_click_events_have_key_events -->
  <div class="frame" bind:this={frame} role="listbox" aria-label={label} tabindex="-1" onmousemove={onMove} onwheel={onWheel} onclick={onClick} onmousedown={onDown} oncontextmenu={(event) => onaltpick && event.preventDefault()}>
    {#if items.length}
      {#if selected >= 0 && selected < items.length}
        <div class="light" class:snap class:quiet style:height="{tall}px" style:transform="translateY({selected * tall - top}px)">
          <span class="bar"></span>
        </div>
      {/if}
      <div class="glider" bind:this={glider}>
        <div class="rows" style:transform="translateY({first * tall - top}px)">
          {#each shown as item, at (key ? key(item) : first + at)}
            <div class="row" class:skip={skip?.(item)} role={skip?.(item) ? 'presentation' : 'option'} aria-selected={skip?.(item) ? undefined : first + at === selected} style:height="{tall}px">
              {@render row?.(item, { index: first + at, selected: first + at === selected })}
            </div>
          {/each}
        </div>
      </div>
    {:else}
      <div class="empty">{@render empty?.()}</div>
    {/if}
  </div>
  {#if most > 0}
    <Scrollbar top={top / total} size={height / total} onseek={(part) => scrollTo(part * total, false)} />
  {/if}
</div>

<style>
  .list {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
  }

  .frame {
    position: relative;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    outline: none;
  }

  /* Rows fade out at an end that has more beyond it. */
  .above .frame {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .frame {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .frame {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  .glider,
  .rows,
  .light {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
  }

  .row {
    position: relative;
    display: flex;
    align-items: center;
    box-sizing: border-box;
    cursor: pointer;
  }

  .row.skip {
    cursor: default;
  }

  .click-only .row:not(.skip):hover {
    background: rgba(var(--ls-ice-rgb), .07);
  }

  /* The light on the chosen row: a wash with ice gathered at its left, a line over and under it that fades to
     the right, and a lit bar at the left. */
  .light {
    box-sizing: border-box;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    pointer-events: none;
    transition: transform .14s cubic-bezier(.2, .8, .2, 1);
  }

  .light.quiet {
    opacity: .4;
  }

  .light.snap {
    transition: none;
  }

  .bar {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .empty {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
  }
</style>
