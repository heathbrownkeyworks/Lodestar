<script module>
  let fontsReady = typeof document !== 'undefined' && document.fonts?.status === 'loaded';
  if (!fontsReady && typeof document !== 'undefined' && document.fonts?.ready) {
    document.fonts.ready.then(() => {
      fontsReady = true;
    });
  }
</script>

<script>
  // The subtitle: the line an actor speaks. The plugin sends the game's own text on 'subtitle' when a line
  // comes up, and an empty text when it is over. The page lets the line go with its own fade, and once it
  // draws nothing it says 'idle' with the last text it was sent: the plugin hides the view then, unless it has
  // sent another line since. docs/contracts/subtitles.md has every message.
  //
  // Drawn low in the middle, in the dialogue menu's manner: the speaker's name in silver capitals between two
  // fine wings, the words under it, on a soft shade that has no edge anywhere, so the line reads over snow as
  // over a cellar and does not sit on the world as a box.
  //
  // How lines follow each other:
  //   - the same speaker goes on: the name and its wings stay, the words lift away and the next ones rise in;
  //   - another speaker, or a line after a silence: the line that was up leaves while the new one comes in,
  //     the two in the same place;
  //   - the line is over: the words lift away first, then the name and its wings draw in, then the shade.
  // A line that is leaving is never the live one (.subtitle): what is read from the page is the line now up.
  import { onMount } from 'svelte';
  import { bridge, connectCore, sendLayout, shiftOf } from '@lodestar/ui';

  const EXIT_MS = 640; // a line leaving, to the end of its last fade (the styles' times, and a little more)
  const SWAP_MS = 160; // the same speaker's words lifting away before the next words come
  const LONG = 260; // a line of more than this many characters (four lines and more) is set a size smaller

  // { id, speaker, line, turn, swapping, gone, since, after }
  //   turn      counts the words this card has shown: each new one is drawn anew, so it rises in
  //   swapping  the words are lifting away for the same speaker's next ones
  //   gone      the card is leaving; since is when it began
  //   after     the card came while another was leaving, so it waits a moment for the old one to clear
  let cards = $state([]);
  let ids = 0;
  let last = ''; // the plugin's last text, as it came
  let over = true; // that text said nothing: the page owes the plugin 'idle' once nothing is drawn
  let letterbox = $state(0); // active cinematic letterbox bar fraction (e.g. SceneDirector filming an NPC scene)
  const swaps = new Map(); // card id -> { timer, line }
  let sweeping = 0;

  const speechBottom = $derived(Math.max(132, Math.max(0, Math.min(270, letterbox * 1080)) + 24));

  // The game's text is marked up for its own movie. The page draws text only, never the markup.
  const plain = (text) =>
    text
      .replace(/<[^>]*>/g, '')
      .replace(/&nbsp;/g, ' ')
      .replace(/&lt;/g, '<')
      .replace(/&gt;/g, '>')
      .replace(/&amp;/g, '&')
      .trim();

  // The game puts the speaker's name in front of the line, in a font tag of its own colour. Null when the
  // line says nothing.
  function read(raw) {
    const text = String(raw ?? '');
    const named = text.match(/^\s*<font[^>]*>([\s\S]*?)<\/font>\s*:?\s*([\s\S]*)$/i);
    const line = plain(named ? named[2] : text);
    return line ? { speaker: named ? plain(named[1]).replace(/:$/, '') : '', line } : null;
  }

  // Leaving cards are taken out by a timer, not by the end of their animation. One whose time is long past
  // goes at once: the view may have been hidden with the page's timers held. Once nothing is drawn after the
  // plugin's empty text, the page says 'idle'.
  function prune() {
    const now = performance.now();
    if (cards.some((card) => card.gone && now - card.since >= EXIT_MS)) cards = cards.filter((card) => !card.gone || now - card.since < EXIT_MS);
    return now;
  }

  function sweep() {
    clearTimeout(sweeping);
    const now = prune();
    const left = cards.filter((card) => card.gone).map((card) => EXIT_MS - (now - card.since));
    if (left.length) sweeping = setTimeout(sweep, Math.max(16, Math.min(...left)));
    else if (over && !cards.length) bridge.send('idle', last);
  }

  function leave(card) {
    const swap = swaps.get(card.id);
    if (swap) {
      // Its words are already lifting away: they go on, and the next words never come.
      clearTimeout(swap.timer);
      swaps.delete(card.id);
    }
    card.gone = true;
    card.since = performance.now();
  }

  // The same speaker's next words, once the ones up have lifted away. Words that come while others are
  // lifting away take their turn at the end of the same lift.
  function swap(card, line) {
    const waiting = swaps.get(card.id);
    if (waiting) {
      waiting.line = line;
      return;
    }
    const entry = { line, timer: 0 };
    entry.timer = setTimeout(() => {
      swaps.delete(card.id);
      card.line = entry.line;
      card.turn += 1;
      card.swapping = false;
    }, SWAP_MS);
    swaps.set(card.id, entry);
    card.swapping = true;
  }

  // Lines of the same length: the words are held to the narrowest width that keeps their number of lines, so
  // a last word is never left alone on a line of its own. Measured once, when the words are drawn.
  function even(node) {
    const fit = () => {
      node.style.maxWidth = '';
      const leading = parseFloat(getComputedStyle(node).lineHeight);
      if (!(leading > 0)) return;
      const rows = () => Math.round(node.getBoundingClientRect().height / leading);
      const count = rows();
      if (!(count > 1)) return;
      let wide = node.getBoundingClientRect().width;
      let narrow = wide / count;
      for (let i = 0; i < 6 && wide - narrow > 2; i += 1) {
        const mid = (wide + narrow) / 2;
        node.style.maxWidth = `${mid}px`;
        if (rows() > count) narrow = mid;
        else wide = mid;
      }
      node.style.maxWidth = `${Math.ceil(wide) + 1}px`;
    };
    fit();
    if (!fontsReady && document.fonts?.ready) {
      document.fonts.ready.then(() => {
        fontsReady = true;
        if (node.isConnected) fit();
      });
    }
  }

  bridge.onRaw('letterbox', (raw) => {
    const n = Number(raw);
    letterbox = Number.isFinite(n) && n > 0 ? n : 0;
  });

  bridge.onRaw('subtitle', (raw) => {
    last = String(raw ?? '');
    prune();
    const next = read(raw);
    const live = cards.find((card) => !card.gone);
    over = !next;

    if (!next) {
      if (live) leave(live);
      sweep();
      return;
    }
    if (live && live.speaker === next.speaker) {
      // The host replacing the page sends what is up again: nothing changes.
      if (live.line !== next.line || swaps.has(live.id)) swap(live, next.line);
      return;
    }
    if (live) leave(live);
    cards.push({
      id: ++ids,
      speaker: next.speaker,
      line: next.line,
      turn: 0,
      swapping: false,
      gone: false,
      since: 0,
      after: cards.some((card) => card.gone),
    });
    sweep();
  });

  // The room the longest line takes: 1180 full units wide in the middle, its foot 132 up, 250 tall at the
  // UI's scale (the name and five lines of words).
  const layout = ({ wide, scale }) => [{ name: 'Subtitles', x: (wide - 1180) / 2, y: 1080 - 132 - 250 * scale, w: 1180, h: 250 * scale }];

  onMount(() => {
    connectCore();
    sendLayout(layout);
  });
</script>

<div class="speech" style:--ls-sub-bottom={speechBottom} style:translate={shiftOf('Subtitles')}>
  {#each cards as card (card.id)}
    <div class="card" class:subtitle={!card.gone} class:gone={card.gone} class:after={card.after} class:quiet={!card.speaker} class:long={card.line.length > LONG}>
      <div class="shade"><div class="wash"></div></div>
      <div class="crest">
        <span class="arm toward"><span class="wing"></span></span>
        {#if card.speaker}
          <span class="stud"></span>
          <span class="speaker">{card.speaker}</span>
          <span class="stud"></span>
        {:else}
          <span class="star"></span>
        {/if}
        <span class="arm away"><span class="wing"></span></span>
      </div>
      <div class="say" class:swapping={card.swapping}>
        {#key card.turn}
          <div class="text" class:again={card.turn > 0} use:even>{card.line}</div>
        {/key}
      </div>
    </div>
  {/each}
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Low on the screen, over the attribute bars. Every length is in units of a 1080-line screen: where the line
     stands and how wide it may run in full units (--uf), the line itself (its type, name, wings, shade and
     measure) at the UI scale (--u). A line that leaves and the one that takes its place stand in the same
     cell, both on its foot. */
  .speech {
    position: fixed;
    bottom: calc(var(--uf) * var(--ls-sub-bottom, 132));
    left: 0;
    display: grid;
    grid-template-rows: auto;
    grid-template-columns: 100%;
    justify-items: center;
    align-items: end;
    width: 100%;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    -webkit-font-smoothing: antialiased;
    pointer-events: none;
  }

  .card {
    position: relative;
    grid-row: 1;
    grid-column: 1;
    display: flex;
    flex-direction: column;
    align-items: center;
    min-width: calc(var(--u) * 620);
    max-width: calc(var(--uf) * 1180);
    padding: calc(var(--u) * 22) calc(var(--u) * 40) calc(var(--u) * 26);
    box-sizing: border-box;
  }

  /* ---- The shade: a band of the canvas colour behind the words, soft at its top and foot, that thins out
     over a long way to each side, so it has no edge anywhere and does not sit on the world as a box. Drawn as
     one box: the fall to each side is its colour, the fall to top and foot its mask. Boxes laid side by side
     leave a fine light seam where they meet in the game, at a UI scale that puts the join between pixels. ---- */

  .shade {
    position: absolute;
    top: calc(var(--u) * -30);
    right: calc(var(--u) * -260);
    bottom: calc(var(--u) * -32);
    left: calc(var(--u) * -260);
    pointer-events: none;
  }

  .wash {
    width: 100%;
    height: 100%;
    background: linear-gradient(90deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .2) calc(var(--u) * 90), rgba(var(--ls-canvas-rgb), .52) calc(var(--u) * 198), rgba(var(--ls-canvas-rgb), .62) calc(var(--u) * 320), rgba(var(--ls-canvas-rgb), .62) calc(100% - var(--u) * 320), rgba(var(--ls-canvas-rgb), .52) calc(100% - var(--u) * 198), rgba(var(--ls-canvas-rgb), .2) calc(100% - var(--u) * 90), rgba(var(--ls-canvas-rgb), 0));
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), rgba(0, 0, 0, .32) 14%, rgba(0, 0, 0, .84) 31%, #000 50%, rgba(0, 0, 0, .84) 69%, rgba(0, 0, 0, .32) 86%, rgba(0, 0, 0, 0));
    animation: ls-fade .3s ease both;
  }

  /* ---- The crest: the speaker's name between two fine wings that draw out from it. A line with no
     speaker has a lodestar's point of light there instead, on shorter wings. ---- */

  .crest {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: 100%;
  }

  /* The wings take what the name leaves, to a length of their own. */
  .arm {
    display: flex;
    flex: 1 1 0;
    min-width: calc(var(--u) * 36);
    max-width: calc(var(--u) * 150);
    height: 1px;
  }

  .quiet .arm {
    max-width: calc(var(--u) * 96);
  }

  .toward {
    transform-origin: 100% 50%;
  }

  .away {
    transform-origin: 0 50%;
  }

  .wing {
    flex: 1;
    height: 1px;
    animation: sub-wing .56s var(--ls-ease-out) .04s both;
  }

  .toward .wing {
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .22) 45%, rgba(255, 255, 255, .62));
    transform-origin: 100% 50%;
  }

  .away .wing {
    background: linear-gradient(90deg, rgba(255, 255, 255, .62), rgba(255, 255, 255, .22) 55%, rgba(255, 255, 255, 0));
    transform-origin: 0 50%;
  }

  .stud {
    flex: none;
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin: 0 calc(var(--u) * 14);
    background: linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563);
    transform: rotate(45deg);
    animation: ls-fade .4s ease .14s both;
  }

  /* One line: a name too long for it ends in an ellipsis. */
  .speaker {
    flex: none;
    max-width: calc(var(--u) * 760);
    /* As much room before the first letter as the tracking leaves after the last: the name stands in the
       middle of its wings. */
    padding-left: .22em;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-small);
    font-weight: 500;
    line-height: 1.3;
    letter-spacing: .22em;
    text-align: center;
    text-transform: uppercase;
    color: var(--ls-gold-lit);
    text-shadow:
      0 1px 2px rgba(0, 0, 0, .9),
      0 0 calc(var(--u) * 14) rgba(0, 0, 0, .75),
      0 0 calc(var(--u) * 18) rgba(var(--ls-ice-rgb), .22);
    animation: sub-name .4s var(--ls-ease-out) .06s both;
  }

  /* The point of light of a line no one is named for. */
  .star {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: 0 calc(var(--u) * 12);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow:
      0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8),
      0 0 calc(var(--u) * 12) var(--ls-glow-far);
    animation: ls-fade .4s ease .1s both;
  }

  /* ---- The words. A measure of about seventy-five letters, so it is in the letters' unit; a long line is
     set a size smaller. ---- */

  .say {
    position: relative;
    max-width: calc(var(--u) * 860);
    margin-top: calc(var(--u) * 12);
  }

  .quiet .say {
    margin-top: calc(var(--u) * 10);
  }

  .text {
    font-size: calc(var(--u) * 25);
    font-weight: 400;
    line-height: calc(var(--u) * 36);
    text-align: center;
    color: var(--ls-ink);
    text-shadow:
      0 1px 2px rgba(0, 0, 0, .95),
      0 0 calc(var(--u) * 10) rgba(0, 0, 0, .7),
      0 0 calc(var(--u) * 24) rgba(0, 0, 0, .45);
    /* A word longer than the line is broken, so nothing runs out of the shade. */
    overflow-wrap: break-word;
    word-wrap: break-word;
    animation: sub-words .42s var(--ls-ease-out) .09s both;
  }

  /* A line no one is named for: narration, a sound. A shade softer than speech. */
  .quiet .text {
    color: var(--ls-ink-2);
  }

  .long .text {
    font-size: calc(var(--u) * 22);
    line-height: calc(var(--u) * 32);
  }

  /* After a line that is still leaving: the name and the words wait for the old ones to clear. */
  .after .speaker {
    animation-delay: .14s;
  }

  .after .text {
    animation-delay: .2s;
  }

  /* The same speaker's next words come at once. */
  .card .text.again {
    animation-delay: 0s;
  }

  .say.swapping {
    animation: sub-lift .16s cubic-bezier(.4, 0, 1, 1) both;
  }

  /* ---- Leaving: the words lift away, then the name dims and its wings draw in, then the shade goes. The
     fades are on boxes round the parts that came in, so a line cut short while it was coming in leaves
     from where it had got to. ---- */

  .gone .say:not(.swapping) {
    animation: sub-lift .3s cubic-bezier(.4, 0, .7, 1) both;
  }

  .gone .crest {
    animation: ls-fade-out .34s ease .1s both;
  }

  .gone .arm {
    animation: sub-draw-in .42s cubic-bezier(.5, 0, .75, 1) .06s both;
  }

  .gone .shade {
    animation: ls-fade-out .44s ease .16s both;
  }

  @keyframes sub-wing {
    from { opacity: 0; transform: scaleX(.25); }
    to { opacity: 1; transform: none; }
  }

  @keyframes sub-name {
    from { opacity: 0; transform: translateY(calc(100vh / 1080 * 3)); }
    to { opacity: 1; transform: none; }
  }

  @keyframes sub-words {
    from { opacity: 0; transform: translateY(calc(100vh / 1080 * 6)); }
    to { opacity: 1; transform: none; }
  }

  @keyframes sub-lift {
    from { opacity: 1; transform: none; }
    to { opacity: 0; transform: translateY(calc(100vh / 1080 * -5)); }
  }

  @keyframes sub-draw-in {
    from { opacity: 1; transform: none; }
    to { opacity: 0; transform: scaleX(.3); }
  }

  /* Less motion: everything fades where it stands. */
  @media (prefers-reduced-motion: reduce) {
    .wing,
    .speaker,
    .text {
      animation-name: ls-fade;
    }

    .say.swapping,
    .gone .say:not(.swapping),
    .gone .arm {
      animation-name: ls-fade-out;
    }
  }
</style>
