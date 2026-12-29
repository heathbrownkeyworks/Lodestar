<script>
  // Where the player puts the HUD's parts and mods' widgets on the screen (docs/design/08-widget-skins.md,
  // "Arranging widgets"; docs/contracts/widgets.md, the view `widgetarrange`). Opened from Lodestar Settings'
  // General page, over the game, which is paused under it.
  //
  // The screen as the HUD has it: Lodestar's own parts as labelled outlines at their places and sizes (every
  // HUD-layer page's `layout`, moved where the player put them), each skinned widget drawn as it looks, and each
  // Flash widget as an outline of its size with its name. Every one but the crosshair, which stays where the game
  // aims, can be moved; one is the chosen one. The widgets come first, then the parts.
  //   The mouse drags one. The arrows (or the menu's direction keys, the d-pad, the stick) move the chosen one a
  //   step of the grid, faster while held. Enter (Accept) puts it down; on one that is down it goes on to the
  //   next. Tab (the menu's cancel key), or the shoulders, choose the next; with Shift, the one before.
  //   R (X) sends it back to where it was before the player placed it, T (LT) sends every one back; F (Y) is
  //   done; Escape (B) cancels.
  // One put down slides to the nearest free place on the grid (place.js): a widget clear of every part and every
  // other widget, a part clear of the widgets and the crosshair. A part may stand over another part (each
  // part's room is its largest, and Lodestar's own places already overlap), which lights up as a
  // warning while it moves. The page sends 'place|<key>|<x>|<y>' (a widget's key, a part's name); the plugin answers with
  // the state again ('update'). 'reset|<key>', 'resetall', 'done' and 'cancel' the same way. The places are only
  // kept at 'done'.
  import { onMount } from 'svelte';
  import { connectMenu, keyLabel } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import WidgetMeter from '@lodestar/ui/WidgetMeter.svelte';
  import { covered, onGrid, settle, GRID } from './place.js';

  let keys = $state({});
  let screen = $state({ w: 1920, h: 1080 });
  // Every widget, then every part: [{ key, name, part, fixed, skinned, x, y, w, h, placed }], x and y where each
  // is drawn now. A part's key is its name.
  let items = $state([]);
  let looks = $state.raw({}); // key -> what `widgets` draws it with, for a skinned one
  let at = $state(0); // the chosen one
  let lifted = $state(false); // the chosen one has been moved and not put down
  let dragging = $state(null); // { key, dx, dy }: the mouse holds one, dx and dy from its top left
  let sent = $state(false); // 'done' or 'cancel' is on its way: the view is closing
  let given = {}; // key -> the place the plugin last had for it, so an unmoved one sends nothing
  let held = 0; // how many times a held arrow has repeated, for its speed
  let moveRaf = 0;
  let pendingMove = null;
  let menu;

  function cancelMove() {
    if (moveRaf) {
      cancelAnimationFrame(moveRaf);
      moveRaf = 0;
    }
    pendingMove = null;
  }

  const chosen = $derived(items[at] ?? null);
  const movable = $derived(items.filter((item) => !item.fixed));
  const unit = () => (window.innerHeight > 0 ? window.innerHeight / 1080 : 1);

  // What the state from the plugin says, as the page draws it. The chosen one stays chosen (by its key); one
  // the mouse holds or that is lifted stays where the player has it.
  function take(state, fresh) {
    const keep = chosen?.key;
    const moving = !fresh && (dragging || lifted) ? chosen : null;
    const wide = window.innerHeight > 0 ? Math.round((1080 * window.innerWidth) / window.innerHeight) : 1920;
    screen = state?.screen?.w > 0 && state?.screen?.h > 0 ? state.screen : { w: wide, h: 1080 };
    looks = Object.fromEntries((Array.isArray(state?.preview) ? state.preview : []).map((meter) => [meter.key, meter]));
    const sized = (box) => box && box.w > 0 && box.h > 0;
    const widgets = (Array.isArray(state?.widgets) ? state.widgets : []).filter((widget) => widget?.key && sized(widget)).map((widget) => ({ ...widget, part: false, fixed: false }));
    const parts = (Array.isArray(state?.zones) ? state.zones : [])
      .filter((zone) => zone?.name && sized(zone))
      .map((zone) => ({ ...zone, key: zone.name, part: true, fixed: !!zone.fixed, skinned: false, placed: !!zone.placed }));
    const list = [...widgets, ...parts];
    given = Object.fromEntries(list.map((item) => [item.key, { x: item.x, y: item.y }]));
    items = list.map((item) => (moving && item.key === moving.key ? { ...item, x: moving.x, y: moving.y } : item));
    const again = items.findIndex((item) => item.key === keep);
    at = again >= 0 ? again : Math.max(0, items.findIndex((item) => !item.fixed));
    if (fresh || again < 0) {
      cancelMove();
      lifted = false;
      dragging = null;
    }
  }

  function onShow(state, bound) {
    keys = bound;
    sent = false;
    take(state, true);
    menu.holdEscape(true);
  }

  // What one must keep clear of: a widget, every part and every other widget; a part, the widgets and the
  // crosshair.
  const blocksFor = (one) => items.filter((item) => item.key !== one.key && (!one.part || !item.part || item.fixed));

  // Where the chosen one would come to rest if it were put down now, while it is moved.
  const landing = $derived.by(() => {
    if (!chosen || !(lifted || dragging)) return null;
    const rest = settle(chosen.x, chosen.y, chosen.w, chosen.h, screen, blocksFor(chosen));
    return rest.x === chosen.x && rest.y === chosen.y ? null : rest;
  });

  // What the chosen one covers while it is moved: they light up as the places it may not stay.
  const crossed = $derived.by(() => {
    if (!chosen || !(lifted || dragging)) return new Set();
    return new Set(covered(chosen, blocksFor(chosen)).map((item) => item.key));
  });

  // The other parts a moving part covers: it may stay, and they light up as a warning.
  const warned = $derived.by(() => {
    if (!chosen?.part || !(lifted || dragging)) return new Set();
    return new Set(covered(chosen, items.filter((item) => item.part && !item.fixed && item.key !== chosen.key)).map((item) => item.key));
  });

  // The chosen one is put down: it slides to where it can rest, and the plugin is told if it moved.
  function putDown() {
    cancelMove();
    const item = chosen;
    lifted = false;
    dragging = null;
    if (!item || item.fixed || sent) return;
    const rest = settle(item.x, item.y, item.w, item.h, screen, blocksFor(item));
    item.x = rest.x;
    item.y = rest.y;
    const was = given[item.key];
    if (!was || was.x !== rest.x || was.y !== rest.y) {
      given[item.key] = { ...rest };
      menu.send(`place|${item.key}|${rest.x}|${rest.y}`);
    }
  }

  // The next one that can move (or the one before) is chosen. The one that was moving is put down first.
  function choose(by) {
    if (!movable.length) return;
    if (lifted) putDown();
    let next = at;
    do next = (next + by + items.length) % items.length;
    while (items[next].fixed);
    at = next;
  }

  // The chosen one moves a step of the grid, and further each time a held key repeats.
  function nudge(dx, dy, repeat) {
    if (!chosen || chosen.fixed || dragging) return;
    held = repeat ? held + 1 : 0;
    const step = GRID * (held < 4 ? 1 : held < 12 ? 3 : 7);
    // Off the grid (a mod's own place, a part where its page has it), the first step puts it on the grid.
    const start = lifted ? { x: chosen.x, y: chosen.y } : onGrid(chosen.x, chosen.y, chosen.w, chosen.h, screen);
    const room = { w: Math.max(0, screen.w - chosen.w), h: Math.max(0, screen.h - chosen.h) };
    chosen.x = Math.min(room.w, Math.max(0, start.x + dx * step));
    chosen.y = Math.min(room.h, Math.max(0, start.y + dy * step));
    lifted = true;
  }

  function reset() {
    if (!chosen || chosen.fixed || sent) return;
    cancelMove();
    lifted = false;
    dragging = null;
    menu.send(`reset|${chosen.key}`);
  }

  function resetAll() {
    if (sent || !movable.length) return;
    cancelMove();
    lifted = false;
    dragging = null;
    menu.send('resetall');
  }

  function done() {
    if (sent) return;
    if (lifted || dragging) putDown();
    sent = true;
    menu.send('done');
  }

  function cancel() {
    if (sent) return;
    cancelMove();
    sent = true;
    lifted = false;
    dragging = null;
    menu.send('cancel');
  }

  const steps = { up: [0, -1], down: [0, 1], left: [-1, 0], right: [1, 0] };

  function onAction(action, event) {
    if (sent) return;
    if (action in steps) return nudge(...steps[action], !!event?.repeat);
    if (event?.repeat) return;
    if (action === 'accept') {
      if (lifted || dragging) putDown();
      else choose(1);
    } else if (action === 'cancel') choose(event?.shiftKey ? -1 : 1);
    else if (action === 'nextTab') choose(1);
    else if (action === 'previousTab') choose(-1);
    else if (action === 'secondary') reset();
    else if (action === 'pageUp') resetAll();
    else if (action === 'tertiary') done();
    else if (action === 'back') cancel();
  }

  // Keys of the page's own, when no menu action is bound to them: the arrows (which the pad types), Tab, R, T
  // and F.
  const own = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Tab: 'cancel', KeyR: 'secondary', KeyT: 'pageUp', KeyF: 'tertiary' };
  function onKey(event) {
    const bound = Object.values(keys).some((codes) => codes?.includes(event.code));
    if (bound || ['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Enter', 'Escape'].includes(event.code)) return; // connectMenu has it
    const action = own[event.code];
    if (!action) return;
    event.preventDefault();
    onAction(action, event);
  }

  function onKeyUp(event) {
    if (event.code in own || Object.values(keys).some((codes) => codes?.includes(event.code))) held = 0;
  }

  // The mouse takes one where it is pressed, and puts it down where it is let go. The crosshair stays.
  function grab(event, index) {
    if (sent || event.button !== 0 || items[index]?.fixed) return;
    event.preventDefault();
    if (index !== at && lifted) putDown();
    at = index;
    const item = items[index];
    const u = unit();
    dragging = { key: item.key, dx: event.clientX / u - item.x, dy: event.clientY / u - item.y, moved: false };
  }

  function applyMove() {
    moveRaf = 0;
    const pos = pendingMove;
    pendingMove = null;
    if (!pos || !dragging || !chosen) return;
    const u = unit();
    chosen.x = Math.min(Math.max(0, screen.w - chosen.w), Math.max(0, pos.clientX / u - dragging.dx));
    chosen.y = Math.min(Math.max(0, screen.h - chosen.h), Math.max(0, pos.clientY / u - dragging.dy));
    dragging.moved = true;
  }

  function onMove(event) {
    if (!dragging || !chosen) return;
    pendingMove = { clientX: event.clientX, clientY: event.clientY };
    if (!moveRaf) moveRaf = requestAnimationFrame(applyMove);
  }

  function onUp() {
    if (moveRaf) {
      cancelAnimationFrame(moveRaf);
      moveRaf = 0;
    }
    if (pendingMove) applyMove();
    if (!dragging) return;
    if (dragging.moved) putDown();
    else dragging = null;
  }

  // Where the chosen one stands, in words.
  function standing(item) {
    if (!item) return '';
    if (item.placed) return 'Placed';
    if (item.part) return "Lodestar's place";
    return item.skinned ? 'In the widget column' : "At its mod's place";
  }

  // The plugin gives this view the pad as actions (Pad::kActions): the shoulders pick, X resets, LT resets
  // every one, Y finishes.
  const hints = $derived(
    movable.length
      ? [
          { action: ['up', 'down', 'left', 'right'], keys: ['up', 'left', 'down', 'right'].map((action) => keyLabel(keys[action]?.[0])), pad: ['dpad'], label: 'Move' },
          { action: 'nextTab', keys: [keyLabel(keys.cancel?.[0] ?? 'Tab')], pad: ['LB', 'RB'], label: 'Choose next', onpick: () => choose(1) },
          { action: 'accept', label: lifted ? 'Put down' : 'Next', onpick: () => (lifted ? putDown() : choose(1)) },
          { action: 'secondary', keys: ['R'], pad: ['X'], label: 'Reset', onpick: reset },
          { action: 'pageUp', keys: ['T'], pad: ['LT'], label: 'Reset all', onpick: resetAll },
          { action: 'tertiary', keys: ['F'], pad: ['Y'], label: 'Done', onpick: done },
          { action: 'back', keys: ['Esc'], pad: ['B'], label: 'Cancel', onpick: cancel },
        ]
      : [
          { action: 'tertiary', keys: ['F'], pad: ['Y'], label: 'Done', onpick: done },
          { action: 'back', keys: ['Esc'], pad: ['B'], label: 'Cancel', onpick: cancel },
        ],
  );

  const box = (b) => `transform: translate(calc(var(--uf) * ${b.x}), calc(var(--uf) * ${b.y})); width: calc(var(--uf) * ${b.w}); height: calc(var(--uf) * ${b.h})`;
  // The tag over the chosen one goes under it when it is near the top of the screen, and beside it when another
  // stands just above it (as in the column), so it never covers one. Beside means to its right, or to its left
  // when the right has no room.
  const tagBelow = $derived(!!chosen && chosen.y < 90);
  const crowded = $derived(
    !!chosen &&
      items.some((other) => other !== chosen && other.x < chosen.x + chosen.w && chosen.x < other.x + other.w && other.y + other.h <= chosen.y && other.y + other.h > chosen.y - 90),
  );
  const tagSide = $derived(!crowded ? '' : chosen.x + chosen.w + 380 < screen.w ? 'right' : 'left');
  // The bar of hints stands at the foot, and goes to the top while the chosen one is at the foot.
  const BAND = 130;
  const footUp = $derived(!!chosen && chosen.y + chosen.h > screen.h - BAND);
  // A part too small for its name inside has the name over it.
  const small = (item) => item.w < 170 || item.h < 40;
  const position = $derived(chosen && !chosen.fixed ? movable.indexOf(chosen) + 1 : 0);

  function onHide() {
    cancelMove();
    lifted = false;
    dragging = null;
    sent = false;
    held = 0;
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate: (state) => take(state, false) });
    window.addEventListener('keydown', onKey);
    window.addEventListener('keyup', onKeyUp);
    window.addEventListener('mousemove', onMove);
    window.addEventListener('mouseup', onUp);
    return () => {
      cancelMove();
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('mousemove', onMove);
      window.removeEventListener('mouseup', onUp);
    };
  });
</script>

<Screen scrim={false}>
  <div class="arrange" class:sent class:holding={!!dragging}>
    <div class="veil"></div>

    {#if landing && chosen}
      <div class="landing" style={box({ ...landing, w: chosen.w, h: chosen.h })}><span>Lands here</span></div>
    {/if}

    {#each items as item, i (item.key)}
      <div
        class="item"
        class:part={item.part}
        class:widget={!item.part}
        class:fixed={item.fixed}
        class:skinned={item.skinned && looks[item.key]}
        class:chosen={i === at}
        class:lifted={i === at && (lifted || !!dragging)}
        class:dragged={i === at && !!dragging}
        class:stepping={i === at && lifted && !dragging}
        style={box(item)}
        role="button"
        tabindex="-1"
        aria-label={item.name}
        onmousedown={(event) => grab(event, i)}
      >
        {#if item.part}
          <!-- One of Lodestar's parts: its room as an outline with its name. -->
          <div class="zone" class:small={small(item)} class:crossed={crossed.has(item.key)} class:warned={warned.has(item.key)} class:placed={item.placed}>
            <span class="name"><span class="pip"></span>{item.name}{#if item.fixed}<span class="fixed-note">· Fixed</span>{/if}</span>
          </div>
        {:else if item.skinned && looks[item.key]}
          <WidgetMeter widget={looks[item.key]} live={false} />
        {:else}
          <div class="flash" class:crossed={crossed.has(item.key)}>
            <span class="title">{item.name}</span>
            <span class="kind">{item.skinned ? 'Skinned widget' : 'Flash widget'} · {Math.round(item.w)} × {Math.round(item.h)}</span>
          </div>
        {/if}
        {#if i === at && !item.fixed}
          <span class="corner tl"></span><span class="corner tr"></span><span class="corner bl"></span><span class="corner br"></span>
          <div class="tag" class:below={tagBelow && !tagSide} class:right={tagSide === 'right'} class:left={tagSide === 'left'}>
            <span class="tag-name">{item.name}</span>
            <span class="tag-place">{standing(item)} · {Math.round(item.x)}, {Math.round(item.y)}</span>
          </div>
        {/if}
      </div>
    {/each}

    {#if !movable.length}
      <div class="none">
        <Empty art="gem" title="Nothing to arrange" note="Lodestar's HUD parts show here once a game is loaded, with any mod's SkyUI widgets." />
      </div>
    {/if}

    <div class="foot" class:up={footUp}>
      <HintBar bound={keys} {hints}>
        {#snippet left()}
          <span class="heading">
            <Art name="gem" size={30} glow />
            <span class="words">
              <span class="kicker">Lodestar Settings</span>
              <span class="title">Arrange HUD and widgets</span>
            </span>
            {#if position}<span class="count">{position} of {movable.length}</span>{/if}
          </span>
        {/snippet}
      </HintBar>
    </div>
  </div>
</Screen>

<style>
  .arrange {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
  }

  /* Over the paused game: a little darker, with a faint dot every 32 units, four steps of the grid one is put
     on. */
  .veil {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      radial-gradient(circle, rgba(255, 255, 255, .16) 0, rgba(255, 255, 255, .16) 1px, rgba(255, 255, 255, 0) 1.6px) 0 0 / calc(var(--uf) * 32) calc(var(--uf) * 32),
      rgba(var(--ls-canvas-rgb), .5);
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Every box stands at the screen's top left and is moved to its place: one slides as it settles. */
  .landing,
  .item {
    position: absolute;
    top: 0;
    left: 0;
    box-sizing: border-box;
  }

  /* One of Lodestar's parts: a fine outline in ice with its name at its top left. */
  .zone {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border: 1px solid rgba(var(--ls-ice-rgb), .55);
    background: rgba(var(--ls-ice-rgb), .06);
    transition: border-color var(--ls-t2) ease, background-color var(--ls-t2) ease;
    animation: ls-fade var(--ls-t3) ease backwards;
  }

  /* A part the player has placed: its outline a little brighter. */
  .zone.placed {
    border-color: rgba(var(--ls-ice-rgb), .75);
  }

  .part.chosen .zone {
    border-color: rgba(var(--ls-ice-rgb), .95);
    background: rgba(var(--ls-ice-rgb), .12);
  }

  /* The crosshair: where the game aims, so it stays. Its outline is dashed and dim. */
  .fixed .zone {
    border-style: dashed;
    border-color: rgba(var(--ls-ice-rgb), .35);
    background: none;
  }

  .fixed .zone .name {
    color: var(--ls-faint);
  }

  .zone .name {
    position: absolute;
    top: calc(var(--u) * 6);
    left: calc(var(--u) * 8);
    display: flex;
    align-items: center;
    max-width: calc(100% - var(--u) * 16);
    overflow: hidden;
    font-size: calc(var(--u) * 13);
    font-weight: 600;
    line-height: 1.2;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ice);
    text-shadow: var(--ls-text-shadow);
  }

  .zone.small .name {
    top: auto;
    bottom: 100%;
    left: 0;
    max-width: none;
    margin-bottom: calc(var(--u) * 4);
  }

  .zone .pip {
    flex: none;
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin-right: calc(var(--u) * 7);
    background: rgba(var(--ls-ice-rgb), .85);
    transform: rotate(45deg);
  }

  .fixed-note {
    margin-left: calc(var(--u) * 6);
  }

  /* One the moving part or widget is over: it may not stay there. */
  .zone.crossed {
    border-color: rgba(var(--ls-loss-rgb), .9);
    background: rgba(var(--ls-loss-rgb), .14);
  }

  .zone.crossed .name {
    color: var(--ls-loss);
  }

  .zone.crossed .pip {
    background: var(--ls-loss);
  }

  /* A part the moving part is over: it may stay, but the two may cover each other when both show. */
  .zone.warned {
    border-color: rgba(var(--ls-warm-rgb), .9);
    background: rgba(var(--ls-warm-rgb), .12);
  }

  .zone.warned .name {
    color: rgb(var(--ls-warm-rgb));
  }

  .zone.warned .pip {
    background: rgb(var(--ls-warm-rgb));
  }

  /* Where the moving one will come to rest. */
  .landing {
    display: flex;
    align-items: center;
    justify-content: center;
    border: 1px dashed rgba(255, 255, 255, .7);
    background: rgba(255, 255, 255, .06);
    font-size: calc(var(--u) * 13);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
    text-shadow: var(--ls-text-shadow);
  }

  .item {
    cursor: grab;
    transition: transform var(--ls-t3) var(--ls-ease-out), opacity var(--ls-t2) ease;
  }

  .item.fixed {
    cursor: default;
  }

  /* Moved by the keys: each step quickly. Held by the mouse: where the mouse is. */
  .item.stepping {
    transition: transform .09s linear;
  }

  .item.dragged {
    cursor: grabbing;
    transition: none;
  }

  .holding .item {
    cursor: grabbing;
  }

  .widget:not(.chosen) {
    opacity: .82;
  }

  /* A Flash widget: its own movie draws it, so it is its size and its name, in a dashed silver outline. */
  .flash {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    width: 100%;
    height: 100%;
    padding: 0 calc(var(--u) * 12);
    border: 1px dashed rgba(var(--ls-gold-rgb), .6);
    box-sizing: border-box;
    background: linear-gradient(180deg, rgba(24, 27, 33, .72), rgba(9, 10, 13, .62));
    text-align: center;
    overflow: hidden;
  }

  .flash.crossed {
    border-color: rgba(var(--ls-loss-rgb), .9);
  }

  .flash .title {
    max-width: 100%;
    overflow: hidden;
    font-size: var(--ls-text-small);
    font-weight: 600;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .flash .kind {
    margin-top: calc(var(--u) * 4);
    font-size: calc(var(--u) * 13);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-faint);
  }

  /* The chosen one: a bracket of light at each corner, and its tag. */
  .corner {
    position: absolute;
    width: calc(var(--u) * 14);
    height: calc(var(--u) * 14);
    border: 0 solid var(--ls-ice);
    pointer-events: none;
    filter: drop-shadow(0 0 calc(var(--u) * 4) rgba(var(--ls-ice-rgb), .9));
  }

  .tl {
    top: calc(var(--u) * -6);
    left: calc(var(--u) * -6);
    border-top-width: 2px;
    border-left-width: 2px;
  }

  .tr {
    top: calc(var(--u) * -6);
    right: calc(var(--u) * -6);
    border-top-width: 2px;
    border-right-width: 2px;
  }

  .bl {
    bottom: calc(var(--u) * -6);
    left: calc(var(--u) * -6);
    border-bottom-width: 2px;
    border-left-width: 2px;
  }

  .br {
    right: calc(var(--u) * -6);
    bottom: calc(var(--u) * -6);
    border-right-width: 2px;
    border-bottom-width: 2px;
  }

  .chosen {
    z-index: 2;
  }

  /* Lifted: it stands a little forward of the screen while it moves. */
  .lifted > :global(.meter),
  .lifted > .flash {
    transform: scale(1.03);
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .lifted .corner {
    border-color: #fff;
  }

  .tag {
    position: absolute;
    bottom: 100%;
    left: 0;
    display: flex;
    align-items: baseline;
    margin-bottom: calc(var(--u) * 12);
    padding: calc(var(--u) * 5) calc(var(--u) * 12);
    border: 1px solid rgba(var(--ls-ice-rgb), .45);
    border-radius: calc(var(--u) * 4);
    background: linear-gradient(180deg, rgba(24, 27, 33, .94), rgba(9, 10, 13, .92));
    box-shadow: 0 calc(var(--u) * 4) calc(var(--u) * 14) rgba(var(--ls-shadow-rgb), .6);
    white-space: nowrap;
    pointer-events: none;
    animation: ls-fade var(--ls-t2) ease backwards;
  }

  .tag.below {
    top: 100%;
    bottom: auto;
    margin: calc(var(--u) * 12) 0 0;
  }

  .tag.right,
  .tag.left {
    top: 50%;
    bottom: auto;
    margin: 0;
    transform: translateY(-50%);
  }

  .tag.right {
    left: 100%;
    margin-left: calc(var(--u) * 16);
  }

  .tag.left {
    left: auto;
    right: 100%;
    margin-right: calc(var(--u) * 16);
  }

  .tag-name {
    font-size: var(--ls-text-small);
    font-weight: 600;
    color: var(--ls-ink);
  }

  .tag-place {
    margin-left: calc(var(--u) * 10);
    font-size: calc(var(--u) * 13);
    letter-spacing: .04em;
    color: var(--ls-ice);
  }

  .none {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--uf) * 560);
    transform: translate(-50%, -50%);
  }

  /* The bar of hints at the foot, with what the view is at its left. Where it stands is the frame's (--uf). */
  .foot {
    position: absolute;
    right: calc(var(--uf) * 96);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 96);
    z-index: 5;
  }

  .foot.up {
    top: calc(var(--uf) * 10);
    bottom: auto;
  }

  /* Under the bar a shade, so it reads over the parts' outlines. */
  .foot::before {
    content: '';
    position: absolute;
    top: calc(var(--uf) * -30);
    right: calc(var(--uf) * -96);
    bottom: calc(var(--uf) * -18);
    left: calc(var(--uf) * -96);
    z-index: -1;
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .82) 45%);
  }

  .foot.up::before {
    top: calc(var(--uf) * -10);
    bottom: calc(var(--uf) * -30);
    background: linear-gradient(0deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .82) 45%);
  }

  .heading {
    display: flex;
    align-items: center;
  }

  .heading .words {
    display: flex;
    flex-direction: column;
    margin-left: calc(var(--u) * 10);
  }

  .heading .kicker {
    font-size: calc(var(--u) * 12);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .heading .title {
    font-size: var(--ls-text-small);
    font-weight: 600;
    color: var(--ls-ink);
  }

  .heading .count {
    margin-left: calc(var(--u) * 16);
    padding-left: calc(var(--u) * 16);
    border-left: 1px solid var(--ls-metal-soft);
    font-size: var(--ls-text-caption);
    color: var(--ls-ink-2);
  }

  /* Done or cancelled: the view waits for the game to close it. */
  .sent .item {
    opacity: .6;
  }
</style>
