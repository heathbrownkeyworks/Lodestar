<script>
  // The system tab's controls page (what a page gets and may export is in System.svelte): the game's bindings
  // as the game lists them for the device it is played with, binding another key or button to an action,
  // and putting them back to the game's defaults after a yes. The game reads the press to bind itself: the
  // plugin lends it the keyboard and the pad, so the page gets no key until the game has answered.
  // The page asks its code with 'list', when it opens and when it is back from a message of the game's, and
  // is answered with
  //   { rows: [{ text, name, buttonName, fixed }], reset }
  // a row for each action in the game's order: its name in the player's language, the game's name for what
  // is bound to it, and whether the game keeps it as it is. 'reset' puts every binding back and is answered
  // the same way, with `reset`. 'rebind|<text>' says the player chose that action: the next press is bound
  // to it, and the answer is the list anew with `bound`, false for a press the game does not take ({ bound:
  // null } when the game waits for no press after all).
  // The bindings stand in a plate at the left. The plate beside it shows the device they are for, and says
  // what the page waits for or last did.
  // Typing narrows the bindings to the actions whose name holds what was typed (filter.svelte.js).
  import { onMount } from 'svelte';
  import { listWindow, pageRows, pointerMoved, showRow, wheelList, Filter, remember, placeOf } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import Marked from '@lodestar/ui/Marked.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  let { send, hint } = $props();

  // The key that asks for the defaults, as in the game's own menu. The pad's is 'tertiary' (Y).
  const resetKey = 'KeyT';

  // What the page says of what it last did.
  const reserved = 'That button is reserved.';
  const restored = 'Defaults restored';

  let rows = $state(null); // null until the plugin has answered
  let at = $state(0); // the selected row
  let ask = $state(false); // the question before the defaults is up
  let askAt = $state(0); // 0 is Yes
  let note = $state(''); // what the page last did
  let binding = $state(null); // the row the game is waiting for a press for
  let quiet = 0; // until when keys are passed over: the press that was bound is still down
  let list = $state();
  let scroll = $state(null); // { top, size }: the list's window as parts of the list; null when all of it shows
  let byMouse = false; // the mouse moved the selection: the list does not scroll on for it

  // The actions whose name holds what was typed: the selection is a place among these.
  const filter = new Filter({ armed: () => !!rows?.length && !ask && !binding, onchange: refilter });
  const shown = $derived(rows && (filter.text.trim() ? rows.filter((r) => filter.test(r.name)) : rows));

  // What was typed changed: the selected action stays selected while it still matches, and the first that
  // does is selected when it no longer does.
  let pointed = null;
  $effect(() => {
    pointed = shown?.[at]?.text ?? pointed;
  });
  function refilter() {
    at = Math.max(0, shown?.findIndex((r) => r.text === pointed) ?? 0);
  }

  $effect(() => {
    if (shown?.[at] && !filter.text.trim()) remember('journal/controls', { id: shown[at].text, at, top: 0 });
  });

  // The game's names for keys read well as they are (W, L-Shift, Enter). The mouse's are numbered, and the
  // pad's start with the kind of pad.
  const mouse = { mouse1: 'Left Mouse', mouse2: 'Right Mouse', mouse3: 'Middle Mouse', mousewheelup: 'Wheel Up', mousewheeldown: 'Wheel Down' };
  const ofPad = (name) => /^(360|ps3)_/i.test(name ?? '');
  const ofMouse = (name) => /^mouse/i.test(name ?? '');
  function button(name) {
    if (!name) return 'None';
    const lower = name.toLowerCase();
    if (mouse[lower]) return mouse[lower];
    return ofPad(lower) ? lower.slice(lower.indexOf('_') + 1).toUpperCase() : name;
  }

  // The device the game lists the bindings of: the pad when a row has one of the pad's buttons.
  const onPad = $derived(!!rows?.some((r) => ofPad(r.buttonName)));

  onMount(() => send('list'));

  export function again() {
    binding = null;
    send('list');
  }

  export function locked() {
    return !!ask || !!binding;
  }

  export function update(message) {
    if ('bound' in message) {
      binding = null;
      quiet = performance.now() + 400;
      note = message.bound === false ? reserved : '';
    }
    if (!message.rows) return;
    const first = !rows;
    rows = message.rows;
    // The action the page was left on is found again when it comes back, until the game quits (memory.js).
    at = first ? Math.max(0, placeOf('journal/controls', shown, (r) => r.text)) : Math.min(at, Math.max(0, shown.length - 1));
    if (message.reset) note = restored;
  }

  // Accept on an action: the next press is bound to it. A fixed action too: what the game allows is the
  // game's to say, and the mark is only what its control map tells.
  function choose(i) {
    const row = shown?.[i];
    if (!row || ask || binding) return;
    at = i;
    note = '';
    binding = row;
    send(`rebind|${row.text}`);
  }

  function toDefaults() {
    if (!rows || ask) return;
    ask = true;
    askAt = 0;
  }

  function answer(yes) {
    ask = false;
    if (!yes) return;
    note = '';
    send('reset');
  }

  // Cancel and back leave the question; at the list they are left to the tab, which leaves the page.
  export function action(what, event) {
    if (binding || performance.now() < quiet) return true;
    const out = (what === 'cancel' || what === 'back') && !event.repeat;
    if (ask) {
      if (what === 'left' || what === 'right') askAt = 1 - askAt;
      else if (what === 'accept' && !event.repeat) answer(askAt === 0);
      else if (out) answer(false);
      return true;
    }
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (by && shown?.length) at = (at + by + shown.length) % shown.length;
    else if (what === 'accept' && !event.repeat) choose(at);
    else if (what === 'tertiary' && !event.repeat) toDefaults();
    else if (what === 'pageUp' || what === 'pageDown') key(event);
    else return false;
    return true;
  }

  // PageUp and PageDown over the list, and the key for the defaults.
  export function key(event) {
    if (binding || performance.now() < quiet) return true;
    if (ask || !shown?.length) return false;
    const page = pageRows(list, event);
    if (page) {
      at = Math.max(0, Math.min(shown.length - 1, at + page));
      return true;
    }
    if (event.code === resetKey && !event.repeat) {
      toDefaults();
      return true;
    }
    return false;
  }

  // Keeps the selected row inside the list's window, with the one before and the one after it while there
  // is room, so it stands clear of the ends where the rows fade.
  $effect(() => {
    if (shown?.length) {
      if (!byMouse) {
        showRow(list, at - 1);
        showRow(list, at + 1);
      }
      showRow(list, at);
      byMouse = false;
    }
    scroll = listWindow(list);
  });

  $effect(() => {
    hint(
      binding
        ? []
        : filter.typing
          ? [
              { caption: 'Enter', text: 'Done' },
              { caption: 'Esc', text: 'Clear' },
            ]
        : ask
        ? [
            { action: 'accept', text: 'Choose' },
            { action: 'cancel', text: 'No' },
          ]
        : rows
          ? [
              { action: 'accept', text: 'Bind' },
              { action: 'tertiary', key: resetKey, text: 'Defaults' },
              { caption: 'PgUp PgDn', text: 'Page' },
              ...(filter.active ? [{ caption: 'Esc', text: 'Clear filter' }] : []),
            ]
          : [],
    );
  });

  // The wheel moves the list's window, and the selection goes to the row that comes under the pointer.
  function wheel(event) {
    if (ask || binding) return;
    const to = wheelList(list, event);
    if (to >= 0 && to < (shown?.length ?? 0)) mouseTo(to);
    scroll = listWindow(list);
  }

  // The mouse chooses the row it is on.
  function mouseTo(i) {
    if (i === at) return;
    byMouse = true;
    at = i;
  }

  // The mouse on the list's bar.
  function seek(top) {
    list.scrollTop = top * list.scrollHeight;
    scroll = listWindow(list);
  }

  const point = (event, to) => !ask && !binding && pointerMoved(event) && to();
</script>

<div class="controls">
  <div class="bindings">
    <Panel art="controls" kicker={rows?.length ? `${rows.length} actions` : ''} title="Controls" flush>
      {#if rows?.length}
        <FilterField {filter} count={shown.length} total={rows.length} inset={38} />
        <div class="window" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999}>
          <div class="list" class:gone={!shown.length} bind:this={list} onwheel={wheel}>
            {#each shown as r, i (i)}
              <button class="binding" class:selected={at === i} onmousemove={(event) => point(event, () => mouseTo(i))} onclick={() => choose(i)}>
                <span class="light"><span class="bar"></span></span>
                <span class="name"><Marked text={r.name} find={filter.text} /></span>
                <span class="bound">
                  {#if binding && at === i}
                    <span class="awaited"><i></i><i></i><i></i></span>
                  {:else if r.buttonName}
                    {#if ofMouse(r.buttonName)}<span class="of"><Art name="mouse" size={30} dim={r.fixed} /></span>{/if}
                    <span class="key" class:fixed={r.fixed}><KeyCap label={button(r.buttonName)} pad={ofPad(r.buttonName)} /></span>
                  {:else}
                    <span class="none">None</span>
                  {/if}
                  {#if r.fixed}<span class="kept"><Tag label="Fixed" /></span>{/if}
                </span>
              </button>
            {/each}
          </div>
          {#if scroll}<Scrollbar top={scroll.top} size={scroll.size} onseek={seek} />{/if}
          {#if !shown.length}<div class="middle"><Empty icon="search" title="No action is called that." note="Esc clears the filter." /></div>{/if}
        </div>
      {:else}
        <div class="middle">
          {#if rows}
            <Empty art="controls" title="No controls to list." />
          {:else}
            <Spinner label="Reading the controls..." />
          {/if}
        </div>
      {/if}
    </Panel>
  </div>

  {#if rows?.length}
    <div class="device">
      <Panel>
        <div class="middle">
          <div class="figure">
            {#if onPad}
              <Art name="gamepad" size={176} glow />
            {:else}
              <Art name="keyboard" size={150} glow />
              <span class="beside"><Art name="mouse" size={104} glow /></span>
            {/if}
          </div>
          <div class="rule"><Rule mark /></div>
          <div class="for">Bindings for</div>
          <div class="which">{onPad ? 'Gamepad' : 'Keyboard and mouse'}</div>

          <!-- What the page waits for, or last did, or how to bind. -->
          <div class="state">
            {#if binding}
              <div class="plate lit">
                <Spinner size={52} />
                <div class="prompt">Press a key or button for {binding.name}</div>
              </div>
            {:else if note}
              <div class="plate" class:bad={note === reserved}>
                <Art name={note === reserved ? 'warning' : 'info'} size={44} glow />
                <div class="said">{note}</div>
              </div>
            {:else}
              <p class="how">Choose an action. The next key or button you press is bound to it.</p>
            {/if}
          </div>
        </div>
      </Panel>
    </div>
  {/if}
</div>

<!-- The question before every binding is put back. -->
<Dialog
  open={ask}
  art="question"
  kicker="Controls"
  title="Reset the controls to their default values?"
  buttons={[{ label: 'Yes' }, { label: 'No' }]}
  bind:selected={askAt}
  onpick={(which) => answer(which === 0)}
/>

<style>
  /* Fills the box the tab gives a page: the bindings in a plate at the left, the device in a plate beside it.
     The plates' widths and the gap between them are the frame's (--uf); what is in them follows the UI scale
     (--u). */
  .controls {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .bindings {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .device {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 440);
    margin-left: calc(var(--uf) * 28);
  }

  .controls :global(.panel) {
    flex: 1;
  }

  /* What a plate says when it has nothing to list, or waits for the game: in its middle. */
  .middle {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    min-height: 0;
    text-align: center;
  }

  /* The bindings' window. The page scrolls it: to keep the chosen one in view, and by the wheel. */
  .window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  /* Nothing left of what was typed: the plate says so in its place. */
  .list.gone {
    display: none;
  }

  .list {
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  /* Bindings fade out at an end that has more beyond it. */
  .above .list {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .list {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .list {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  /* An action and what is bound to it. */
  .binding {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    height: calc(var(--u) * 50);
    margin: 0;
    padding: 0 var(--ls-s4) 0 var(--ls-s5);
    border: 0;
    box-sizing: border-box;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    /* A faint line under every row, which fades at both ends. */
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    cursor: pointer;
  }

  /* The light on the chosen binding, as on the chosen row of a list. */
  .light {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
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
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .selected .light {
    opacity: 1;
  }

  /* One line: a longer name ends in an ellipsis. The chosen one's steps a little to the right. */
  .name {
    position: relative;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    transition: transform var(--ls-t2) var(--ls-ease-out), color var(--ls-t2) ease;
  }

  .selected .name {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
    transform: translateX(calc(var(--u) * 5));
  }

  /* What is bound: every row's starts at the same place, so the keys stand in a column. */
  .bound {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
    width: calc(var(--u) * 300);
    margin-left: var(--ls-s5);
  }

  .key {
    display: flex;
    flex: 0 1 auto;
    min-width: 0;
  }

  /* A key's name longer than its room ends in an ellipsis. */
  .bound :global(.cap.key),
  .bound :global(.cap.bumper) {
    display: inline-block;
    max-width: 100%;
    overflow: hidden;
    line-height: calc(var(--u) * 27);
    text-align: center;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .bound :global(.cap.bumper) {
    line-height: calc(var(--u) * 23);
  }

  .of {
    flex: none;
    margin-right: calc(var(--u) * 8);
  }

  /* A binding the game keeps as it is. */
  .key.fixed {
    opacity: .55;
  }

  .none {
    font-size: var(--ls-text-small);
    letter-spacing: .04em;
    color: var(--ls-faint);
  }

  /* The mark of a binding the game keeps, at the row's end. */
  .kept {
    flex: none;
    margin-left: auto;
    padding-left: var(--ls-s3);
  }

  /* In the key's place while the game waits for the press: an empty key, lit, that breathes. */
  .awaited {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 56);
    height: calc(var(--u) * 30);
    border-radius: calc(var(--u) * 4);
    box-sizing: border-box;
    background: linear-gradient(180deg, rgba(var(--ls-ice-rgb), .34), rgba(var(--ls-ice-rgb), .12));
    box-shadow: var(--ls-ring);
    animation: ls-breathe 1.2s ease-in-out infinite;
  }

  .awaited i {
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin: 0 calc(var(--u) * 3);
    background: var(--ls-ink);
    transform: rotate(45deg);
  }

  /* The device the bindings are for: its picture, and its name under a rule. */
  .figure {
    display: flex;
    align-items: flex-end;
    justify-content: center;
    flex: none;
  }

  .beside {
    margin-left: calc(var(--u) * -6);
  }

  .rule {
    flex: none;
    width: calc(var(--u) * 220);
    margin: var(--ls-s4) 0 var(--ls-s2);
  }

  .for {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .which {
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
  }

  /* The room for what the page says: as tall whatever it says, so the picture above does not move. */
  .state {
    display: flex;
    align-items: flex-start;
    justify-content: center;
    flex: none;
    width: 100%;
    height: calc(var(--u) * 190);
    margin-top: var(--ls-s5);
  }

  .how {
    max-width: calc(var(--u) * 320);
    margin: 0;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  /* A small plate in a gold rim, for what the page waits for or last did. */
  .plate {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 340);
    max-width: 100%;
    min-height: calc(var(--u) * 132);
    max-height: 100%;
    padding: var(--ls-s4);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    box-sizing: border-box;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .07), rgba(255, 255, 255, 0) 50%) padding-box,
      linear-gradient(180deg, #1c1a17, #100e0c) padding-box,
      var(--ls-gold) border-box;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  /* Waiting for the press: lit in ice. */
  .plate.lit {
    background:
      radial-gradient(ellipse 80% 90% at 50% 0%, rgba(var(--ls-ice-rgb), .3), rgba(var(--ls-ice-rgb), 0)) padding-box,
      linear-gradient(180deg, #1b2028, #0d0f12) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-ring);
  }

  .prompt {
    margin-top: var(--ls-s3);
    overflow-wrap: break-word;
    max-width: 100%;
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
  }

  .said {
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-body);
    color: var(--ls-gold-ink);
  }

  .bad .said {
    color: var(--ls-loss);
  }
</style>
