<script>
  // Talking to someone. The world stays in view: the topics the player may pick from stand on a plate at the
  // right of whoever speaks, and the line being said stands low in the middle under the speaker's name.
  // docs/contracts/dialogue.md has every message.
  //
  // The state, which also comes as an update whenever the game says something new: 'speaker', the 'text' of
  // the line being said, the 'topics' ({ text, isNew, index }), 'selected' (the game's number of the topic it
  // has selected, or -1), 'lists' (it goes up with each new list of topics), 'list' (the topics are up),
  // 'exit' (the game shows a way out) and 'closing'.
  // The page sends 'pick|<the game's number for the topic>', 'skip' (the line being said is cut short) and
  // 'cancel' (the player wants out: the game's movie decides what that does, a greeting is skipped first).
  // Escape and the pad's B are always the page's: the game ends the conversation, not the page.
  //
  // A topic that ends in the game's own mark for a speech check or a price ("(Persuade)", "(10 gold)") has
  // that mark's painted icon before it; any other has a pip, lit until it has been said. The text is always
  // drawn as the game wrote it.
  // Everything else is the menu shell's.
  import { onMount, tick } from 'svelte';
  import { connectMenu, listWindow, pointerMoved, showRow, wheelList } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';

  // A line of more than this many characters is set smaller.
  const LONG = 260;
  // The game's marks at the end of a topic, in English, and the painted icon for each.
  const marks = [
    [/\(\s*persuade\s*\)\s*$/i, 'persuade'],
    [/\(\s*intimidate\s*\)\s*$/i, 'intimidate'],
    [/\(\s*bribe\s*\)\s*$/i, 'bribe'],
    [/\(\s*\d[\d,.]*\s+gold\s*\)\s*$/i, 'gold'],
  ];
  const markOf = (text) => marks.find(([ends]) => ends.test(text))?.[1] ?? '';

  let shown = $state(null); // { speaker, text, topics, selected, lists, list, exit, closing }
  let at = $state(0); // the selected topic
  let lists = -1; // the count of the list of topics the selection was last set for
  let keys = $state({});
  let list = $state(); // the topics' own box, which the page scrolls
  let scroll = $state(null); // { top, size }: the list's window as parts of the list; null when all of it shows
  let light = $state(null); // { top, height }: where the selected topic is in its list, in pixels
  let area = $state(); // the line being said, when it is longer than its window
  let menu;

  const topics = $derived(shown && shown.list && !shown.closing && shown.topics?.length ? shown.topics : null);
  const line = $derived(String(shown?.text ?? ''));

  // Active top/bottom cinematic letterbox bar height (e.g. Cinematic Conversation Camera), in 1080-line full
  // units. Zero when none is active, keeping every normal measurement unchanged.
  const bar = $derived(Math.max(0, Math.min(270, Number(shown?.letterbox ?? 0) * 1080)));
  const frame = $derived.by(() => {
    const footBottom = 18 + bar;
    const saidBottom = Math.max(98, 80 + bar);
    const chooseTop = Math.max(96, 16 + bar);
    const chooseBottom = Math.min(saidBottom + 274, Math.max(saidBottom + 210, 1080 - chooseTop - 226));
    const listMax = Math.max(54, Math.min(440, 1080 - chooseTop - chooseBottom - 172));
    return { shadeBottom: bar, footBottom, saidBottom, chooseTop, chooseBottom, listMax };
  });

  // With each new list of topics the selection goes to the one the game has selected.
  function take(state) {
    if (!state || !Array.isArray(state.topics)) {
      shown = null;
      return;
    }
    if (state.lists !== lists) {
      lists = state.lists;
      at = Math.max(0, state.topics.findIndex((topic) => topic.index === state.selected));
    }
    shown = state;
  }

  function onShow(state, bound) {
    keys = bound;
    lists = -1;
    take(state);
    menu.holdEscape(true);
  }

  function onHide() {
    shown = null;
    lists = -1;
  }

  function onUpdate(message) {
    if (message.topics) take(message);
  }

  const pick = (i) => menu.send(`pick|${topics[i].index}`);
  const skip = () => menu.send('skip');
  const leave = () => menu.send('cancel');
  const move = (to) => (at = to);

  // A window of topics up or down, to the list's ends and no further. The topics are not all one height: the
  // selection goes to the last topic a window away that would still show whole.
  function page(by) {
    const rows = list.children;
    const most = topics.length - 1;
    const goal = rows[at].offsetTop + by * (list.clientHeight - rows[at].offsetHeight);
    let to = at;
    if (by > 0) while (to < most && rows[to + 1].offsetTop <= goal) to += 1;
    else while (to > 0 && rows[to - 1].offsetTop >= goal) to -= 1;
    move(to === at ? Math.max(0, Math.min(most, at + by)) : to);
  }

  // PageUp and PageDown: a window of topics at a time, or of the line when the topics are down. 1 to 9: that
  // one of the first nine topics, said outright.
  function onKey(event) {
    if (!shown || shown.closing) return;
    const by = event.code === 'PageUp' ? -1 : event.code === 'PageDown' ? 1 : 0;
    if (by && topics) page(by);
    else if (by) area?.scroll(by * 2);
    const nth = /^Digit[1-9]$/.test(event.code) ? event.code[5] - 1 : -1;
    if (topics?.[nth] && !event.repeat) pick(nth);
  }

  function onAction(action, event) {
    if (!shown || shown.closing) return;
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) leave();
    } else if (!topics) {
      if (action === 'up' || action === 'down') area?.scroll(action === 'up' ? -1 : 1);
      else if (action === 'accept' && !event.repeat) skip();
    } else if (action === 'up' || action === 'down') {
      move((at + (action === 'up' ? topics.length - 1 : 1)) % topics.length);
    } else if (action === 'accept' && !event.repeat) {
      pick(at);
    }
  }

  // Where the list's window is, and where the selected topic is in the list, for the bar and the light.
  function look() {
    const row = topics ? list?.children[at] : null;
    scroll = topics ? listWindow(list) : null;
    light = row ? { top: row.offsetTop, height: row.offsetHeight } : null;
  }

  // Keeps the selected topic inside the list's window, with every new list too.
  $effect(() => {
    const chosen = at;
    const up = topics;
    tick().then(() => {
      if (up) showRow(list, chosen);
      look();
    });
  });

  // Topics that change their height (a font that came late, a window of another size) move the selected one:
  // it is shown again.
  const watch = window.ResizeObserver
    ? new ResizeObserver(() => {
        if (topics) showRow(list, at);
        look();
      })
    : null;
  function sized(row) {
    watch?.observe(row);
    return { destroy: () => watch?.unobserve(row) };
  }

  // The wheel moves the list's window, and the selection goes to the topic that comes under the pointer.
  function wheel(event) {
    const to = wheelList(list, event);
    if (to >= 0 && to < topics.length) move(to);
    look();
  }

  const hints = $derived(
    !shown || shown.closing
      ? []
      : [
          { action: 'accept', label: topics ? 'Say' : 'Skip', onpick: () => (topics ? pick(at) : skip()) },
          ...(shown.exit ? [{ action: 'cancel', label: 'Leave', onpick: leave }] : []),
        ],
  );

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    window.addEventListener('resize', look);
    return () => {
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('resize', look);
      watch?.disconnect();
    };
  });
</script>

<Screen scrim={false}>
  {#if shown}
    <div
      class="menu"
      class:leaving={shown.closing}
      style:--ls-dlg-shade-bottom={frame.shadeBottom}
      style:--ls-dlg-foot-bottom={frame.footBottom}
      style:--ls-dlg-said-bottom={frame.saidBottom}
      style:--ls-dlg-choose-top={frame.chooseTop}
      style:--ls-dlg-choose-bottom={frame.chooseBottom}
      style:--ls-dlg-list-max={frame.listMax}
    >
      {#if !topics}
        <!-- A click anywhere cuts the line short, as in the game's own menu. -->
        <button class="anywhere" aria-label="Skip the line" onclick={skip}></button>
      {/if}

      {#if topics}
        <div class="choose">
          <div class="plate">
            <Panel art="person" kicker={shown.speaker ? 'Speaking with' : ''} title={shown.speaker} tone="deep" flush>
              <div class="pick">
                <div class="list" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999} bind:this={list} onwheel={wheel}>
                  {#each topics as topic, i (topic.index)}
                    {@const mark = markOf(topic.text)}
                    <button
                      class="topic"
                      class:selected={at === i}
                      class:old={!topic.isNew}
                      style:animation-delay="{Math.min(i, 10) * 26}ms"
                      use:sized
                      onmousemove={(event) => pointerMoved(event) && at !== i && move(i)}
                      onclick={() => pick(i)}
                    >
                      <span class="glyph">
                        {#if mark}<Art name={mark} size={40} glow lit={at === i} dim={!topic.isNew && at !== i} />{:else}<span class="pip"></span>{/if}
                      </span>
                      <span class="words">{topic.text}</span>
                      <span class="number">{i < 9 ? i + 1 : ''}</span>
                    </button>
                  {/each}
                  {#if light}
                    <div class="light" style:height="{light.height}px" style:transform="translateY({light.top}px)"><span class="bar"></span></div>
                  {/if}
                </div>
                {#if scroll}
                  <Scrollbar
                    top={scroll.top}
                    size={scroll.size}
                    onseek={(top) => {
                      list.scrollTop = top * list.scrollHeight;
                      look();
                    }}
                  />
                {/if}
              </div>
            </Panel>
          </div>
        </div>
      {/if}

      {#if line}
        <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
        <div class="said" class:long={line.length > LONG} onclick={() => !topics && skip()}>
          {#if shown.speaker}
            <div class="speaker">{shown.speaker}</div>
            <div class="under"><Rule mark soft /></div>
          {/if}
          {#key line}
            <div class="saying">
              <ScrollArea bind:this={area} step={60}><div class="words">{line}</div></ScrollArea>
            </div>
          {/key}
        </div>
      {/if}

      <div class="shade"></div>
      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  {/if}
</Screen>

<style>
  /* Where the plate, the line and the bar stand and how large they are is the frame, in full units (--uf);
     what is in them is at the UI scale (--u). */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  /* The game is ending the conversation: the page goes before the menu does. */
  .leaving {
    pointer-events: none;
    animation: ls-fade-out .18s ease both;
  }

  .anywhere {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    padding: 0;
    border: 0;
    background: none;
    cursor: default;
  }

  /* The world is not darkened under this menu. A shade at the foot keeps the hints readable over snow. */
  .shade {
    position: absolute;
    right: 0;
    bottom: calc(var(--uf) * var(--ls-dlg-shade-bottom, 0));
    left: 0;
    height: calc(var(--uf) * 190);
    background: linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .86), rgba(var(--ls-canvas-rgb), .5) 42%, rgba(var(--ls-canvas-rgb), 0));
    pointer-events: none;
  }

  .foot {
    position: absolute;
    right: calc(var(--uf) * 96);
    bottom: calc(var(--uf) * var(--ls-dlg-foot-bottom, 18));
    left: calc(var(--uf) * 96);
  }

  /* The topics, at the right of the middle of the screen, where the game's own are and whoever speaks is not.
     On a screen too narrow for that the plate is as wide as there is room. */
  .choose {
    position: absolute;
    top: calc(var(--uf) * var(--ls-dlg-choose-top, 96));
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * var(--ls-dlg-choose-bottom, 372));
    left: 50%;
    display: flex;
    flex-direction: column;
    justify-content: center;
    max-width: calc(var(--uf) * 640);
    margin-left: calc(var(--uf) * 230);
    pointer-events: none;
  }

  .plate {
    pointer-events: auto;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  /* A long name breaks; Panel ends one of more than two lines in an ellipsis. */
  .plate :global(h2) {
    overflow-wrap: break-word;
  }

  .pick {
    display: flex;
    padding: calc(var(--u) * 8) 0 calc(var(--u) * 12);
  }

  /* Scrolled by the page itself: to keep the selected topic in view, and by the wheel. Topics fade out at an
     end that has more beyond it. */
  .list {
    position: relative;
    flex: 1;
    min-width: 0;
    max-height: calc(var(--uf) * var(--ls-dlg-list-max, 440));
    overflow: hidden;
  }

  .list.above {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .list.below {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .list.above.below {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  /* A topic is as tall as its words: up to six lines of them. */
  .topic {
    position: relative;
    z-index: 1;
    display: flex;
    align-items: center;
    width: 100%;
    min-height: calc(var(--u) * 54);
    margin: 0;
    padding: calc(var(--u) * 10) calc(var(--u) * 20) calc(var(--u) * 10) calc(var(--u) * 16);
    box-sizing: border-box;
    /* A mark's glow stays in its topic: under the last topic it would make the list longer than it is. */
    overflow: hidden;
    border: 0;
    font: inherit;
    font-size: var(--ls-text-body);
    line-height: 1.32;
    letter-spacing: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    cursor: pointer;
    /* Topics arrive by fading alone: one that moved would make the list longer than it is while it did. */
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Before a topic: the painted mark of a speech check or a price, or a pip that is lit until it is said. */
  .glyph {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 40);
    margin-right: calc(var(--u) * 12);
  }

  .pip {
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .8);
    transform: rotate(45deg);
  }

  .old .pip {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    border: 1px solid rgba(255, 255, 255, .34);
    background: none;
    box-shadow: none;
  }

  .words {
    display: -webkit-box;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 6;
    overflow-wrap: break-word;
    transition:
      transform var(--ls-t2) var(--ls-ease-out),
      color var(--ls-t2) ease;
  }

  /* A topic the player has asked about before. */
  .old .words {
    color: var(--ls-mute);
  }

  .selected .words {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
    transform: translateX(calc(var(--u) * 5));
  }

  /* The key that says the topic outright, for the first nine. The later topics keep the room, so every
     topic's words end at the same place. The pad has no such key. */
  .number {
    flex: none;
    width: calc(var(--u) * 24);
    margin-left: calc(var(--u) * 14);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    line-height: calc(var(--u) * 22);
    text-align: center;
    color: var(--ls-faint);
    background:
      linear-gradient(rgba(255, 255, 255, .16), rgba(255, 255, 255, .16)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(255, 255, 255, .16), rgba(255, 255, 255, .16)) left bottom / 100% 1px no-repeat,
      linear-gradient(rgba(255, 255, 255, .16), rgba(255, 255, 255, .16)) left top / 1px 100% no-repeat,
      linear-gradient(rgba(255, 255, 255, .16), rgba(255, 255, 255, .16)) right top / 1px 100% no-repeat;
  }

  .number:empty,
  :global(html[data-ml-input='gamepad']) .number {
    visibility: hidden;
  }

  .selected .number {
    color: var(--ls-ink-2);
  }

  /* The light on the selected topic, as on the row of any list: a wash with ice gathered at its left, a line
     over and under it, and a lit bar at the left. It slides from topic to topic, under their words. */
  .light {
    position: absolute;
    top: 0;
    right: 0;
    left: 0;
    z-index: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    pointer-events: none;
    transition: transform .14s cubic-bezier(.2, .8, .2, 1);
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

  /* Who speaks and the line, low in the middle, where the game's subtitles are: on a shade that fades out at
     both sides, so that the words read over snow as over a cellar. */
  .said {
    position: absolute;
    bottom: calc(var(--uf) * var(--ls-dlg-said-bottom, 98));
    left: 50%;
    display: flex;
    flex-direction: column;
    align-items: center;
    width: calc(var(--uf) * 1180);
    margin-left: calc(var(--uf) * -590);
    /* The words keep to the middle of the shade, where it is darkest, at any UI scale. */
    padding: calc(var(--u) * 16) calc(var(--uf) * 150) calc(var(--u) * 20);
    box-sizing: border-box;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .said::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * -14);
    right: 0;
    bottom: calc(var(--u) * -14);
    left: 0;
    background: linear-gradient(90deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .86) 18%, rgba(var(--ls-canvas-rgb), .86) 82%, rgba(var(--ls-canvas-rgb), 0));
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 24%, #000 76%, rgba(0, 0, 0, 0));
    pointer-events: none;
  }

  .speaker,
  .under,
  .saying {
    position: relative;
  }

  /* Two lines of a name at most. */
  .speaker {
    display: -webkit-box;
    max-width: 100%;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    font-size: var(--ls-text-small);
    font-weight: 500;
    line-height: 1.3;
    letter-spacing: var(--ls-track-caps);
    text-align: center;
    text-transform: uppercase;
    overflow-wrap: break-word;
    color: var(--ls-gold-lit);
    text-shadow: var(--ls-text-shadow);
  }

  .under {
    width: calc(var(--u) * 420);
    margin: calc(var(--u) * 7) 0 calc(var(--u) * 9);
  }

  /* The line has a window of four lines: a longer one is set smaller, and scrolls. */
  .saying {
    display: flex;
    width: 100%;
    max-height: calc(var(--u) * 140);
    animation: ls-fade var(--ls-t3) ease both;
  }

  .saying .words {
    display: block;
    font-size: calc(var(--u) * 24);
    line-height: calc(var(--u) * 35);
    text-align: center;
    white-space: pre-wrap;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    transition: none;
  }

  .long .saying {
    max-height: calc(var(--u) * 145);
  }

  .long .saying .words {
    font-size: var(--ls-text-body);
    line-height: calc(var(--u) * 29);
  }
</style>
