<script>
  // The quest tracker: the quests the player tracks, two at most, each with what is left to do, down the right
  // side of the screen (docs/contracts/tracker.md). The plugin sends the whole of it on 'tracker' as JSON when it
  // has changed, and an empty text when it hides the view. The page sends nothing but Core's 'ready'.
  // Like the compass and the crosshair it fades away while the player stands still ("still"), and comes back at
  // the first step or turn; a change to the quests while the player stands still brings it back for a while.
  import { onMount } from 'svelte';
  import { flip } from 'svelte/animate';
  import { fade, fly } from 'svelte/transition';
  import { cubicOut } from 'svelte/easing';
  import { bridge, connectCore, sendLayout, shiftOf } from '@lodestar/ui';
  import Art from '@lodestar/ui/Art.svelte';

  const MOST_QUESTS = 2; // drawn; the plugin sends no more
  const MOST_OBJECTIVES = 3; // drawn under a quest; past that, "+ N more"
  const WAKE_MS = 6000; // how long a change brings the tracker back while the player stands still

  // { quests: [{ id, name, art, objectives: [{ id, text, done, failed }] }], more, still, opacity }, or null while the
  // view is hidden. Each message comes whole.
  let reading = $state.raw(null);
  const alpha = $derived(Math.min(100, Math.max(0, Number.isFinite(reading?.opacity) ? reading.opacity : 50)) / 100);
  let awake = $state(false);
  let wakeTimer = 0;
  let told = ''; // the quests as last sent, without `still`: what a change is measured against

  bridge.onRaw('tracker', (raw) => {
    const next = raw ? JSON.parse(raw) : null;
    const now = next ? JSON.stringify([next.quests, next.more ?? 0]) : '';
    // Something happened while the player stood still (an objective done, a new one): the tracker comes back
    // to say so, then goes again.
    if (next?.still && reading && now !== told) {
      awake = true;
      clearTimeout(wakeTimer);
      wakeTimer = setTimeout(() => (awake = false), WAKE_MS);
    }
    if (!next?.still) {
      awake = false;
      clearTimeout(wakeTimer);
    }
    told = now;
    reading = next;
  });

  const clipped = (text, most) => {
    const words = String(text ?? '');
    return words.length > most ? `${words.slice(0, most - 1).trimEnd()}…` : words;
  };

  // What is drawn, as one list of lines, so that every line moves by itself: a quest's head (its name, its
  // icon and the rule under them), each objective, "+ N more" under a quest, and "+ N more tracked" at the
  // foot. A line that comes slides in from the right as it fades in; one that goes fades where it stands, and
  // the lines under it close up (animate:flip). Only transform and opacity move: Ultralight animates nothing
  // else (docs/ultralight-risks.md).
  const lines = $derived.by(() => {
    const all = [];
    (reading?.quests ?? []).slice(0, MOST_QUESTS).forEach((quest, at) => {
      all.push({ key: `q${quest.id}`, kind: 'head', name: quest.name, art: quest.art, first: at === 0 });
      const left = (quest.objectives ?? []).filter((objective) => objective.text);
      for (const objective of left.slice(0, MOST_OBJECTIVES)) all.push({ key: `o${quest.id}:${objective.id}`, kind: 'objective', ...objective });
      if (left.length > MOST_OBJECTIVES) all.push({ key: `x${quest.id}`, kind: 'extra', count: left.length - MOST_OBJECTIVES });
    });
    if (reading?.more > 0) all.push({ key: 'more', kind: 'more', count: reading.more });
    return all;
  });

  // How far a line comes in from the right, in pixels: units of a 1080-line screen at the UI's scale (--u).
  const reach = (units) => {
    const scale = parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--ls-scale')) || 0.8;
    return (units * scale * window.innerHeight) / 1080;
  };

  // The room the column takes with two quests, each with three objectives of two lines and "+ N more" under
  // them, and "+ N more tracked" at the foot: heads of 51 and 69 units (the second has room above it), an
  // objective of two lines 64, a "more" line 33, the foot 38.5, at the UI's scale.
  const layout = ({ wide, scale }) => [
    { name: 'Quest tracker', x: wide - 56 - 440, y: 400, w: 440, h: (51.25 + 69.25 + MOST_QUESTS * (MOST_OBJECTIVES * 64 + 33) + 38.5) * scale },
  ];

  onMount(() => {
    connectCore();
    sendLayout(layout);
  });
</script>

{#if reading}
  <!-- resting: the player has stood still for a few seconds (core/Stillness.h). The column drifts out to the
       right and fades away, and comes back at once at the first step or turn, or for a while when a quest
       changes. -->
  <div class="tracker" class:resting={!!reading.still && !awake} style:translate={shiftOf('Quest tracker')} style:--tracker-opacity={alpha}>
    {#each lines as line (line.key)}
      <div
        class="line {line.kind}"
        class:first={line.first}
        animate:flip={{ duration: 320, easing: cubicOut }}
        in:fly={{ x: reach(line.kind === 'head' ? 28 : 18), duration: 380, delay: line.kind === 'head' ? 0 : 70, easing: cubicOut }}
        out:fade={{ duration: 240 }}
      >
        {#if line.kind === 'head'}
          <header>
            <span class="name">{clipped(line.name, 48)}</span>
            <span class="art"><Art name={line.art || 'quest-side'} size={30} glow /></span>
          </header>
          <div class="rule"></div>
        {:else if line.kind === 'objective'}
          <div class="objective" class:done={!!line.done} class:failed={!!line.failed}>
            <span class="text">{clipped(line.text, 150)}</span>
            <span class="mark">
              {#if line.done}
                <span class="seal"><Art name="objective-done" size={20} /></span>
              {:else if line.failed}
                <span class="seal"><Art name="objective-failed" size={20} /></span>
              {:else}
                <span class="lozenge"></span>
              {/if}
            </span>
          </div>
        {:else if line.kind === 'extra'}
          <div class="objective"><span class="text">+ {line.count} more</span><span class="mark"></span></div>
        {:else}
          <span class="words">+ {line.count} more tracked</span>
        {/if}
      </div>
    {/each}
  </div>
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Every length is in units of a 1080-line screen (shared/tokens.css): where the column stands and how wide
     it is in full units (--uf), what is drawn in it at the UI's scale (--u). At the right, held by its right
     edge, 400 down: the active effects have the upper right corner above it. */
  .tracker {
    position: fixed;
    top: calc(var(--uf) * 400);
    right: calc(var(--uf) * 56);
    width: calc(var(--uf) * 440);
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    text-align: right;
    -webkit-font-smoothing: antialiased;
    opacity: var(--tracker-opacity, 0.5);
    /* Back at once: the first step or turn brings it in from where it drifted to. */
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-out);
  }

  /* The player stands still: a slow fade as it drifts out towards its edge, for a clear screen. */
  .tracker.resting {
    opacity: 0;
    transform: translateX(calc(var(--uf) * 10));
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }

  /* One soft shade behind the whole column, so the words read over a bright sky: an oval that thins out to
     nothing to the left, above and below, and runs off the screen's edge at the right, so it has no edge
     anywhere. The column's own size sets it as quests come and go. The column stands by itself (position:
     fixed), so the shade under it stays under it. */
  .tracker::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * -90);
    right: calc(var(--uf) * -56);
    bottom: calc(var(--u) * -90);
    left: 0;
    z-index: -1;
    background: radial-gradient(72% 50% at 78% 50%, rgba(var(--ls-shadow-rgb), .44), rgba(var(--ls-shadow-rgb), .34) 52%, rgba(var(--ls-shadow-rgb), .12) 82%, rgba(var(--ls-shadow-rgb), 0));
  }

  /* A line. Each of a quest's lines draws its part of the metal edge at the quest's right, as a notice has at
     its left, bright at the head and silver down its objectives; a head after the first has the room above
     it, where no edge is drawn. */
  .line {
    padding-right: calc(var(--u) * 16);
    text-shadow: var(--ls-text-shadow);
    --edge: rgba(var(--ls-gold-rgb), .5);
    background: linear-gradient(var(--edge), var(--edge)) right bottom / calc(var(--u) * 2) 100% no-repeat;
  }

  .head {
    padding-top: calc(var(--u) * 6);
    padding-bottom: calc(var(--u) * 7);
    background: linear-gradient(180deg, #f2f6fb, var(--edge)) right bottom / calc(var(--u) * 2) 100% no-repeat;
  }

  .head:not(.first) {
    padding-top: calc(var(--u) * 24);
    background-size: calc(var(--u) * 2) calc(100% - var(--u) * 18);
  }

  .more {
    background: none;
  }

  header {
    display: flex;
    align-items: center;
    justify-content: flex-end;
  }

  .name {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    line-height: var(--ls-leading-tight);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .art {
    margin-left: calc(var(--u) * 10);
  }

  /* Drawn out from the right, under the name. */
  .rule {
    height: 1px;
    margin: calc(var(--u) * 7) 0 0 18%;
    background: linear-gradient(270deg, rgba(255, 255, 255, .48), rgba(255, 255, 255, .2) 55%, rgba(255, 255, 255, 0));
    transform-origin: 100% 50%;
    animation: tracker-rule .5s var(--ls-ease-out) .12s backwards;
  }

  /* An objective: its words, right-aligned, and a mark at their end, level with the first line. */
  .objective {
    display: flex;
    align-items: flex-start;
    justify-content: flex-end;
    padding: calc(var(--u) * 3) 0;
    font-size: var(--ls-text-body);
    line-height: 1.3;
  }

  .text {
    min-width: 0;
    color: var(--ls-ink);
    overflow-wrap: break-word;
    word-wrap: break-word;
    word-break: break-word;
    text-decoration: line-through;
    text-decoration-color: rgba(255, 255, 255, 0);
    transition:
      color .5s ease,
      text-decoration-color .45s ease .15s;
  }

  .mark {
    position: relative;
    flex: none;
    width: calc(var(--u) * 20);
    height: calc(var(--u) * 26);
    margin-left: calc(var(--u) * 10);
  }

  /* The lozenge of an objective still to do: a small stone set in metal, lit for a moment as it comes (a
     glow behind it that shrinks and fades). */
  .lozenge {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 9);
    height: calc(var(--u) * 9);
    margin: calc(var(--u) * -4.5) 0 0 calc(var(--u) * -4.5);
    border: 1px solid rgba(255, 255, 255, .62);
    background: radial-gradient(circle, rgba(var(--ls-ice-rgb), .85), rgba(var(--ls-ice-rgb), .22) 75%);
    box-sizing: border-box;
    transform: rotate(45deg);
  }

  .lozenge::after {
    content: '';
    position: absolute;
    top: calc(var(--u) * -9);
    left: calc(var(--u) * -9);
    width: calc(var(--u) * 25);
    height: calc(var(--u) * 25);
    border-radius: 50%;
    background: radial-gradient(circle, rgba(var(--ls-ice-rgb), .9), rgba(var(--ls-ice-rgb), .25) 45%, rgba(var(--ls-ice-rgb), 0) 70%);
    opacity: 0;
    animation: tracker-lit 1.4s var(--ls-ease-out) .25s;
  }

  .seal {
    position: absolute;
    top: calc(var(--u) * 3);
    left: 0;
    animation: tracker-seal var(--ls-t4) var(--ls-ease-spring) backwards;
  }

  /* Done: the words dim and a line strikes them out. Failed: they dim to red. */
  .done .text {
    color: var(--ls-mute);
    text-decoration-color: rgba(255, 255, 255, .6);
  }

  .failed .text {
    color: var(--ls-loss);
  }

  .extra .text,
  .more {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .extra .objective {
    padding-top: calc(var(--u) * 4);
  }

  .more .words {
    display: block;
    padding: calc(var(--u) * 16) calc(var(--u) * 2) 0 0;
  }

  @keyframes tracker-rule {
    from {
      opacity: 0;
      transform: scaleX(.2);
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  @keyframes tracker-lit {
    from {
      opacity: 1;
      transform: scale(1.5);
    }
    to {
      opacity: 0;
      transform: scale(.5);
    }
  }

  @keyframes tracker-seal {
    from {
      opacity: 0;
      transform: scale(.4);
    }
    to {
      opacity: 1;
      transform: none;
    }
  }
</style>
