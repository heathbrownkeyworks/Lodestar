<script>
  // The mirror the head is seen in: a square window the page leaves clear, where the plugin draws skee's
  // picture of the head it sculpts (img://headMesh). Nothing is painted inside it but a faint guide at the
  // pointer: skee draws the brush itself, in 3D, inside the picture.
  //
  // The page tells the plugin where the window is (view|left|top|width|height, screen pixels) as it comes,
  // whenever its size or place changes, and the mouse there is the editor's:
  //   left drag             a stroke of the brush in hand (paint|begin, move, end; hit answers begin)
  //   right drag            turns skee's camera round the head (orbit)
  //   Shift + right, middle moves it sideways (pan)
  //   wheel                 nearer or farther (distance|-1 or |1)
  // Places are fractions of the window from its top left. At most one move goes a frame: inflate, deflate and
  // smooth act once for each.
  //   game      { send, on }
  //   status    'waiting' (the editor is being made), 'on', or 'off' (it could not be made)
  //   brush     the brush in hand's name, and mirror, for the caption
  //   onretry   make the editor again
  //   onhole    ({ left, top, width, height }): where the window is now, in pixels, for a matte round it
  import { onMount } from 'svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Glyph from './Glyph.svelte';
  import { MARKS } from './glyphs.js';

  let { game, status = 'waiting', brush = '', mirror = false, compact = false, onretry, onhole } = $props();

  let cell;
  let caption;
  let glass = $state();
  let side = $state(0); // the window's side, in pixels

  // ---- Where the window is ----

  function fit() {
    if (!cell) return;
    const room = cell.clientHeight - (caption?.offsetHeight ?? 0);
    side = Math.max(0, Math.floor(Math.min(cell.clientWidth, room)));
  }

  let told = '';
  function tell() {
    if (!glass) return;
    const box = glass.getBoundingClientRect();
    if (box.width < 1) return;
    onhole?.({ left: box.left, top: box.top, width: box.width, height: box.height });
    const text = `view|${Math.round(box.left)}|${Math.round(box.top)}|${Math.round(box.width)}|${Math.round(box.height)}`;
    if (text === told) return;
    told = text;
    game.send(text);
  }

  // The window can move with nothing resized (the page's plates rising into place, a font arriving): it is
  // watched each frame for a while after anything that may move it.
  let watchUntil = 0;
  let watching = 0;
  function watch(ms = 900) {
    watchUntil = Math.max(watchUntil, performance.now() + ms);
    if (watching) return;
    const step = () => {
      fit();
      tell();
      watching = performance.now() < watchUntil ? requestAnimationFrame(step) : 0;
    };
    watching = requestAnimationFrame(step);
  }

  // The page asks after it moved something round the window.
  export function measure() {
    watch(400);
  }

  // Safely clears any in-progress mouse gesture (e.g., when switching to live-face Preview).
  export function cancelGesture() {
    window.removeEventListener('mousemove', onDrag);
    window.removeEventListener('mouseup', onUp);
    if (frame) {
      cancelAnimationFrame(frame);
      frame = 0;
    }
    queued = null;
    if (gesture) {
      if (gesture.kind === 'paint' && !gesture.asking) game.send('paint|end');
      else if (gesture.kind === 'orbit' || gesture.kind === 'pan') game.send(`${gesture.kind}|end`);
    }
    gesture = null;
    guide = null;
  }

  // ---- The mouse ----

  const clamp = (n) => Math.min(1, Math.max(0, n));
  const num = (n) => n.toFixed(4);

  function place(event, inside = true) {
    const box = glass.getBoundingClientRect();
    const x = (event.clientX - box.left) / box.width;
    const y = (event.clientY - box.top) / box.height;
    return inside ? { x: clamp(x), y: clamp(y) } : { x, y };
  }

  // What waits for the next frame: the latest place of the gesture under way, or of the pointer.
  let queued = null; // { head, x, y }
  let frame = 0;
  function queue(head, at) {
    queued = { head, x: at.x, y: at.y };
    if (!frame) frame = requestAnimationFrame(flush);
  }
  function flush() {
    frame = 0;
    if (!queued) return;
    game.send(`${queued.head}|${num(queued.x)}|${num(queued.y)}`);
    queued = null;
  }
  // Sends what waits now, before a gesture's end.
  function flushNow() {
    if (frame) cancelAnimationFrame(frame);
    flush();
  }

  // The gesture under way: { kind: 'paint' | 'orbit' | 'pan', asking, ended, last }.
  let gesture = $state(null);
  let guide = $state(null); // the pointer in the window, in pixels, for the guide lines

  function onDown(event) {
    if (status !== 'on' || gesture) return;
    event.preventDefault();
    const kind = event.button === 0 ? 'paint' : event.button === 2 ? (event.shiftKey ? 'pan' : 'orbit') : event.button === 1 ? 'pan' : '';
    if (!kind) return;
    const at = place(event, kind === 'paint');
    queued = null;
    gesture = { kind, button: event.button, asking: kind === 'paint', ended: false, last: null };
    game.send(`${kind}|begin|${num(at.x)}|${num(at.y)}`);
    window.addEventListener('mousemove', onDrag);
    window.addEventListener('mouseup', onUp);
  }

  function onDrag(event) {
    if (!gesture) return;
    const at = place(event, gesture.kind === 'paint');
    point(event);
    if (gesture.kind === 'none') return;
    if (gesture.asking) gesture.last = at;
    else queue(`${gesture.kind}|move`, at);
  }

  function onUp(event) {
    if (!gesture || event.button !== gesture.button) return;
    window.removeEventListener('mousemove', onDrag);
    window.removeEventListener('mouseup', onUp);
    if (gesture.asking) {
      // The editor has not said yet whether the brush met the head: the end goes once it has.
      gesture.ended = true;
      return;
    }
    if (gesture.kind !== 'none') {
      flushNow();
      game.send(`${gesture.kind}|end`);
    }
    gesture = null;
  }

  // The answer to paint|begin.
  function onHit(met) {
    if (!gesture?.asking) return;
    if (!met) {
      // No stroke was begun: the rest of the drag is nothing, and it ends with no paint|end.
      gesture = gesture.ended ? null : { ...gesture, asking: false, kind: 'none' };
      return;
    }
    if (gesture.ended) {
      if (gesture.last) game.send(`paint|move|${num(gesture.last.x)}|${num(gesture.last.y)}`);
      game.send('paint|end');
      gesture = null;
      return;
    }
    const last = gesture.last;
    gesture = { ...gesture, asking: false, last: null };
    if (last) queue('paint|move', last);
  }

  function point(event) {
    const box = glass.getBoundingClientRect();
    const x = event.clientX - box.left;
    const y = event.clientY - box.top;
    guide = x >= 0 && y >= 0 && x <= box.width && y <= box.height ? { x, y } : null;
  }

  function onMove(event) {
    point(event);
    if (status !== 'on' || gesture) return;
    queue('hover', place(event));
  }

  function onLeave() {
    if (!gesture) guide = null;
  }

  function onWheel(event) {
    event.preventDefault();
    if (status !== 'on' || !event.deltaY) return;
    game.send(`distance|${event.deltaY < 0 ? -1 : 1}`);
  }

  onMount(() => {
    fit();
    watch(1200);
    const offHit = game.on('hit', onHit);
    const resized = () => watch(400);
    window.addEventListener('resize', resized);
    const seen = window.ResizeObserver ? new ResizeObserver(resized) : null;
    seen?.observe(cell);
    return () => {
      offHit();
      window.removeEventListener('resize', resized);
      window.removeEventListener('mousemove', onDrag);
      window.removeEventListener('mouseup', onUp);
      seen?.disconnect();
      if (frame) cancelAnimationFrame(frame);
      if (watching) cancelAnimationFrame(watching);
    };
  });

  const steering = $derived(gesture && (gesture.kind === 'orbit' || gesture.kind === 'pan'));
</script>

<div class="cell" class:compact bind:this={cell}>
  <div class="mirror" style:width="{side}px" style:height="{side}px">
    {#each ['', 'tr', 'br', 'bl'] as turn}<img class="knot {turn}" src="../../shared/icons/corner.png" alt="" draggable="false" />{/each}
    {#each ['top', 'right', 'bottom', 'left'] as edge}<span class="stud {edge}"></span>{/each}

    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <div
      class="glass {gesture?.kind ?? ''}"
      class:live={status === 'on'}
      bind:this={glass}
      onmousedown={onDown}
      onmousemove={onMove}
      onmouseleave={onLeave}
      onwheel={onWheel}
      oncontextmenu={(event) => event.preventDefault()}
    >
      {#each ['tl', 'tr', 'br', 'bl'] as corner}<span class="bracket {corner}"></span>{/each}
      {#if guide && status === 'on' && !steering}
        <span class="guide across" style:transform="translateY({guide.y}px)"></span>
        <span class="guide down" style:transform="translateX({guide.x}px)"></span>
      {/if}
      {#if status === 'waiting'}
        <div class="over"><Spinner label="Making the sculpt editor" size={72} /></div>
      {:else if status === 'off'}
        <div class="over">
          <Empty icon="warning" title="The editor is not made" note="RaceMenu could not make its sculpt editor for this head.">
            <Button label="Try again" kind="ghost" onpick={onretry} />
          </Empty>
        </div>
      {/if}
    </div>
  </div>

  <div class="caption" bind:this={caption} style:width="{side}px">
    <div class="legend mouse">
      <span class="pair"><b>Left drag</b>Sculpt</span>
      <span class="pair"><b>Right drag</b>Turn</span>
      <span class="pair"><b>Shift + right drag</b>Move</span>
      <span class="pair"><b>Wheel</b>Nearer</span>
    </div>
    <div class="legend pad">
      <span class="needs"><Glyph paths={MARKS.mouse} size={18} />Sculpting needs the mouse: the pad chooses brushes and undoes.</span>
    </div>
    {#if brush}
      <div class="hand" class:mirrored={mirror}>
        <span class="lamp"></span>{brush}{#if mirror}<span class="mirror-mark"><Glyph paths={MARKS.mirror} size={16} />Mirrored</span>{/if}
      </div>
    {/if}
  </div>
</div>

<style>
  /* The cell is the middle of the mode: the mirror stands at its foot, as large as the cell allows, with
     its caption under it. */
  .cell {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: flex-end;
    width: 100%;
    height: 100%;
    min-width: 0;
    min-height: 0;
  }

  .mirror {
    position: relative;
    flex: none;
  }

  /* The window. Its frame is drawn outside it by its shadows: a silver hairline, a band of dark iron, a second
     line of silver, the ice it is lit by and the shadow it casts. Inside, nothing but the head. */
  .glass {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    box-shadow:
      0 0 0 1px rgba(255, 255, 255, .62),
      0 0 0 calc(var(--uf) * 9) rgba(10, 12, 16, .94),
      0 0 0 calc(var(--uf) * 10) rgba(var(--ls-gold-rgb), .42),
      0 0 calc(var(--uf) * 46) calc(var(--uf) * 6) rgba(var(--ls-ice-rgb), .13),
      0 calc(var(--uf) * 26) calc(var(--uf) * 60) calc(var(--uf) * -6) rgba(var(--ls-shadow-rgb), .85);
    cursor: default;
  }

  .glass.live {
    cursor: crosshair;
  }

  .glass.orbit,
  .glass.pan {
    cursor: move;
  }

  /* The gold knot at each corner, astride the frame, as a dialog has them. The frame's (--uf). */
  .knot {
    position: absolute;
    top: calc(var(--uf) * -19);
    left: calc(var(--uf) * -19);
    width: calc(var(--uf) * 80);
    height: calc(var(--uf) * 80);
    pointer-events: none;
    z-index: 1;
  }

  .knot.tr {
    left: auto;
    right: calc(var(--uf) * -19);
    transform: rotate(90deg);
  }

  .knot.br {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -19);
    bottom: calc(var(--uf) * -19);
    transform: rotate(180deg);
  }

  .knot.bl {
    top: auto;
    bottom: calc(var(--uf) * -19);
    transform: rotate(270deg);
  }

  /* The lodestar's mark at the middle of each side of the frame, on the iron band. */
  .stud {
    position: absolute;
    width: calc(var(--uf) * 8);
    height: calc(var(--uf) * 8);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--uf) * 10) rgba(var(--ls-ice-rgb), .9), 0 0 calc(var(--uf) * 3) rgba(255, 255, 255, .8);
    pointer-events: none;
    z-index: 1;
  }

  .stud.top,
  .stud.bottom {
    left: 50%;
    margin-left: calc(var(--uf) * -4);
  }

  .stud.top {
    top: calc(var(--uf) * -9.5);
  }

  .stud.bottom {
    bottom: calc(var(--uf) * -9.5);
  }

  .stud.left,
  .stud.right {
    top: 50%;
    margin-top: calc(var(--uf) * -4);
  }

  .stud.left {
    left: calc(var(--uf) * -9.5);
  }

  .stud.right {
    right: calc(var(--uf) * -9.5);
  }

  /* Thin brackets in the window's corners: where the picture ends, without a line across it. */
  .bracket {
    position: absolute;
    width: calc(var(--u) * 26);
    height: calc(var(--u) * 26);
    pointer-events: none;
    background:
      linear-gradient(rgba(var(--ls-ice-rgb), .5), rgba(var(--ls-ice-rgb), .5)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(var(--ls-ice-rgb), .5), rgba(var(--ls-ice-rgb), .5)) left top / 1px 100% no-repeat;
  }

  .bracket.tl {
    top: calc(var(--u) * 12);
    left: calc(var(--u) * 12);
  }

  .bracket.tr {
    top: calc(var(--u) * 12);
    right: calc(var(--u) * 12);
    transform: rotate(90deg);
  }

  .bracket.br {
    bottom: calc(var(--u) * 12);
    right: calc(var(--u) * 12);
    transform: rotate(180deg);
  }

  .bracket.bl {
    bottom: calc(var(--u) * 12);
    left: calc(var(--u) * 12);
    transform: rotate(270deg);
  }

  /* The guide: a faint line across and one down through the pointer. */
  .guide {
    position: absolute;
    top: 0;
    left: 0;
    pointer-events: none;
    background: rgba(var(--ls-ice-rgb), .16);
  }

  .guide.across {
    width: 100%;
    height: 1px;
  }

  .guide.down {
    width: 1px;
    height: 100%;
  }

  .over {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    pointer-events: none;
  }

  .over :global(button) {
    pointer-events: auto;
  }

  /* Under the mirror: how the mouse sculpts, and the brush in hand. */
  .cell.compact .caption {
    gap: var(--ls-s2);
    min-height: calc(var(--uf) * 44);
    padding: calc(var(--uf) * 12) calc(var(--u) * 2) 0;
  }

  .cell.compact .legend {
    gap: calc(var(--u) * 2) var(--ls-s2);
  }

  .cell.compact .pair b {
    margin-right: calc(var(--u) * 4);
  }

  .caption {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: var(--ls-s4);
    flex: none;
    box-sizing: border-box;
    min-height: calc(var(--uf) * 52);
    padding: calc(var(--uf) * 14) calc(var(--u) * 4) 0;
  }

  .legend {
    display: flex;
    align-items: center;
    flex-wrap: wrap;
    gap: calc(var(--u) * 4) var(--ls-s4);
    min-width: 0;
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  .pair b {
    margin-right: calc(var(--u) * 6);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .needs {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    color: var(--ls-ink-2);
  }

  .needs :global(.glyph) {
    color: var(--ls-ice);
  }

  .legend.pad {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .legend.mouse {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .legend.pad {
    display: flex;
  }

  .hand {
    display: flex;
    align-items: center;
    flex: none;
    gap: var(--ls-s2);
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
  }

  .lamp {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    background: var(--ls-ice);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .9);
  }

  .mirror-mark {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 5);
    margin-left: var(--ls-s2);
    padding-left: var(--ls-s3);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    background: linear-gradient(rgba(255, 255, 255, .2), rgba(255, 255, 255, .2)) left center / 1px 70% no-repeat;
  }
</style>
