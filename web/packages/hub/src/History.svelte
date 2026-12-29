<script>
  // The notification history, behind the star: what the game has told the player this session, the newest
  // first, along a rail. It is read, not chosen from: the keys, the pad and the wheel move its window.
  //   lines   [{ text, when }] as the plugin sends them, or null until it has answered
  //   hint    (hints): what the keys do now, for the bar at the foot
  // The page hands on the menu actions with action(), and the keys that are none with key().
  import { listWindow } from '@lodestar/ui';
  import { unit } from '@lodestar/ui/unit';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';

  let { lines = null, hint } = $props();

  let log = $state(); // the list, which the page scrolls
  let scroll = $state(null); // { top, size }: its window as parts of the whole; null when all of it shows

  // Moves the window up (-1) or down (1) by so many units of what is in it (1080-line units at the UI scale,
  // --ls-scale, as the lines are).
  function move(by, units = 120) {
    if (!log) return;
    log.scrollTop += by * units * unit();
    scroll = listWindow(log);
  }

  export function action(what) {
    if (what === 'up' || what === 'down') move(what === 'up' ? -1 : 1);
  }

  // PageUp and PageDown move it most of a window.
  export function key(event) {
    const by = event.code === 'PageDown' ? 1 : event.code === 'PageUp' ? -1 : 0;
    if (!by || !log) return;
    log.scrollTop += by * log.clientHeight * 0.9;
    scroll = listWindow(log);
  }

  // The mouse on the list's bar.
  function seek(top) {
    log.scrollTop = top * log.scrollHeight;
    scroll = listWindow(log);
  }

  $effect(() => {
    // Read when the lines come, and again when the window's size changes with the screen's.
    lines;
    scroll = listWindow(log);
  });

  $effect(() => {
    hint(
      scroll
        ? [
            { action: ['up', 'down'], label: 'Scroll' },
            { keys: ['PgUp', 'PgDn'], pad: [], label: 'Page' },
          ]
        : [],
    );
  });
</script>

<Panel art="read" kicker="Lodestar" title="Notification history" flush>
  {#snippet aside()}
    {#if lines?.length}<span class="count">{lines.length === 1 ? '1 line' : `${lines.length} lines`}, newest first</span>{/if}
  {/snippet}
  {#if lines?.length}
    <div class="window" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999}>
      <div class="log" bind:this={log} onwheel={(event) => move(Math.sign(event.deltaY))}>
        {#each lines as line, i (i)}
          <div class="line" class:newest={i === 0}>
            <span class="rail"><span class="bead"></span></span>
            <span class="text">{line.text}</span>
            {#if line.when}<span class="when">{line.when}</span>{/if}
          </div>
        {/each}
      </div>
      {#if scroll}<Scrollbar top={scroll.top} size={scroll.size} onseek={seek} />{/if}
    </div>
  {:else}
    <div class="middle">
      {#if lines}
        <Empty art="read" title="No notifications yet." note="What the game tells you at the top of the screen is kept here until you leave the game." />
      {:else}
        <Spinner label="Asking the game..." />
      {/if}
    </div>
  {/if}
</Panel>

<style>
  /* Fills the sheet the page gives a screen. Every length is in the page's --u: what is in a frame, at the UI scale. */
  .count {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  /* The lines' window. The page scrolls it (keys, pad and wheel), so the host never draws a scroll bar. */
  .window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .log {
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  /* Lines fade out at an end that has more beyond it. */
  .above .log {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .log {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .log {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  .line {
    position: relative;
    display: flex;
    align-items: baseline;
    padding: calc(var(--u) * 12) var(--ls-s5) calc(var(--u) * 12) calc(var(--u) * 72);
    /* A faint line under each, which fades at both ends. */
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .08) 12%, rgba(255, 255, 255, .08) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  /* The rail down the left, with a bead for each line: time runs down it. */
  .rail {
    position: absolute;
    top: 0;
    bottom: 0;
    left: calc(var(--u) * 40);
    width: 1px;
    background: rgba(var(--ls-gold-rgb), .34);
  }

  .bead {
    position: absolute;
    top: calc(var(--u) * 21);
    left: calc(var(--u) * -4);
    width: calc(var(--u) * 9);
    height: calc(var(--u) * 9);
    background: rgb(var(--ls-canvas-rgb));
    box-shadow: 0 0 0 1px rgba(var(--ls-gold-rgb), .8);
    transform: rotate(45deg);
  }

  /* The newest line's bead is lit, and its words are the brightest. */
  .newest .bead {
    background: var(--ls-ink);
    box-shadow: 0 0 0 1px var(--ls-gold-lit), 0 0 calc(var(--u) * 12) var(--ls-glow-near);
  }

  .text {
    flex: 1;
    min-width: 0;
    overflow-wrap: break-word;
    word-break: break-word;
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .newest .text {
    color: var(--ls-ink);
  }

  .when {
    flex: none;
    max-width: 40%;
    margin-left: var(--ls-s5);
    font-size: var(--ls-text-small);
    text-align: right;
    color: var(--ls-mute);
  }
</style>
