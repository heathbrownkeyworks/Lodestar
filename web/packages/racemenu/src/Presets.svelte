<script>
  // Presets: RaceMenu's .jslot files in Data\SKSE\Plugins\CharGen\Presets. The library at the left (a filter,
  // Newest or A to Z, the files); beside it what the chosen file holds, read without loading it, and Load.
  // The rest of the screen is the character's, who changes as a preset loads. "Save current look" names a new
  // file; a name already there is replaced only once the player says so. docs/contracts/racemenu.md, "menu:
  // presets", has the messages.
  //
  // The interface every mode has:
  //   game       { send(text), on(member, handler) -> off }: messages to the plugin, and 'update' members from it
  //   character  the page's Character (state.svelte.js)
  //   active     the mode is up and has the keys
  //   hints      bind it: the mode's lines for the hint bar
  //   export act(action, event) -> true when the mode took the action
  import { onMount, tick } from 'svelte';
  import { Filter, remember, recall } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Detail from './presets/Detail.svelte';
  import { when, byName, byNewest, BAD_LETTERS, cleanName } from './presets/library.js';

  let { game, character, active = false, hints = $bindable([]) } = $props();

  const ASK_DELAY = 120; // ms the choice must rest before the file is read
  const NOTICE_MS = 6000;
  const SORTS = [
    { id: 'newest', label: 'Newest' },
    { id: 'name', label: 'A to Z' },
  ];

  // ---- Questions over the page ----

  let dialog = $state(null); // 'save' | 'saving' | 'replace' | 'load' | 'delete'
  let choice = $state(0); // the chosen button of a question
  let pending = $state(null); // the row a 'load' or 'delete' question is about
  let named = $state('');
  let refused = $state('');
  let saving = $state(null); // { name, overwrite } while the plugin saves
  let deleting = $state(null); // { file, name } while the plugin deletes
  let field = $state();

  // ---- The library ----

  let files = $state(null); // [{ file, name, modified }], null until the plugin answers
  let sort = $state(recall('racemenu/presets/sort')?.sort ?? 'newest');
  let at = $state(0);
  let chosen = $state(''); // the chosen file's name, which the list's order and filter do not change
  let list = $state();

  const PRESET_FILTER_KEY = 'lodestar:racemenu:presetsFilter';
  function loadPresetFilter() {
    try {
      return typeof localStorage !== 'undefined' ? (localStorage.getItem(PRESET_FILTER_KEY) ?? '') : '';
    } catch {
      return '';
    }
  }
  function savePresetFilter(text) {
    try {
      if (typeof localStorage !== 'undefined') localStorage.setItem(PRESET_FILTER_KEY, text ?? '');
    } catch {
      // Ignore storage errors.
    }
  }

  const filter = new Filter({ armed: () => active && !dialog, remember: true, text: loadPresetFilter(), onchange: () => savePresetFilter(filter.text) });

  const sorted = $derived(files ? [...files].sort(sort === 'name' ? byName : byNewest) : []);
  const rows = $derived(filter.text.trim() ? sorted.filter((row) => filter.test(row.folder ? `${row.folder} ${row.name}` : row.name)) : sorted);
  const item = $derived(rows[at] && rows[at].file === chosen ? rows[at] : rows.find((row) => row.file === chosen));

  // The chosen file stays chosen as the list is sorted, narrowed or sent again; one that has gone gives way
  // to the first.
  $effect(() => {
    const list = rows;
    const file = chosen;
    const found = list.findIndex((row) => row.file === file);
    if (found >= 0) {
      if (found !== at) at = found;
    } else if (list.length) {
      at = 0;
      chosen = list[0].file;
    } else if (file) chosen = '';
  });

  function setSort(id) {
    if (id === sort) return;
    sort = id;
    remember('racemenu/presets/sort', { sort });
  }

  // ---- What each file holds, asked for once the choice rests, and kept ----

  let details = $state({}); // file -> { modified, detail }
  const asked = new Map(); // file -> modified, asked and not yet answered
  let askTimer;

  const detailOf = (row) => (row && details[row.file]?.modified === row.modified ? details[row.file].detail : null);

  $effect(() => {
    const row = item;
    clearTimeout(askTimer);
    if (!row || detailOf(row) || asked.get(row.file) === row.modified) return;
    askTimer = setTimeout(() => {
      asked.set(row.file, row.modified);
      game.send(`preset|${row.file}`);
    }, ASK_DELAY);
  });

  function takeDetail(value) {
    if (!value?.file) return;
    const row = files?.find((one) => one.file === value.file);
    const modified = asked.get(value.file) ?? row?.modified;
    asked.delete(value.file);
    details = { ...details, [value.file]: { modified, detail: value } };
  }

  // ---- What the plugin says ----

  let loading = $state(null); // { file, name } while a load is under way
  let loadedFile = $state(''); // the file loaded last, marked in the list
  let notice = $state(null); // { tone: 'gain' | 'loss', text, id }
  let noticeTimer;
  let selectSaved = ''; // the file just saved: chosen once the list comes again

  function say(tone, text) {
    clearTimeout(noticeTimer);
    notice = { tone, text, id: Date.now() };
    noticeTimer = setTimeout(() => (notice = null), NOTICE_MS);
  }

  function takeList(value) {
    files = (value?.items ?? []).filter((one) => one?.file).map((one) => ({ file: one.file, name: one.name || one.file.replace(/\.jslot$/i, ''), folder: one.folder ?? '', modified: one.modified ?? 0 }));
    if (selectSaved && files.some((one) => one.file === selectSaved)) {
      if (filter.text.trim() && !filter.test(files.find((one) => one.file === selectSaved).name)) filter.clear();
      chosen = selectSaved;
    }
    selectSaved = '';
  }

  function takeLoaded(value) {
    const name = nameOf(value?.file ?? loading?.file);
    loading = null;
    if (value?.ok) {
      loadedFile = value.file;
      baseline = character?.past?.length ?? 0;
      say('gain', `Loaded “${name}”.`);
    } else say('loss', `“${name}” did not load${value?.why ? `: ${value.why}` : '.'}`);
  }

  function takeSaved(value) {
    if (!saving) return;
    const { name, overwrite } = saving;
    if (value?.ok) {
      saving = null;
      dialog = null;
      field?.blur();
      selectSaved = value.file ?? `${name}.jslot`;
      if (value.file) {
        const { [value.file]: _, ...rest } = details;
        details = rest;
      }
      say('gain', overwrite ? `Replaced “${name}”.` : `Saved the look as “${name}”.`);
      if (files?.some((one) => one.file === selectSaved)) chosen = selectSaved;
    } else if (value?.why === 'exists' && !overwrite) {
      saving = null;
      choice = 1;
      dialog = 'replace';
      field?.blur();
    } else {
      saving = null;
      if (dialog !== 'save') openSave(name);
      refused = value?.why ? `The game could not save it: ${value.why}` : 'The game could not save it.';
      tick().then(() => field?.focus());
    }
  }

  function takeDeleted(value) {
    const name = nameOf(value?.file ?? deleting?.file);
    deleting = null;
    if (value?.ok) {
      if (value.file) {
        const { [value.file]: _, ...rest } = details;
        details = rest;
        asked.delete(value.file);
        if (loadedFile === value.file) loadedFile = '';
      }
      say('gain', `Deleted “${name}”.`);
    } else say('loss', `Could not delete “${name}”${value?.why ? `: ${value.why}` : '.'}`);
  }

  const nameOf = (file) => files?.find((one) => one.file === file)?.name ?? String(file ?? '').replace(/\.jslot$/i, '');

  onMount(() => {
    const offs = [game.on('presets', takeList), game.on('preset', takeDetail), game.on('loaded', takeLoaded), game.on('saved', takeSaved), game.on('deleted', takeDeleted)];
    game.send('presets');
    return () => {
      offs.forEach((off) => off());
      clearTimeout(askTimer);
      clearTimeout(noticeTimer);
    };
  });

  // ---- Loading ----

  // The page's changes since it opened or since the last load: what a load would lose. The page's history
  // still holds the gestures from before a load (character.past), which the load has already replaced.
  let baseline = $state(0);
  const made = $derived(character?.past?.length ?? 0);
  const changes = $derived(Math.max(0, made - baseline));
  $effect(() => {
    if (made < baseline) baseline = made;
  });

  function askLoad(row = item) {
    if (!row || loading) return;
    if (changes) {
      pending = row;
      choice = 0;
      dialog = 'load';
    } else load(row);
  }

  function load(row) {
    dialog = null;
    pending = null;
    loading = { file: row.file, name: row.name };
    game.send(`load|${row.file}`);
  }

  // ---- Deleting ----

  function askDelete(row = item) {
    if (!row || loading || deleting) return;
    pending = row;
    choice = 1;
    dialog = 'delete';
  }

  function confirmDelete(row) {
    dialog = null;
    pending = null;
    deleting = { file: row.file, name: row.name };
    game.send(`delete|${row.file}`);
  }

  // ---- Saving ----

  function openSave(name = character?.model?.name ?? '') {
    named = name;
    if (dialog !== 'save') refused = '';
    choice = 0;
    dialog = 'save';
    tick().then(() => {
      field?.focus();
      field?.select();
    });
  }

  function submitSave() {
    if (saving) return;
    const name = cleanName(named);
    if (!name) return void (refused = 'A name is needed: type one.');
    if (BAD_LETTERS.test(name)) return void (refused = 'A file name cannot hold \\ / : * ? " < > |');
    refused = '';
    named = name;
    saving = { name, overwrite: false };
    game.send(`save|0|${name}`);
  }

  function replace(yes) {
    if (!yes) {
      // Back to the name, to choose another.
      openSave(named);
      return;
    }
    saving = { name: named, overwrite: true };
    dialog = 'saving';
    field?.blur();
    game.send(`save|1|${named}`);
  }

  function closeDialog() {
    if (saving && dialog === 'save') saving = null;
    dialog = null;
    pending = null;
    field?.blur();
  }

  // ---- Keys and the pad ----

  export function act(action, event = {}) {
    if (dialog) return actInDialog(action, event);
    if (action === 'up' || action === 'down' || action === 'pageUp' || action === 'pageDown') return list?.act(action, event) ?? false;
    if (action === 'left' || action === 'right') {
      if (!event.repeat) setSort(action === 'left' ? SORTS[0].id : SORTS[1].id);
      return true;
    }
    if (event.repeat) return action === 'accept' || action === 'secondary';
    if (action === 'accept') {
      askLoad();
      return true;
    }
    if (action === 'secondary') {
      openSave();
      return true;
    }
    if ((action === 'tertiary' || event?.code === 'Delete') && item) {
      askDelete(item);
      return true;
    }
    return false;
  }

  function actInDialog(action, event) {
    if (event.repeat) return true;
    if (action === 'back' || action === 'cancel') {
      if (dialog === 'replace') replace(false);
      else {
        saving = null;
        closeDialog();
      }
      return true;
    }
    if (dialog === 'save') {
      if (action === 'accept') submitSave();
      return true;
    }
    if (action === 'left' || action === 'right') {
      choice = action === 'left' ? 0 : 1;
      return true;
    }
    if (action === 'accept') {
      if (dialog === 'replace') replace(choice === 0);
      else if (dialog === 'load') choice === 0 && pending ? load(pending) : closeDialog();
      else if (dialog === 'delete') choice === 0 && pending ? confirmDelete(pending) : closeDialog();
      return true;
    }
    return true;
  }

  $effect(() => {
    let lines;
    if (filter.typing) lines = filter.hints();
    else if (dialog === 'save') lines = [{ keys: ['Enter'], action: 'accept', label: saving ? 'Saving' : 'Save', onpick: submitSave }, { action: 'back', keys: ['Esc'], label: 'Back', onpick: closeDialog }];
    else if (dialog === 'replace' || dialog === 'load' || dialog === 'delete') {
      lines = [
        { action: ['left', 'right'], label: 'Choose' },
        { action: 'accept', label: choice === 0 ? (dialog === 'replace' ? 'Replace it' : dialog === 'delete' ? 'Delete it' : 'Load it') : 'Back', onpick: () => actInDialog('accept', {}) },
        { action: 'back', keys: ['Esc'], label: 'Back', onpick: () => (dialog === 'replace' ? replace(false) : closeDialog()) },
      ];
    } else if (dialog === 'saving') lines = [];
    else {
      lines = [];
      if (rows.length) lines.push({ action: ['up', 'down'], label: 'Preset' }, { action: 'accept', label: 'Load', onpick: () => askLoad() });
      lines.push({ action: 'secondary', keys: ['R'], pad: ['X'], label: 'Save current look', onpick: () => openSave() });
      if (rows.length) lines.push({ action: 'tertiary', keys: ['Del'], pad: ['Y'], label: 'Delete', onpick: () => askDelete() });
      if (files?.length) lines.push({ action: ['left', 'right'], label: 'Sort', onpick: () => setSort(sort === 'newest' ? 'name' : 'newest') });
      if (filter.active) lines.push(filter.clearHint());
    }
    hints = lines;
  });

  const count = $derived(files?.length ?? 0);
</script>

<div class="presets">
  <div class="library" data-plate>
    <Panel title="Presets" kicker="RaceMenu's library" flush>
      {#snippet aside()}<span class="tally">{count === 1 ? '1 file' : `${count} files`}</span>{/snippet}
      <div class="body">
        <div class="tools">
          <div class="find"><FilterField {filter} count={rows.length} total={count} label="Filter presets" inset={38} /></div>
          <div class="sort" role="radiogroup" aria-label="Sort">
            {#each SORTS as one}
              <button class="order" class:on={sort === one.id} role="radio" aria-checked={sort === one.id} tabindex="-1" onclick={() => setSort(one.id)}>{one.label}</button>
            {/each}
          </div>
        </div>
        <div class="rows">
          {#if files === null}
            <div class="wait"><Spinner label="Reading the presets folder" size={64} /></div>
          {:else}
            <List bind:this={list} items={rows} bind:selected={at} rowHeight={72} label="Presets" key={(row) => row.file} place="racemenu/presets" onselect={(row) => (chosen = row.file)}>
              {#snippet row(row, { selected })}
                {@const known = detailOf(row)}
                {@const lost = known?.mods?.filter((mod) => !mod.loaded).length ?? 0}
                <Row label={row.name} find={filter.text} sub={[row.folder, when(row.modified)].filter(Boolean).join(' · ')} {selected} mark={row.file === loadedFile ? 'check' : ''} tone={row.file === loadedFile ? 'ice' : ''}>
                  {#snippet trail()}
                    {#if lost}<span class="lost" title="Plugins it needs are not loaded"><Icon name="warning" size={18} /></span>{/if}
                    {#if selected}
                      <button class="take" tabindex="-1" disabled={!!loading} onclick={(event) => (event.stopPropagation(), askLoad(row))}>{loading?.file === row.file ? 'Loading' : 'Load'}</button>
                    {/if}
                  {/snippet}
                </Row>
              {/snippet}
              {#snippet empty()}
                {#if filter.text.trim()}
                  <Empty icon="search" title="Nothing matches" note="No preset's name holds what was typed." />
                {:else}
                  <Empty art="save" title="No presets yet" note="RaceMenu keeps presets in Data\SKSE\Plugins\CharGen\Presets. Save the current look and it is listed here.">
                    <Button label="Save current look" icon="save" onpick={() => openSave()} />
                  </Empty>
                {/if}
              {/snippet}
            </List>
          {/if}
        </div>
        {#if notice || count}
        <div class="foot">
          {#if notice}
            {#key notice.id}
              <div class="notice {notice.tone}" role="status"><Icon name={notice.tone === 'gain' ? 'check' : 'warning'} size={18} /><span>{notice.text}</span></div>
            {/key}
          {/if}
          {#if count}
            <div class="save"><Button label="Save current look" icon="save" kind="ghost" onpick={() => openSave()} /></div>
          {/if}
        </div>
        {/if}
      </div>
    </Panel>
  </div>

  {#if item}
    <div class="card" data-plate>
      <Panel flush>
        {#key item.file}
          <div class="swap">
            <Detail {item} detail={detailOf(item)} model={character?.model} {changes} busy={!!loading || !!deleting} onload={() => askLoad(item)} ondelete={() => askDelete(item)} />
          </div>
        {/key}
      </Panel>
    </div>
  {/if}
</div>

<Dialog open={dialog === 'save' || dialog === 'saving'} art="save" kicker="Presets" title="Save the current look" buttons={[{ label: saving ? 'Saving' : 'Save' }, { label: 'Back', kind: 'ghost' }]} selected={0} onpick={(to) => (to === 0 ? submitSave() : closeDialog())} width={720}>
  <input class="entry" aria-label="Preset name" bind:this={field} bind:value={named} maxlength="80" spellcheck="false" readonly={!!saving} oninput={() => (refused = '')} onblur={() => dialog === 'save' && field?.focus()} />
  {#if refused}
    <p class="said refused">{refused}</p>
  {:else}
    <p class="said">Saved as <span class="file">{cleanName(named) || '…'}.jslot</span> in CharGen\Presets</p>
  {/if}
</Dialog>

<Dialog open={dialog === 'replace'} art="warning" kicker="Presets" title="Replace “{named}”?" buttons={[{ label: 'Replace it', kind: 'danger' }, { label: 'Back', kind: 'ghost' }]} bind:selected={choice} onpick={(to) => replace(to === 0)} width={640}>
  <p class="said">A preset of that name is already in the folder. Replacing it cannot be undone.</p>
</Dialog>

<Dialog open={dialog === 'load'} art="load" kicker="Presets" title="Load “{pending?.name ?? ''}”?" buttons={[{ label: 'Load it' }, { label: 'Back', kind: 'ghost' }]} bind:selected={choice} onpick={(to) => (to === 0 && pending ? load(pending) : closeDialog())} width={640}>
  <p class="said">Loading replaces the current look. The {changes === 1 ? 'change' : `${changes} changes`} made on this page will be lost.</p>
</Dialog>

<Dialog open={dialog === 'delete'} art="warning" kicker="Presets" title="Delete “{pending?.name ?? ''}”?" buttons={[{ label: 'Delete it', kind: 'danger' }, { label: 'Back', kind: 'ghost' }]} bind:selected={choice} onpick={(to) => (to === 0 && pending ? confirmDelete(pending) : closeDialog())} width={640}>
  <p class="said">This permanently removes <span class="file">{pending?.file ?? ''}</span> from CharGen\Presets and cannot be undone.</p>
</Dialog>

<style>
  /* Two plates at the left of the mode's box; the right of the screen stays the character's. Where the plates
     stand and how wide they are is the frame's (--uf); what is in them is in --u. */
  .presets {
    display: flex;
    gap: calc(var(--uf) * 18);
    height: 100%;
    pointer-events: none;
  }

  .library,
  .card {
    display: flex;
    flex-direction: column;
    min-height: 0;
    pointer-events: auto;
  }

  .library {
    flex: none;
    width: calc(var(--uf) * 560);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .card {
    flex: none;
    width: calc(var(--uf) * 470);
    animation: ls-edge-in var(--ls-t3) var(--ls-ease-out) both;
  }

  .library > :global(.panel),
  .card > :global(.panel) {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .library :global(.panel > .body),
  .card :global(.panel > .body) {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .swap {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .body {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .tally {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    font-variant-numeric: tabular-nums;
  }

  .tools {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    padding: var(--ls-s2) var(--ls-s4) 0;
  }

  .find {
    flex: 1;
    min-width: 0;
  }

  /* Newest or A to Z: two words in a groove, the chosen one lit. */
  .sort {
    display: flex;
    flex: none;
    gap: calc(var(--u) * 2);
    padding: calc(var(--u) * 3);
    border: 1px solid var(--ls-hairline);
    border-radius: calc(var(--u) * 18);
  }

  .order {
    height: calc(var(--u) * 30);
    margin: 0;
    padding: 0 calc(var(--u) * 12);
    font: inherit;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
    background: none;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 15);
    cursor: pointer;
    transition: color var(--ls-t1) ease, background-color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .order:hover {
    color: var(--ls-ink);
  }

  .order.on {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .12);
    border-color: rgba(var(--ls-ice-rgb), .35);
  }

  .rows {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
    margin-top: var(--ls-s2);
  }

  .wait {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  .lost {
    display: flex;
    margin-left: calc(var(--u) * 10);
    color: var(--ls-loss);
  }

  /* The mouse's way to load the chosen row. */
  .take {
    height: calc(var(--u) * 30);
    margin: 0 0 0 calc(var(--u) * 12);
    padding: 0 calc(var(--u) * 14);
    font: inherit;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    background: rgba(var(--ls-ice-rgb), .08);
    border: 1px solid rgba(var(--ls-ice-rgb), .4);
    border-radius: var(--ls-radius);
    cursor: pointer;
    animation: ls-fade var(--ls-t2) ease both;
    transition: color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .take:hover:not(:disabled) {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .2);
  }

  .take:disabled {
    opacity: .5;
    cursor: default;
  }

  .foot {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: calc(var(--u) * 12);
    padding: calc(var(--u) * 12) var(--ls-s4) calc(var(--u) * 18);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .08) 20%, rgba(255, 255, 255, .08) 80%, rgba(255, 255, 255, 0)) left top / 100% 1px no-repeat;
  }

  /* What just happened: a line that rises in and leaves after a few seconds. */
  .notice {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    max-width: 100%;
    box-sizing: border-box;
    padding: calc(var(--u) * 7) calc(var(--u) * 14);
    font-size: var(--ls-text-small);
    border-radius: var(--ls-radius);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .notice span {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .notice :global(svg) {
    flex: none;
  }

  .notice.gain {
    color: var(--ls-gain);
    background: rgba(255, 255, 255, .04);
    border: 1px solid var(--ls-hairline);
  }

  .notice.loss {
    color: var(--ls-loss);
    background: rgba(var(--ls-loss-rgb), .1);
    border: 1px solid rgba(var(--ls-loss-rgb), .4);
  }

  .entry {
    display: block;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 10) 0;
    border: 0;
    outline: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-heading);
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .9) 20%, rgba(var(--ls-ice-rgb), .9) 80%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .05));
  }

  .entry:disabled {
    opacity: .6;
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .32);
  }

  .said {
    margin: var(--ls-s3) 0 0;
    text-align: center;
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading);
    color: var(--ls-mute);
  }

  .said .file {
    color: var(--ls-ink-2);
    word-break: break-all;
  }

  .refused {
    color: var(--ls-loss);
  }
</style>
