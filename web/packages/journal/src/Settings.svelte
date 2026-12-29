<script>
  // The system tab's settings page (what a page gets and may export is in System.svelte): the game's settings
  // by category, as the game's own menu offers them, changed with the keyboard, the pad and the mouse.
  // The page asks its code with 'open' when it comes up and is answered { categories: [name] }.
  // 'list|<category>' opens a category and is answered { list: { category, rows } }, a row
  //   { text, kind, value, choices, disabled, default }
  // for each setting: kind 'slider' (value 0 to 1, moved a twentieth at a time as in the game's menu), 'steps'
  // (value is the place of one of `choices`) or 'check' (0 or 1). A row's place is the setting's name to the
  // code. 'set|<row>|<value>' changes one, and the game has it at once; { list } comes again when it could not
  // be done. 'reset' puts the open category back to the game's defaults, after a yes: { list } again.
  // Nothing is saved until the categories are left. If a category was opened, the game's menu then shows that
  // it saves, waits a second and has the game save; so does the page ('save', answered { saved }). Closing the
  // Journal from inside the page saves nothing, as in the game's menu.
  // The categories stand in a plate at the left, the open one's settings in a plate beside it.
  import { onMount } from 'svelte';
  import { keyLabel, listWindow, pageRows, pointerMoved, showRow, wheelList, recall, remember, placeOf } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Field from '@lodestar/ui/Field.svelte';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Choice from '@lodestar/ui/Choice.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';

  let { send, leave, hint, keys } = $props();

  // The key that asks for the defaults, as in the game's menu. The pad's is 'tertiary' (Y).
  const defaultsKey = 'KeyT';

  // The places a slider has, as in the game's menu: 0 to 20.
  const steps = 20;

  // How long the game's menu shows that it saves before it has the game save.
  const saveWait = 1000;

  // The painted icon for each of the game's categories, by its name. Another has the settings' own.
  const arts = { gameplay: 'gameplay', display: 'display', audio: 'audio' };
  const artOf = (name) => arts[String(name ?? '').trim().toLowerCase()] ?? 'settings';

  let categories = $state(null); // null until the plugin has answered
  let at = $state(0); // the selected category
  let view = $state('categories'); // 'categories' or 'options'
  let rows = $state(null); // the open category's settings; null while the game has yet to answer
  let rowAt = $state(0);
  let opened = false; // a category was opened: leaving saves
  let saving = $state(''); // 'wait' for the second before the game is asked, 'asked' once it is
  let ask = $state(false); // the question about the defaults is up
  let askAt = $state(0); // 0 is Yes
  let categoryList = $state();
  let list = $state();
  let scroll = $state(null); // { top, size }: the list's window as parts of the list; null when all of it shows
  let byMouse = false; // the mouse moved the selection: the list does not scroll on for it
  let timer;
  let afterSave = null; // continuation when leaving via a direct click on another System entry

  const row = $derived(view === 'options' ? rows?.[rowAt] : null);
  const within = (n, low, high) => Math.max(low, Math.min(high, n));

  onMount(() => {
    send('open');
    // The Journal closed, or the page was taken down: nothing is saved, as when the game's menu goes.
    return () => clearTimeout(timer);
  });

  // The category and the setting the page was left on are found again when it comes back, until the game
  // quits (memory.js): the page is made anew each time it is opened.
  export function update(message) {
    if (message.categories) {
      const first = !categories;
      categories = message.categories;
      at = first ? Math.max(0, placeOf('journal/settings', categories, (c) => c)) : within(at, 0, categories.length - 1);
    }
    if (message.list && view === 'options' && message.list.category === at) {
      const first = !rows;
      rows = message.list.rows;
      rowAt = first ? Math.max(0, placeOf(`journal/settings/${categories?.[at]}`, rows, (r) => r.text)) : within(rowAt, 0, rows.length - 1);
    }
    if (message.saved && saving) {
      saving = '';
      const next = afterSave;
      afterSave = null;
      if (next) next();
      else leave();
    }
  }

  $effect(() => {
    if (categories?.length) remember('journal/settings', { id: categories[at], at, top: 0 });
  });

  $effect(() => {
    if (view === 'options' && rows?.[rowAt]) remember(`journal/settings/${categories?.[at]}`, { id: rows[rowAt].text, at: rowAt, top: 0 });
  });

  function open(i) {
    if (ask || saving) return;
    at = i;
    view = 'options';
    rows = null;
    rowAt = 0;
    opened = true;
    send(`list|${i}`);
  }

  // A click on a category. With one open, a click on another leaves it and opens that one.
  function pick(i) {
    if (view === 'categories' || i !== at) open(i);
  }

  function change(i, value) {
    const r = rows?.[i];
    if (!r || r.disabled || ask || saving || value === r.value) return;
    r.value = value;
    send(`set|${i}|${value}`);
  }

  // Left and right on a row: a slider moves a place, a list of choices goes to the one before or after and
  // stops at its ends.
  function nudge(i, by) {
    const r = rows?.[i];
    if (r?.kind === 'slider') change(i, within(Math.round(r.value * steps) + by, 0, steps) / steps);
    else if (r?.kind === 'steps' && r.choices?.length) change(i, within(r.value + by, 0, r.choices.length - 1));
  }

  function toggle(i) {
    if (rows?.[i]?.kind === 'check') change(i, rows[i].value ? 0 : 1);
  }

  // The mouse chooses the row it is on.
  function mouseTo(i) {
    if (i === rowAt) return;
    byMouse = true;
    rowAt = i;
  }

  // The mouse on a row's control: the selection goes to the row, and the control does what it does.
  function press(i, what) {
    mouseTo(i);
    what(i);
  }

  function answer(yes) {
    ask = false;
    if (yes) send('reset');
  }

  // Leaving the categories. Nothing to save when no category was opened: the tab's list takes it from there.
  function out(next = null) {
    if (!opened) {
      if (next) next();
      return false;
    }
    afterSave = next;
    saving = 'wait';
    timer = setTimeout(() => {
      saving = 'asked';
      send('save');
    }, saveWait);
    return true;
  }

  export function locked() {
    return !!ask || !!saving;
  }

  // Called by System.svelte when clicking another System entry directly: saves pending edits first if needed.
  export function leaveThen(done) {
    if (locked()) return;
    out(done);
  }

  export function action(what, event) {
    const back = (what === 'cancel' || what === 'back') && !event.repeat;
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (saving) {
      // The game's menu takes nothing while it saves. Never stuck, though: once the game was asked, cancel
      // leaves without its answer.
      if (back && saving === 'asked') {
        saving = '';
        afterSave = null;
        return false;
      }
      return true;
    }
    if (ask) {
      if (what === 'left' || what === 'right') askAt = 1 - askAt;
      else if (what === 'accept' && !event.repeat) answer(askAt === 0);
      else if (back) answer(false);
      return true;
    }
    if (!categories) return false;
    if (view === 'options') {
      if (by && rows?.length) rowAt = (rowAt + by + rows.length) % rows.length;
      else if (what === 'left' || what === 'right') nudge(rowAt, what === 'left' ? -1 : 1);
      else if (what === 'accept' && !event.repeat) toggle(rowAt);
      else if (what === 'tertiary' && !event.repeat) askDefaults();
      else if (what === 'pageUp' || what === 'pageDown') key(event);
      else if (back) {
        view = 'categories';
        rows = null;
      }
      return true;
    }
    if (by && categories.length) at = (at + by + categories.length) % categories.length;
    else if (what === 'accept' && !event.repeat && categories.length) open(at);
    else if (back) return out();
    return true;
  }

  function askDefaults() {
    if (view !== 'options' || !rows?.length || ask || saving) return;
    ask = true;
    askAt = 0;
  }

  // PageUp and PageDown over the settings, and the defaults key. Every other key is left to the frame: the
  // Journal's own key closes it from here too.
  export function key(event) {
    if (view !== 'options' || ask || saving) return false;
    const page = rows?.length ? pageRows(list, event) : 0;
    if (page) {
      rowAt = within(rowAt + page, 0, rows.length - 1);
      return true;
    }
    if (event.code === defaultsKey && !event.repeat) {
      askDefaults();
      return true;
    }
    return false;
  }

  // Keeps the selected row inside the list's window, with the one before and the one after it while there
  // is room, so it stands clear of the ends where the rows fade.
  $effect(() => {
    if (view === 'options' && rows?.length) {
      if (!byMouse) {
        showRow(list, rowAt - 1);
        showRow(list, rowAt + 1);
      }
      showRow(list, rowAt);
      byMouse = false;
    }
    scroll = view === 'options' ? listWindow(list) : null;
  });

  // And the selected category inside its own, should a game have more of them than fit.
  $effect(() => {
    if (categories?.length) showRow(categoryList, at);
  });

  // The wheel moves the list's window, and the selection goes to the row that comes under the pointer.
  function wheel(event) {
    if (ask || saving) return;
    const to = wheelList(list, event);
    if (to >= 0 && to < (rows?.length ?? 0)) mouseTo(to);
    scroll = listWindow(list);
  }

  // The mouse on the list's bar.
  function seek(top) {
    list.scrollTop = top * list.scrollHeight;
    scroll = listWindow(list);
  }

  $effect(() => {
    const sides = `${keyLabel(keys.left?.[0])} ${keyLabel(keys.right?.[0])}`;
    hint(
      saving
        ? []
        : ask
          ? [
              { action: 'accept', text: 'Choose' },
              { action: 'cancel', text: 'No' },
            ]
          : view === 'options'
            ? [
                ...(row && !row.disabled ? [row.kind === 'check' ? { action: 'accept', text: 'Change' } : { caption: sides, text: 'Change' }] : []),
                ...(rows?.length ? [{ action: 'tertiary', key: defaultsKey, text: 'Defaults' }] : []),
                { caption: 'PgUp PgDn', text: 'Page' },
              ]
            : [{ action: 'accept', text: 'Select' }],
    );
  });

  const point = (event, to) => !ask && !saving && pointerMoved(event) && to();
</script>

<div class="settings">
  <div class="categories">
    <Panel art="settings" title="Settings" flush>
      {#if categories?.length}
        <div class="rows" bind:this={categoryList}>
          {#each categories as c, i (i)}
            <button
              class="category"
              class:selected={at === i && view === 'categories'}
              class:kept={at === i && view === 'options'}
              onmousemove={(event) => view === 'categories' && point(event, () => (at = i))}
              onclick={() => pick(i)}
            >
              <span class="light"><span class="bar"></span></span>
              <Row art={artOf(c)} artSize={48} label={c} selected={at === i && view === 'categories'} tone={at === i && view === 'options' ? 'ice' : ''} />
            </button>
          {/each}
        </div>
      {:else}
        <div class="middle">
          {#if categories}
            <Empty art="settings" title="No settings." />
          {:else}
            <Spinner label="Asking the game..." />
          {/if}
        </div>
      {/if}
    </Panel>
  </div>

  {#if view === 'options'}
    <div class="options">
      <Panel art={artOf(categories?.[at])} kicker="Settings" title={categories?.[at] ?? ''} flush>
        {#if rows?.length}
          <div class="window" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999}>
            <div class="list" bind:this={list} onwheel={wheel}>
              {#each rows as r, i (i)}
                <Field label={r.text} note={r.disabled ? 'Not available' : ''} selected={rowAt === i} disabled={r.disabled} onenter={() => !ask && !saving && mouseTo(i)}>
                  {#if r.kind === 'slider'}
                    <span class="amount" class:lit={rowAt === i}>{Math.round(r.value * 100)}%</span>
                    <Slider
                      value={r.value}
                      min={0}
                      max={1}
                      step={1 / steps}
                      ticks={4}
                      selected={rowAt === i}
                      disabled={r.disabled}
                      label={r.text}
                      onchange={(value) => press(i, () => change(i, value))}
                    />
                  {:else if r.kind === 'steps'}
                    <!-- A click on the chosen one's name goes to the next, as one on the way to it does. -->
                    <!-- svelte-ignore a11y_click_events_have_key_events -->
                    <span class="steps" role="presentation" onclick={(event) => !event.target.closest('button') && press(i, () => nudge(i, 1))}>
                      <Choice
                        options={r.choices.map((label, value) => ({ value, label }))}
                        value={r.value}
                        selected={rowAt === i}
                        disabled={r.disabled}
                        label={r.text}
                        onchange={(value) => press(i, () => change(i, value))}
                      />
                    </span>
                  {:else}
                    <Toggle checked={!!r.value} selected={rowAt === i} disabled={r.disabled || r.kind !== 'check'} label={r.text} onchange={() => press(i, toggle)} />
                  {/if}
                </Field>
              {/each}
            </div>
            {#if scroll}<Scrollbar top={scroll.top} size={scroll.size} onseek={seek} />{/if}
          </div>
        {:else}
          <div class="middle">
            {#if rows}
              <Empty art={artOf(categories?.[at])} title="No settings." />
            {:else}
              <Spinner label="Asking the game..." />
            {/if}
          </div>
        {/if}
      </Panel>
    </div>
  {:else if categories?.length}
    <div class="options">
      <Panel>
        <div class="middle">
          <Empty art={artOf(categories[at])} note="Open a category to change its settings. What you change is saved when you go back from here." />
        </div>
      </Panel>
    </div>
  {/if}
</div>

<!-- The question before the defaults, and what the page waits for. -->
<Dialog
  open={ask}
  art="question"
  kicker={categories?.[at] ?? ''}
  title="Reset settings to default values?"
  buttons={[{ label: 'Yes' }, { label: 'No' }]}
  bind:selected={askAt}
  onpick={(which) => answer(which === 0)}
/>
<Dialog open={!!saving} width={420}><div class="saving"><Spinner label="Saving..." /></div></Dialog>

<style>
  /* Fills the box the tab gives a page: the categories in a plate at the left, the open one in a plate beside
     it. The plates' widths and the gap between them are the frame's (--uf); what is in them follows the UI scale
     (--u). */
  .settings {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .categories {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 380);
  }

  .options {
    display: flex;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--uf) * 28);
  }

  .settings :global(.panel) {
    flex: 1;
  }

  /* What a plate says when it has nothing to list, or waits for the game: in its middle. */
  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  .rows {
    flex: 1;
    min-height: 0;
    overflow: hidden;
  }

  .category {
    position: relative;
    display: block;
    width: 100%;
    height: calc(var(--u) * 64);
    margin: 0;
    padding: 0;
    border: 0;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    color: inherit;
    background: none;
    cursor: pointer;
  }

  /* The light on the chosen category, as on the chosen row of a list. */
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

  /* The category whose settings the keys are in: its light is dimmer. */
  .kept .light {
    opacity: .4;
  }

  .category :global(.row) {
    position: relative;
  }

  /* The settings' window. The page scrolls it: to keep the chosen one in view, and by the wheel. */
  .window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .list {
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  /* Settings fade out at an end that has more beyond it. */
  .above .list {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .list {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .list {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  /* A setting is a little lower here than on its own, so the game's longest category nearly fits. A name
     longer than its room goes on to a second line. */
  .list :global(.field) {
    min-height: calc(var(--u) * 50);
    padding-top: calc(var(--u) * 6);
    padding-bottom: calc(var(--u) * 6);
  }

  .list :global(.field .label) {
    overflow-wrap: break-word;
    word-break: break-word;
  }

  /* A slider's value, before it. */
  .amount {
    flex: none;
    width: calc(var(--u) * 64);
    margin-right: calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    text-align: right;
    color: var(--ls-ink-2);
  }

  .amount.lit {
    color: var(--ls-ink);
  }

  .steps {
    display: flex;
    cursor: pointer;
  }

  /* A choice's name longer than its room stands clear of the ways to the ones beside it. */
  .steps :global(.middle) {
    padding: 0 calc(var(--u) * 8);
  }

  .saving {
    padding: var(--ls-s3) 0;
  }
</style>
