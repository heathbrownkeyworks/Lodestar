<script>
  // Bringing a sculpted head in from a .nif, in two steps (docs/contracts/racemenu.md, menu: sculpt):
  //   files   the .nif files under Data\SKSE\Plugins\CharGen (importFiles): choosing one reads it (import|path)
  //   match   each sculptable mesh of the head is paired with a shape of the file, or left as it is
  //           (importMatch|...). A shape fits a mesh only with as many vertices, as skee pairs them.
  // The page holds what the plugin answered; this draws it and has the keys while it is up.
  //   open       it is up
  //   step       'files' or 'match'
  //   files      [{ path, name }], or null while they are asked for
  //   reading    { path, shapes, meshes: [{ index, match }] }, or null while the file is read
  //   meshes     the editor's meshes, for their names
  //   onread     (path): read this file
  //   onmatch    (picks): one shape index (or -1) for each of reading.meshes, in its order
  //   onback     go back to the files (the read file is let go)
  //   onclose    the import is given up
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Glyph from './Glyph.svelte';
  import { MARKS, count } from './glyphs.js';
  import { when } from '../presets/library.js';

  let { open = false, step = 'files', files = null, browse = null, reading = null, meshes = [], onbrowse, onread, onmatch, onback, onclose } = $props();

  // ---- The files ----

  let fileAt = $state(0);
  let fileList = $state();
  let query = $state('');
  let sortBy = $state('modified'); // 'name' | 'modified'
  let sortDir = $state('desc'); // 'asc' | 'desc'
  let folderDraft = $state('');
  let folderFocused = $state(false);
  let searchEl = $state();

  const currentFolder = $derived(browse?.folder ?? '');
  const defaultFolder = $derived(browse?.defaultFolder ?? 'Data\\SKSE\\Plugins\\CharGen');
  const parentFolder = $derived(browse?.parent ?? '');
  const browseError = $derived(browse?.error ?? '');
  const isDefaultFolder = $derived(
    !!currentFolder && !!defaultFolder && currentFolder.toLowerCase() === defaultFolder.toLowerCase(),
  );

  $effect(() => {
    if (!folderFocused) folderDraft = currentFolder;
  });
  $effect(() => {
    if (!open) {
      query = '';
      folderFocused = false;
    }
  });

  const rows = $derived.by(() => {
    const q = query.trim().toLowerCase();
    const dirs = (browse?.dirs ?? [])
      .filter((d) => !q || String(d.name ?? '').toLowerCase().includes(q))
      .map((d) => ({ ...d, isDir: true, modified: 0 }));
    const rawFiles = Array.isArray(files) ? files : [];
    const filtered = rawFiles
      .filter((f) => !q || String(f.name ?? '').toLowerCase().includes(q))
      .map((f) => ({ ...f, isDir: false, modified: Number(f.modified) || 0 }));
    filtered.sort((a, b) => {
      const mul = sortDir === 'asc' ? 1 : -1;
      if (sortBy === 'modified') {
        const diff = a.modified - b.modified;
        if (diff !== 0) return diff * mul;
      }
      return String(a.name ?? '').toLowerCase().localeCompare(String(b.name ?? '').toLowerCase()) * mul;
    });
    return [...dirs, ...filtered];
  });

  $effect(() => {
    if (fileAt >= rows.length) fileAt = Math.max(0, rows.length - 1);
  });

  function toggleSort(col) {
    if (sortBy === col) sortDir = sortDir === 'asc' ? 'desc' : 'asc';
    else {
      sortBy = col;
      sortDir = col === 'name' ? 'asc' : 'desc';
    }
    fileAt = 0;
  }

  function openEntry(entry) {
    if (!entry) return;
    if (entry.isDir) {
      fileAt = 0;
      query = '';
      onbrowse?.(entry.path);
    } else {
      onread?.(entry.path);
    }
  }

  function submitFolder() {
    const next = folderDraft.trim();
    if (next) {
      fileAt = 0;
      onbrowse?.(next);
    } else {
      folderDraft = currentFolder;
    }
  }

  const folderOf = (path) => path.split('\\').slice(0, -1).join('\\');
  const formatDate = (epoch) => (epoch > 0 ? when(epoch) : '—');

  // ---- The pairs ----

  let picks = $state([]);
  let pairAt = $state(0); // a mesh's row, or the meshes' count for the buttons
  let button = $state(0);

  const meshOf = (index) => meshes.find((mesh) => mesh.index === index);
  const shapeOf = (index) => reading?.shapes?.find((shape) => shape.index === index);
  // What each mesh can take: leave it, or a shape with as many vertices.
  const choices = $derived(
    (reading?.meshes ?? []).map((pair) => {
      const mesh = meshOf(pair.index);
      const fits = (reading?.shapes ?? []).filter((shape) => !mesh || shape.vertices === mesh.vertices);
      return [-1, ...fits.map((shape) => shape.index)];
    }),
  );

  // A new file read: its pairs start as skee would make them.
  let readPath = '';
  $effect(() => {
    if (!reading || reading.path === readPath) return;
    readPath = reading.path;
    picks = reading.meshes.map((pair, at) => (choices[at]?.includes(pair.match) ? pair.match : -1));
    pairAt = reading.meshes.length;
    button = 0;
  });
  $effect(() => {
    if (!open || step === 'files') readPath = '';
  });

  const paired = $derived(picks.filter((pick) => pick >= 0).length);
  const readError = $derived(reading?.ok === false || reading?.error ? (reading.error || 'RaceMenu could not read this .nif file.') : '');
  // Some mesh has a shape that fits it.
  const fits = $derived(!readError && choices.some((list) => list.length > 1));

  function turn(at, by) {
    const list = choices[at] ?? [-1];
    const now = list.indexOf(picks[at]);
    picks[at] = list[(now + by + list.length) % list.length];
  }

  // ---- Buttons and keys ----

  const buttons = $derived(
    step === 'files'
      ? [{ label: 'Cancel', kind: 'ghost' }]
      : [
          ...(fits ? [{ label: paired ? `Import ${paired} ${paired === 1 ? 'mesh' : 'meshes'}` : 'Import nothing', icon: 'check', kind: paired ? 'action' : 'ghost', does: 'import' }] : []),
          { label: 'Other file', kind: fits ? 'ghost' : 'action', does: 'back' },
          { label: 'Cancel', kind: 'ghost', does: 'close' },
        ],
  );

  function press(at) {
    const does = buttons[at]?.does ?? 'close';
    if (does === 'import') {
      if (reading && paired) onmatch?.(picks.slice());
    } else if (does === 'back') onback?.();
    else onclose?.();
  }

  // The keys and the pad while it is up: true when taken.
  export function act(action, event = {}) {
    if (action === 'back') {
      onclose?.();
      return true;
    }
    if (step === 'files') {
      if (action === 'up' || action === 'down') return fileList?.act(action, event) ?? true;
      if (action === 'accept' && !event.repeat && rows[fileAt]) openEntry(rows[fileAt]);
      return true;
    }
    if (!reading) return true;
    const last = reading.meshes.length;
    if (action === 'up') pairAt = Math.max(0, pairAt - 1);
    else if (action === 'down') pairAt = Math.min(last, pairAt + 1);
    else if (action === 'left' || action === 'right') {
      if (pairAt < last) turn(pairAt, action === 'left' ? -1 : 1);
      else button = (button + (action === 'left' ? -1 : 1) + buttons.length) % buttons.length;
    } else if (action === 'accept' && !event.repeat) {
      if (pairAt < last) pairAt += 1;
      else press(button);
    }
    return true;
  }

  // What the hint bar says meanwhile.
  export function hints() {
    if (step === 'files') return [{ action: ['up', 'down'], label: 'File' }, { action: 'accept', label: 'Read it' }, { action: 'back', keys: ['Esc'], label: 'Cancel', onpick: onclose }];
    const onRow = reading && pairAt < reading.meshes.length;
    return [
      { action: ['up', 'down'], label: 'Mesh' },
      { action: ['left', 'right'], label: onRow ? 'Shape' : 'Choose' },
      ...(onRow ? [] : [{ action: 'accept', label: 'Press' }]),
      { action: 'back', keys: ['Esc'], label: 'Cancel', onpick: onclose },
    ];
  }
</script>

<Dialog
  {open}
  art="load"
  kicker={step === 'files' ? 'Sculpt' : (reading?.path.split('\\').pop() ?? 'Reading the file')}
  title={step === 'files' ? 'Import a head' : 'Pair the meshes'}
  {buttons}
  selected={step === 'files' ? 0 : reading && pairAt === reading.meshes.length ? button : -1}
  onpick={press}
  width={760}
>
  {#if step === 'files'}
    <p class="lead">Select a sculpted .nif head mesh, browse folders, or reset to the CharGen folder.</p>
    <div class="toolbar">
      <div class="folder-bar">
        <span class="bar-label">FOLDER</span>
        <input
          type="text"
          class="path-input"
          aria-label="Import folder"
          value={folderDraft}
          spellcheck="false"
          autocomplete="off"
          onfocus={() => (folderFocused = true)}
          oninput={(e) => (folderDraft = e.currentTarget.value)}
          onblur={() => {
            folderFocused = false;
            folderDraft = currentFolder;
          }}
          onkeydown={(e) => {
            e.stopPropagation();
            if (e.key === 'Enter') {
              e.preventDefault();
              submitFolder();
              e.currentTarget.blur();
            } else if (e.key === 'Escape') {
              e.preventDefault();
              folderDraft = currentFolder;
              e.currentTarget.blur();
            }
          }}
        />
        <button type="button" class="bar-btn" disabled={!parentFolder} onclick={() => onbrowse?.(parentFolder)}>Up</button>
        <button type="button" class="bar-btn" disabled={isDefaultFolder} onclick={() => onbrowse?.(defaultFolder)}>Reset to Default</button>
      </div>
      <div class="search-row">
        <input
          bind:this={searchEl}
          type="text"
          class="search-input"
          aria-label="Search .nif files"
          placeholder="Search .nif files..."
          value={query}
          spellcheck="false"
          autocomplete="off"
          oninput={(e) => {
            query = e.currentTarget.value;
            fileAt = 0;
          }}
          onkeydown={(e) => {
            e.stopPropagation();
            if (e.key === 'Escape') {
              e.preventDefault();
              if (query) query = '';
              else e.currentTarget.blur();
            }
          }}
        />
      </div>
    </div>
    <div class="col-heads">
      <button type="button" class="col-btn name-col" class:active={sortBy === 'name'} onclick={() => toggleSort('name')}>
        NAME {#if sortBy === 'name'}<span class="dir">{sortDir === 'asc' ? '▲' : '▼'}</span>{/if}
      </button>
      <button type="button" class="col-btn date-col" class:active={sortBy === 'modified'} onclick={() => toggleSort('modified')}>
        DATE MODIFIED {#if sortBy === 'modified'}<span class="dir">{sortDir === 'asc' ? '▲' : '▼'}</span>{/if}
      </button>
    </div>
    <div class="files">
      {#if !files}
        <div class="wait"><Spinner label="Finding the heads" size={60} /></div>
      {:else}
        <List bind:this={fileList} bind:selected={fileAt} items={rows} rowHeight={58} label="Heads to import" onpick={openEntry}>
          {#snippet row(entry, { selected })}
            <div class="file" class:selected class:dir={entry.isDir}>
              <span class="mark"><Glyph paths={entry.isDir ? ['M3 7H9L11 9H21V19H3Z'] : MARKS.file} size={22} /></span>
              <span class="names">
                <span class="name">{entry.name}</span>
                {#if !entry.isDir}<span class="folder">{folderOf(entry.path)}</span>{/if}
              </span>
              <span class="date">{entry.isDir ? 'Folder' : formatDate(entry.modified)}</span>
            </div>
          {/snippet}
          {#snippet empty()}
            <Empty
              icon="info"
              title={browseError || (query.trim() ? 'No matching .nif files' : 'No heads in this folder')}
              note={query.trim() ? 'Clear the search box or browse another folder.' : 'Export a head first, or choose a folder containing .nif files.'}
            />
          {/snippet}
        </List>
      {/if}
    </div>
  {:else if !reading}
    <div class="wait short"><Spinner label="Reading the file" size={60} /></div>
  {:else}
    <p class="lead">Each mesh takes the sculpt of the shape it is paired with. A shape fits a mesh with as many vertices.</p>
    {#if reading.meshes.length}
      <div class="pairs" style:height="calc(var(--u) * {Math.min(reading.meshes.length, 6) * 62})">
        <List bind:selected={pairAt} items={reading.meshes} rowHeight={62} label="Meshes and shapes">
          {#snippet row(pair, { index: at })}
            {@const mesh = meshOf(pair.index)}
            {@const shape = shapeOf(picks[at])}
            {@const options = choices[at] ?? [-1]}
            <div class="pair">
              <span class="mesh">
                <span class="name">{mesh?.name ?? `Mesh ${pair.index + 1}`}</span>
                <span class="folder">{count(mesh?.vertices ?? 0)} vertices</span>
              </span>
              <span class="arrow"><Glyph paths={['M4 12H19', 'M14 7L19 12L14 17']} size={18} /></span>
              <span class="chooser" class:leave={!shape} class:alone={options.length < 2} class:selected={pairAt === at}>
                <button class="step" tabindex="-1" title="Before" disabled={options.length < 2} onclick={(event) => (event.stopPropagation(), turn(at, -1))}><Glyph paths={['M14.5 6L8.5 12L14.5 18']} size={18} /></button>
                <span class="shape">
                  <span class="name">{shape ? shape.name : 'Leave it as it is'}</span>
                  <span class="folder">{shape ? `${count(shape.vertices)} vertices` : options.length < 2 ? 'No shape in the file fits' : `${options.length - 1} ${options.length === 2 ? 'shape fits' : 'shapes fit'}`}</span>
                </span>
                <button class="step" tabindex="-1" title="After" disabled={options.length < 2} onclick={(event) => (event.stopPropagation(), turn(at, 1))}><Glyph paths={['M9.5 6L15.5 12L9.5 18']} size={18} /></button>
              </span>
            </div>
          {/snippet}
        </List>
      </div>
    {:else}
      <p class="lead">The head has no mesh that can be sculpted.</p>
    {/if}
    <p class="note" class:warn={!fits || !!readError}>{readError ? readError : fits ? 'Importing can be undone like a stroke.' : 'Nothing in this file fits this head: no shape has as many vertices as a mesh of it.'}</p>
  {/if}
</Dialog>

<style>
  .lead,
  .note {
    margin: 0 0 var(--ls-s4);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .note {
    margin: var(--ls-s3) 0 0;
    color: var(--ls-faint);
  }

  .note.warn {
    color: var(--ls-warm);
  }

  .files {
    display: flex;
    height: calc(var(--u) * 320);
    text-align: left;
  }

  .toolbar {
    display: flex;
    flex-direction: column;
    gap: calc(var(--u) * 8);
    margin-bottom: calc(var(--u) * 8);
  }

  .folder-bar {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
  }

  .bar-label {
    flex: none;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    color: var(--ls-mute);
  }

  .path-input,
  .search-input {
    flex: 1;
    min-width: 0;
    height: calc(var(--u) * 32);
    padding: 0 calc(var(--u) * 10);
    border: 1px solid rgba(255, 255, 255, .14);
    border-radius: var(--ls-radius);
    background: rgba(8, 10, 14, .75);
    color: var(--ls-ink);
    font-family: var(--ls-font);
    font-size: var(--ls-text-small);
    outline: none;
  }

  .path-input:focus,
  .search-input:focus {
    border-color: rgba(var(--ls-ice-rgb), .6);
  }

  .search-row {
    display: flex;
  }

  .bar-btn {
    flex: none;
    height: calc(var(--u) * 32);
    padding: 0 calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-gold-rgb), .35);
    border-radius: var(--ls-radius);
    background: rgba(255, 255, 255, .06);
    color: var(--ls-ink-2);
    font-family: var(--ls-font);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    white-space: nowrap;
    cursor: pointer;
  }

  .bar-btn:hover:enabled {
    background: rgba(var(--ls-ice-rgb), .14);
    border-color: rgba(var(--ls-ice-rgb), .45);
    color: var(--ls-ink);
  }

  .bar-btn:disabled {
    opacity: .38;
    cursor: default;
  }

  .col-heads {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 4) var(--ls-s4) calc(var(--u) * 4) calc(var(--u) * 46);
    border-bottom: 1px solid var(--ls-hairline);
  }

  .col-btn {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 4);
    padding: 0;
    border: 0;
    background: none;
    color: var(--ls-faint);
    font-family: var(--ls-font);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    cursor: pointer;
  }

  .col-btn:hover,
  .col-btn.active {
    color: var(--ls-gold-lit);
  }

  .name-col {
    flex: 1;
    justify-content: flex-start;
  }

  .date-col {
    flex: none;
    width: calc(var(--u) * 180);
    justify-content: flex-end;
  }

  .dir {
    font-size: calc(var(--u) * 10);
  }

  .date {
    flex: none;
    width: calc(var(--u) * 170);
    text-align: right;
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
    font-variant-numeric: tabular-nums;
    white-space: nowrap;
  }

  .file.dir .mark {
    color: var(--ls-gold-lit);
  }

  .wait {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
  }

  .wait.short {
    height: calc(var(--u) * 200);
  }

  .file {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    width: 100%;
    height: 100%;
    padding: 0 var(--ls-s4);
    box-sizing: border-box;
  }

  .mark {
    flex: none;
    color: var(--ls-mute);
  }

  .file.selected .mark {
    color: var(--ls-ice);
  }

  .names,
  .mesh,
  .shape {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .names {
    flex: 1;
  }

  .name {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .selected .name {
    color: var(--ls-ink);
  }

  .folder {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  .pairs {
    display: flex;
    text-align: left;
  }

  .pair {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    width: 100%;
    height: 100%;
    padding: 0 var(--ls-s3) 0 var(--ls-s4);
    box-sizing: border-box;
  }

  .mesh {
    flex: 1;
  }

  .arrow {
    flex: none;
    color: var(--ls-faint);
  }

  .chooser {
    display: flex;
    align-items: center;
    flex: 1.2;
    min-width: 0;
    height: calc(var(--u) * 46);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-shadow-rgb), .35);
    transition: border-color var(--ls-t1) ease;
  }

  .chooser.selected {
    border-color: rgba(var(--ls-ice-rgb), .6);
  }

  .shape {
    flex: 1;
    align-items: center;
    text-align: center;
  }

  .chooser:not(.leave) .shape .name {
    color: var(--ls-ice);
  }

  .alone .shape .name {
    color: var(--ls-mute);
  }

  .step {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 34);
    height: 100%;
    margin: 0;
    padding: 0;
    color: var(--ls-mute);
    background: none;
    border: 0;
    cursor: pointer;
    transition: color var(--ls-t1) ease;
  }

  .step:hover:enabled {
    color: var(--ls-ink);
  }

  .step:disabled {
    opacity: .3;
    cursor: default;
  }
</style>
