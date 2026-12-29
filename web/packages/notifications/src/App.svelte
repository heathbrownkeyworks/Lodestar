<script>
  // The notifications (docs/design/00-launch.md, section 2). The plugin sends each line on 'notify' and the
  // settings on 'settings'; the page says 'idle' once its last line has gone, and the plugin hides the view.
  // Drawn with the shared Notice, down from the upper left corner as the design sheet has it: no plate, each
  // line on its own shade.
  import { onMount } from 'svelte';
  import { flip } from 'svelte/animate';
  import { fade, fly } from 'svelte/transition';
  import { cubicOut } from 'svelte/easing';
  import { bridge, connectCore, sendLayout, shiftOf } from '@lodestar/ui';
  import Notice from '@lodestar/ui/Notice.svelte';
  import { artOf } from './art.js';

  // The defaults, until the plugin sends the player's settings (the "notifications" section of Lodestar.json).
  const settings = $state({
    holdMs: 5000, // how long a line stays
    openMs: 620, // the opening: the first lines come in together from the screen's edge
    closeMs: 560, // the closing: the last lines go back to it together
    rowInMs: 240, // a line arriving while others are up
    rowOutMs: 200, // a line leaving while others stay
    moveMs: 240, // lines closing up
    maxRows: 3,
  });
  // Lines that would leave within this long of each other leave together, as the window closes.
  const GROUP_MS = 400;

  let rows = $state([]);
  let phase = $state('idle'); // 'idle' (nothing drawn and nothing animating), 'open' or 'closing'
  let openedAt = 0;
  let lastMeta = '';
  let closeTimer = 0;
  const rowTimers = new Map();

  function clearRowTimer(id) {
    const timer = rowTimers.get(id);
    if (timer !== undefined) {
      clearTimeout(timer);
      rowTimers.delete(id);
    }
  }

  function clearAllTimers() {
    clearTimeout(closeTimer);
    closeTimer = 0;
    for (const timer of rowTimers.values()) clearTimeout(timer);
    rowTimers.clear();
  }

  function scheduleExpire(id, delay) {
    clearRowTimer(id);
    const timer = setTimeout(() => {
      rowTimers.delete(id);
      expire(id);
    }, Math.max(0, delay));
    rowTimers.set(id, timer);
  }

  // How far a line comes in from, in pixels: 14 units of a 1080-line screen at the UI scale (--u), which
  // connectCore puts on <html> as --ls-scale.
  const scale = () => parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--ls-scale')) || 1;
  const reach = () => (-14 * scale() * window.innerHeight) / 1080;

  // The plugin sends "<line number>|<kind>|<text>". The number goes back with 'idle', so the plugin can tell
  // a window that closed on its newest line from one that closed just before another line was sent. The kind
  // picks the line's icon (art.js). The text may hold bars of its own.
  bridge.onRaw('notify', (raw) => {
    if (!raw) {
      clearAllTimers();
      rows = [];
      phase = 'idle';
      return;
    }
    const bar = raw.indexOf('|');
    const second = bar >= 0 ? raw.indexOf('|', bar + 1) : -1;
    if (bar < 0 || second < 0) return;
    const meta = raw.slice(0, bar);
    lastMeta = meta;

    const maxRows = Math.max(0, Number(settings.maxRows) || 0);
    if (maxRows <= 0) {
      bridge.send('idle', meta);
      return;
    }

    // A window caught while it closes opens again from where it was, and the lines it was taking with it
    // leave on their own.
    const wasClosing = phase === 'closing';
    clearTimeout(closeTimer);
    closeTimer = 0;
    const now = performance.now();
    if (phase !== 'open') openedAt = now;
    phase = 'open';
    for (let i = rows.length - 1; i >= 0; i--) {
      if (rows[i].due <= now || rows[i].id === meta) {
        clearRowTimer(rows[i].id);
        rows.splice(i, 1);
      }
    }
    while (rows.length >= maxRows) {
      const dropped = rows.shift();
      clearRowTimer(dropped.id);
    }
    if (wasClosing) {
      for (const row of rows) {
        if (!rowTimers.has(row.id)) {
          scheduleExpire(row.id, Math.max(0, row.due - now));
        }
      }
    }
    // A line that arrives while the window opens comes in with it; one joining an open window gets its own
    // entrance.
    const opening = now - openedAt < settings.openMs;
    rows.push({
      id: meta,
      text: raw.slice(second + 1),
      art: artOf(raw.slice(bar + 1, second)),
      due: now + settings.holdMs,
      enter: !opening,
    });
    scheduleExpire(meta, settings.holdMs);
  });

  function expire(id) {
    rowTimers.delete(id);
    const i = rows.findIndex((r) => r.id === id);
    if (i < 0 || phase !== 'open') return;
    const horizon = performance.now() + GROUP_MS;
    if (rows.every((r) => r.due <= horizon)) close();
    else {
      clearRowTimer(id);
      rows.splice(i, 1);
    }
  }

  // The window closes with its last lines still in it, so they leave as one.
  function close() {
    phase = 'closing';
    const meta = lastMeta;
    clearTimeout(closeTimer);
    closeTimer = setTimeout(() => {
      if (phase !== 'closing' || meta !== lastMeta) return;
      phase = 'idle';
      for (const timer of rowTimers.values()) clearTimeout(timer);
      rowTimers.clear();
      rows.length = 0;
      // Hidden pages pause their animations, so the view is only given up once the cleared lines are gone.
      closeTimer = setTimeout(() => {
        closeTimer = 0;
        if (phase === 'idle' && meta === lastMeta) bridge.send('idle', meta);
      }, settings.rowOutMs + 50);
    }, settings.closeMs + 80);
  }

  // The room the column takes with as many lines as it keeps, each of two lines of words (96 units at the
  // UI's scale with the room under it).
  const layout = ({ scale }) => [{ name: 'Notifications', x: 56, y: 56, w: 470, h: Math.max(0, settings.maxRows) * 96 * scale }];

  onMount(() => {
    let measure;
    connectCore({
      onSettings: (sent) => {
        Object.assign(settings, sent);
        measure?.();
      },
    });
    measure = sendLayout(layout);
    return () => {
      clearAllTimers();
    };
  });
</script>

<div
  class="window"
  class:open={phase === 'open'}
  class:closing={phase === 'closing'}
  style:--open-ms="{settings.openMs}ms"
  style:--close-ms="{settings.closeMs}ms"
  style:translate={shiftOf('Notifications')}
>
  <ul>
    {#each rows as row (row.id)}
      <li
        animate:flip={{ duration: settings.moveMs, easing: cubicOut }}
        in:fly={{ x: reach(), duration: row.enter ? settings.rowInMs : 0, easing: cubicOut }}
        out:fade={{ duration: phase === 'open' ? settings.rowOutMs : 0 }}
      >
        <Notice text={row.text} art={row.art} />
      </li>
    {/each}
  </ul>
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Every length is in units of a 1080-line screen: where the column stands and how wide it is in full units
     (--uf), the lines in it at the UI scale (--u). Down from the upper left corner, beside the compass.
     Everything moves by transform or opacity. Idle, the window is not drawn and nothing is left running. */
  .window {
    position: fixed;
    top: calc(var(--uf) * 56);
    left: calc(var(--uf) * 56);
    width: calc(var(--uf) * 470);
    visibility: hidden;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    -webkit-font-smoothing: antialiased;
  }

  .window.open,
  .window.closing {
    visibility: visible;
  }

  /* Opening, the lines come in together from the screen's edge; closing, they go back to it. */
  ul {
    margin: 0;
    padding: 0;
    list-style: none;
    opacity: 0;
    transform: translateX(calc(var(--u) * -24));
  }

  .open ul {
    opacity: 1;
    transform: translateX(0);
    transition:
      opacity var(--open-ms) ease,
      transform var(--open-ms) cubic-bezier(0.22, 1, 0.36, 1);
  }

  .closing ul {
    transition:
      opacity var(--close-ms) ease,
      transform var(--close-ms) cubic-bezier(0.6, 0, 0.3, 1);
  }

  li {
    padding-bottom: calc(var(--u) * 6);
  }

  /* A long line wraps inside its shade, and a word longer than the line is broken. */
  li :global(.text) {
    min-width: 0;
    overflow-wrap: break-word;
    word-wrap: break-word;
  }
</style>
