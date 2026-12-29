<script>
  // Sculpt: skee's head editor, drawn by Lodestar (docs/contracts/racemenu.md, `sculpt` and "menu: sculpt").
  // skee draws the head it sculpts into a picture of its own; the page leaves a square window for it in the
  // middle of the mode (sculpt/Viewport.svelte) and the plugin draws the picture there. At the left the tools:
  // the six brushes, the brush in hand's grooves and mirror, and Clear, Export and Import. At the right the
  // head's meshes and the editor's history.
  //
  // The editor is made as the mode comes (sculpt|1) and let go as it goes (App sends sculpt|0): its history
  // goes with it. Sculpting is the player's head only.
  //
  // The interface every mode has:
  //   game     { send(text), on(member, handler) -> off }: messages to the plugin, and 'update' members from it
  //   character  the page's Character (state.svelte.js)
  //   active   the mode is up and has the keys
  //   hints    bind it: the mode's lines for the hint bar
  //   export act(action, event) -> true when the mode took the action
  import { onMount, tick } from 'svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Viewport from './sculpt/Viewport.svelte';
  import Meshes from './sculpt/Meshes.svelte';
  import History from './sculpt/History.svelte';
  import ImportDialog from './sculpt/ImportDialog.svelte';
  import Glyph from './sculpt/Glyph.svelte';
  import Profile from './sculpt/Profile.svelte';
  import { BRUSHES, ORDER, PROPERTIES, MARKS, brushName } from './sculpt/glyphs.js';
  import { when, BAD_LETTERS } from './presets/library.js';

  const TURN_STEP = 15;
  const VIEW_MODES = [
    { id: 'split', label: 'Split', note: 'Wireframe beside live 3D face' },
    { id: 'focus', label: 'Focus', note: 'Large centered wireframe' },
    { id: 'preview', label: 'Preview', note: 'Full live 3D face (keeps history)' },
  ];

  let { game, character, switches = [], onflip = () => {}, active = false, hints = $bindable([]) } = $props();

  let viewMode = $state('split'); // 'split' | 'focus' | 'preview'
  let liveStage = $state();
  let liveDragging = $state(false);
  let liveMove = null;
  let liveDrop = null;
  let stageWatch = 0;
  let stageWatchUntil = 0;
  let lastFrame = '';

  function clearLiveDrag() {
    if (liveMove) window.removeEventListener('mousemove', liveMove);
    if (liveDrop) window.removeEventListener('mouseup', liveDrop);
    liveMove = null;
    liveDrop = null;
    liveDragging = false;
  }

  function grabLive(event) {
    if (viewMode === 'focus') return;
    if (event.button === 1) {
      event.preventDefault();
      game.send('look|reset');
      return;
    }
    if (event.button !== 0 && event.button !== 2) return;
    event.preventDefault();
    clearLiveDrag();
    liveDragging = true;
    const turningBody = event.button === 2;
    let x = event.clientX;
    let y = event.clientY;
    let last = 0;
    let owedX = 0;
    let owedY = 0;
    const flush = (force) => {
      const now = Date.now();
      if (!force && now - last < 16) return;
      if (turningBody) {
        const deg = owedX * 0.45;
        if (Math.abs(deg) >= 0.5) {
          game.send(`turn|${deg.toFixed(1)}`);
          owedX = 0;
          last = now;
        }
      } else if (Math.abs(owedX) >= 0.5 || Math.abs(owedY) >= 0.5) {
        game.send(`look|${owedX.toFixed(1)}|${owedY.toFixed(1)}`);
        owedX = 0;
        owedY = 0;
        last = now;
      }
    };
    liveMove = (next) => {
      owedX += next.clientX - x;
      owedY += next.clientY - y;
      x = next.clientX;
      y = next.clientY;
      flush(false);
    };
    liveDrop = () => {
      flush(true);
      clearLiveDrag();
    };
    window.addEventListener('mousemove', liveMove);
    window.addEventListener('mouseup', liveDrop);
  }

  function wheelLive(event) {
    if (viewMode === 'focus' || !event.deltaY) return;
    event.preventDefault();
    const nearer = event.deltaY < 0;
    if (!!character?.stage?.zoomed === nearer) return;
    if (character) character.stage = { ...character.stage, zoomed: nearer };
    game.send(`zoom|${nearer ? 1 : 0}`);
  }

  function tellLiveFrame() {
    if (viewMode === 'focus' || !liveStage || !window.innerWidth) return;
    const box = liveStage.getBoundingClientRect();
    if (box.width < 1) return;
    const left = Math.max(0, Math.min(0.95, box.left / window.innerWidth));
    const right = Math.max(left, Math.min(1, box.right / window.innerWidth));
    const msg = `frame|${left.toFixed(3)}|${right.toFixed(3)}`;
    if (msg === lastFrame) return;
    lastFrame = msg;
    game.send(msg);
  }

  function watchStage(ms = 600) {
    if (viewMode === 'focus') return;
    stageWatchUntil = Math.max(stageWatchUntil, performance.now() + ms);
    if (stageWatch) return;
    const step = () => {
      tellLiveFrame();
      stageWatch = performance.now() < stageWatchUntil && viewMode !== 'focus' ? requestAnimationFrame(step) : 0;
    };
    stageWatch = requestAnimationFrame(step);
  }

  function setViewMode(next) {
    if (next === viewMode) return;
    const wasPreview = viewMode === 'preview';
    clearLiveDrag();
    if (next === 'preview') {
      viewport?.cancelGesture?.();
      hole = null;
      game.send('sculptVisible|0');
    } else if (wasPreview) {
      game.send('sculptVisible|1');
    }
    viewMode = next;
    lastFrame = '';
    tick().then(() => {
      if (next !== 'preview') viewport?.measure?.();
      if (next !== 'focus') watchStage(650);
    });
  }

  function cycleViewMode() {
    const idx = VIEW_MODES.findIndex((m) => m.id === viewMode);
    setViewMode(VIEW_MODES[(idx + 1) % VIEW_MODES.length].id);
  }

  $effect(() => {
    const el = liveStage;
    if (!el || viewMode === 'focus') return;
    const seen = window.ResizeObserver ? new ResizeObserver(() => watchStage(400)) : null;
    seen?.observe(el);
    watchStage(500);
    return () => seen?.disconnect();
  });

  // ---- The editor, as the plugin last told it ----

  let editor = $state(null);
  const view = $derived(!editor ? 'waiting' : editor.on ? 'on' : 'off');
  const canExport = $derived(character?.model?.sculpt?.export !== false);

  const brushes = $derived(editor?.brushes ?? []);
  const tiles = $derived([...ORDER.filter((type) => brushes.some((one) => one.type === type)), ...brushes.map((one) => one.type).filter((type) => !ORDER.includes(type))]);
  const brush = $derived(brushes.find((one) => one.type === editor?.brush) ?? null);
  const used = $derived(brush ? PROPERTIES.filter((property) => (brush[property.id]?.max ?? 0) > 0) : []);
  const history = $derived(editor?.history ?? { at: -1, limit: 0, items: [] });
  const canUndo = $derived(history.at >= 0);
  const canRedo = $derived(history.at < (history.items?.length ?? 0) - 1);

  // ---- Brushes ----

  function takeBrush(type) {
    if (!editor || editor.brush === type) return;
    editor.brush = type;
    game.send(`brush|${type}`);
  }

  // A brush's four properties go together. While a groove is dragged they go at most every 50 ms; a step of
  // the keys and the end of a drag go at once.
  let owed = null;
  let owedTimer = 0;
  let lastSent = 0;
  const num = (n) => String(+(+n).toFixed(6));
  function sendBrush(one, now = false) {
    owed = one;
    clearTimeout(owedTimer);
    const wait = now ? 0 : Math.max(0, 50 - (Date.now() - lastSent));
    const go = () => {
      if (!owed) return;
      const b = owed;
      owed = null;
      lastSent = Date.now();
      game.send(`brushData|${b.type}|${num(b.radius.value)}|${num(b.strength.value)}|${num(b.falloff.value)}|${b.mirror ? 1 : 0}`);
    };
    if (wait) owedTimer = setTimeout(go, wait);
    else go();
  }

  function setProperty(id, value, now) {
    if (!brush) return;
    const range = brush[id];
    range.value = Math.min(range.max, Math.max(range.min, value));
    sendBrush(brush, now);
  }

  // The keys move a groove by a fiftieth of its range, never less than its step.
  function nudge(id, by) {
    const range = brush?.[id];
    if (!range) return;
    const step = range.step || 0.01;
    const stride = Math.max(step, Math.round((range.max - range.min) / 50 / step) * step);
    setProperty(id, +(range.value + by * stride).toFixed(6), true);
  }

  function flipMirror(on = !brush?.mirror) {
    if (!brush) return;
    brush.mirror = on;
    sendBrush(brush, true);
  }

  // A groove held by the mouse is one gesture: its release sends what it came to.
  let held = false;
  function hold(event) {
    if (event.button !== 0) return;
    held = true;
    const drop = () => {
      window.removeEventListener('mouseup', drop);
      held = false;
      if (owed) sendBrush(owed, true);
    };
    window.addEventListener('mouseup', drop);
  }

  // How a value reads: a share of a whole as a percentage, the radius as it is.
  function shown(range) {
    if (!range) return '';
    const decimals = Math.max(0, Math.min(3, -Math.floor(Math.log10(range.step || 0.01))));
    if (range.max <= 1) return `${(range.value * 100).toFixed(Math.max(0, decimals - 2))}%`;
    return range.value.toFixed(decimals);
  }

  // ---- Meshes and history ----

  function setMesh(mesh, change) {
    const next = { ...mesh, ...change };
    Object.assign(mesh, change);
    game.send(`mesh|${next.index}|${next.visible ? 1 : 0}|${next.wireframe ? 1 : 0}|${next.locked ? 1 : 0}`);
  }

  function undo() {
    if (canUndo) game.send('undo');
  }

  function redo() {
    if (canRedo) game.send('redo');
  }

  function go(at) {
    if (at !== history.at) game.send(`history|${at}`);
  }

  // ---- Clear, export, import ----

  let clearing = $state(false);
  let clearButton = $state(0);
  function answerClear(at) {
    clearing = false;
    if (at === 0) game.send('clear');
  }

  const cleanSculptName = (text) => String(text ?? '').trim().replace(/\.(nif|dds)$/i, '').trim();
  const timestampName = (now = new Date()) =>
    `Head_${now.getMonth() + 1}-${now.getDate()}-${now.getFullYear()}_${now.getHours()}-${now.getMinutes()}-${now.getSeconds()}`;
  function defaultExportName() {
    const candidate = cleanSculptName(character?.model?.name ?? '');
    if (candidate && !BAD_LETTERS.test(candidate) && !candidate.endsWith('.')) return candidate;
    return timestampName();
  }

  let exporting = $state(false);
  let exported = $state(null); // { ok, path }
  let exportDialog = $state(null); // null | 'name' | 'replace'
  let exportName = $state('');
  let exportRefused = $state('');
  let exportChoice = $state(1); // 0 Replace it, 1 Back
  let exportFiles = $state(null); // null while loading, then [{ file, name, modified }]
  let exportField = $state();
  let pendingExport = $state(null); // { name, overwrite }

  function openExport(initialName = defaultExportName()) {
    if (exporting || view !== 'on') return;
    exportName = initialName;
    exportRefused = '';
    exportChoice = 1;
    exportDialog = 'name';
    exportFiles = null;
    game.send('exportFiles');
    tick().then(() => {
      if (exportDialog === 'name') {
        exportField?.focus();
        exportField?.select();
      }
    });
  }

  function pickExistingExport(file) {
    if (exporting) return;
    exportName = file.name;
    exportRefused = '';
    tick().then(() => {
      if (exportDialog === 'name' && exportField) {
        exportField.focus();
        exportField.select();
      }
    });
  }

  function submitExport() {
    if (exporting) return;
    const name = cleanSculptName(exportName);
    if (!name) return void (exportRefused = 'A name is needed: type one.');
    if (BAD_LETTERS.test(name) || name.endsWith('.')) {
      return void (exportRefused = 'A file name cannot hold \\ / : * ? " < > | or end with a period.');
    }
    exportRefused = '';
    exportName = name;
    exporting = true;
    exported = null;
    pendingExport = { name, overwrite: false };
    game.send(`export|0|${name}`);
  }

  function answerReplace(yes) {
    if (!yes) {
      exportDialog = 'name';
      exportChoice = 1;
      tick().then(() => {
        if (exportDialog === 'name') {
          exportField?.focus();
          exportField?.select();
        }
      });
      return;
    }
    exporting = true;
    exported = null;
    pendingExport = { name: exportName, overwrite: true };
    exportDialog = null;
    exportField?.blur();
    game.send(`export|1|${exportName}`);
  }

  function closeExport() {
    exportDialog = null;
    exportRefused = '';
    pendingExport = null;
    exporting = false;
    exportField?.blur();
  }

  let importing = $state(null); // { step: 'files' | 'match', files, reading }
  let importPart = $state();
  function startImport() {
    if (view !== 'on') return;
    importing = { step: 'files', files: null, browse: null, reading: null };
    game.send('importFiles');
  }
  function browseFolder(folder = '') {
    if (!importing) return;
    importing = { ...importing, files: null, browse: importing.browse ? { ...importing.browse, loading: true } : null };
    game.send(folder ? `importFiles|${folder}` : 'importFiles');
  }
  function readFile(path) {
    importing = { ...importing, step: 'match', reading: null, path };
    game.send(`import|${path}`);
  }
  function pairUp(picks) {
    game.send(`importMatch|${picks.join('|')}`);
    importing = null;
  }
  function otherFile() {
    game.send('importCancel');
    importing = { ...importing, step: 'files', reading: null };
  }
  function stopImport() {
    if (importing?.step === 'match') game.send('importCancel');
    importing = null;
  }

  // ---- The keys and the pad ----

  const rows = $derived(view === 'on' ? ['brushes', ...used.map((property) => property.id), 'mirror', 'clear', ...(canExport ? ['export'] : []), 'import'] : []);
  let at = $state(0);
  const row = $derived(rows[Math.min(at, rows.length - 1)] ?? '');

  function press(what) {
    if (what === 'mirror') flipMirror();
    else if (what === 'clear') (clearButton = 0), (clearing = true);
    else if (what === 'export') openExport();
    else if (what === 'import') startImport();
  }

  function turnBrush(by) {
    if (!tiles.length) return;
    const now = tiles.indexOf(editor?.brush);
    takeBrush(tiles[(now + by + tiles.length) % tiles.length]);
  }

  export function act(action, event = {}) {
    if (clearing) {
      if (action === 'left' || action === 'right') clearButton = clearButton ? 0 : 1;
      else if (action === 'accept' && !event.repeat) answerClear(clearButton);
      else if (action === 'back') clearing = false;
      return true;
    }
    if (exportDialog) {
      if (exportDialog === 'name') {
        if (action === 'back' || action === 'cancel') {
          if (!event.repeat) closeExport();
        } else if (action === 'accept' && !event.repeat) {
          submitExport();
        }
        return true;
      }
      if (action === 'left' || action === 'right') exportChoice = exportChoice ? 0 : 1;
      else if (action === 'accept' && !event.repeat) answerReplace(exportChoice === 0);
      else if ((action === 'back' || action === 'cancel') && !event.repeat) answerReplace(false);
      return true;
    }
    if (importing) return importPart?.act(action, event) ?? true;
    if (action === 'secondary' || action === 'pageUp') return undo(), true;
    if (action === 'pageDown') return redo(), true;
    if (!rows.length) return false;
    if (action === 'up' || action === 'down') {
      const by = action === 'up' ? -1 : 1;
      at = Math.min(rows.length - 1, Math.max(0, Math.min(at, rows.length - 1) + by));
      return true;
    }
    if (action === 'left' || action === 'right') {
      const by = action === 'left' ? -1 : 1;
      if (row === 'brushes') turnBrush(by);
      else if (row === 'mirror') flipMirror(by > 0);
      else if (PROPERTIES.some((property) => property.id === row)) nudge(row, by);
      return true;
    }
    if (action === 'accept') {
      if (!event.repeat) press(row);
      return true;
    }
    return false;
  }

  // Ctrl+Z and Ctrl+Y are the sculpt's history here (App leaves them to the mode in Sculpt).
  // V cycles Split / Preview / Focus without releasing skee's editor.
  function onKey(event) {
    if (!active || event.repeat || clearing || exportDialog || importing || event.target instanceof HTMLInputElement) return;
    if (event.ctrlKey) {
      if (event.code === 'KeyZ' && !event.shiftKey) undo();
      else if (event.code === 'KeyY' || (event.code === 'KeyZ' && event.shiftKey)) redo();
      else return;
      event.preventDefault();
      return;
    }
    if (!event.altKey && !event.metaKey && event.code === 'KeyV') {
      cycleViewMode();
      event.preventDefault();
    }
  }

  const lines = $derived.by(() => {
    if (clearing) return [{ action: ['left', 'right'], label: 'Choose' }, { action: 'accept', label: 'Answer' }, { action: 'back', keys: ['Esc'], label: 'Back', onpick: () => (clearing = false) }];
    if (exportDialog === 'name') return [{ keys: ['Enter'], action: 'accept', label: exporting ? 'Writing' : 'Export', onpick: submitExport }, { action: 'back', keys: ['Esc'], label: 'Back', onpick: closeExport }];
    if (exportDialog === 'replace') {
      return [
        { action: ['left', 'right'], label: 'Choose' },
        { action: 'accept', label: exportChoice === 0 ? 'Replace it' : 'Back', onpick: () => answerReplace(exportChoice === 0) },
        { action: 'back', keys: ['Esc'], label: 'Back', onpick: () => answerReplace(false) },
      ];
    }
    if (importing) {
      importing.step;
      importing.reading;
      return importPart?.hints?.() ?? [];
    }
    const out = [{ action: ['previousTab', 'nextTab'], label: 'Tab' }];
    if (view === 'on') {
      out.push({ action: ['up', 'down'], label: 'Tool' });
      if (row === 'brushes') out.push({ action: ['left', 'right'], label: 'Brush' });
      else if (row === 'mirror') out.push({ action: 'accept', label: brush?.mirror ? 'Mirror off' : 'Mirror on', onpick: () => flipMirror() });
      else if (PROPERTIES.some((property) => property.id === row)) out.push({ action: ['left', 'right'], label: 'Adjust' });
      else if (row) out.push({ action: 'accept', label: row === 'clear' ? 'Clear' : row === 'export' ? 'Export' : 'Import', onpick: () => press(row) });
      out.push({ keys: ['V'], label: viewMode === 'split' ? 'View: Split' : viewMode === 'preview' ? 'View: Live face' : 'View: Focus', onpick: cycleViewMode });
      out.push({ action: 'secondary', keys: ['Ctrl+Z'], label: 'Undo', onpick: undo });
      out.push({ action: 'pageDown', keys: ['Ctrl+Y'], pad: ['RT'], label: 'Redo', onpick: redo });
    }
    return out;
  });

  $effect(() => {
    hints = lines;
  });

  // ---- Coming and going ----

  let viewport = $state();
  let hole = $state(null); // where the window is, for the matte round it

  onMount(() => {
    const offs = [
      game.on('sculpt', (value) => {
        editor = value ? { ...value, history: value.history ?? { at: -1, limit: 0, items: [] } } : null;
      }),
      game.on('history', (value) => {
        if (editor && value) editor.history = value;
      }),
      game.on('exportFiles', (value) => {
        if (exportDialog) exportFiles = Array.isArray(value) ? value : [];
      }),
      game.on('exported', (value) => {
        exporting = false;
        if (value?.ok) {
          exportDialog = null;
          pendingExport = null;
          exportField?.blur();
          exported = value;
        } else if (value?.why === 'exists' && pendingExport && !pendingExport.overwrite) {
          pendingExport = null;
          exportChoice = 1;
          exportDialog = 'replace';
          exportField?.blur();
        } else if (value?.why === 'name') {
          pendingExport = null;
          exportDialog = 'name';
          exportRefused = 'That name is not allowed as a file name on Windows.';
          tick().then(() => {
            if (exportDialog === 'name') {
              exportField?.focus();
              exportField?.select();
            }
          });
        } else {
          exportDialog = null;
          pendingExport = null;
          exportField?.blur();
          exported = value ?? { ok: false };
        }
      }),
      game.on('importFiles', (value) => {
        if (!importing) return;
        if (Array.isArray(value)) {
          importing.files = value;
          importing.browse = {
            folder: 'Data\\SKSE\\Plugins\\CharGen',
            defaultFolder: 'Data\\SKSE\\Plugins\\CharGen',
            parent: '',
            dirs: [],
            files: value,
            error: '',
            loading: false,
          };
        } else if (value && typeof value === 'object') {
          const files = Array.isArray(value.files) ? value.files : [];
          importing.files = files;
          importing.browse = {
            folder: value.folder ?? '',
            defaultFolder: value.defaultFolder ?? '',
            parent: value.parent ?? '',
            dirs: Array.isArray(value.dirs) ? value.dirs : [],
            files,
            error: value.error ?? '',
            loading: false,
          };
        } else {
          importing.files = [];
          importing.browse = null;
        }
      }),
      game.on('importing', (value) => {
        if (importing?.step === 'match') importing.reading = value;
      }),
    ];
    const onResize = () => {
      if (viewMode !== 'focus') watchStage(400);
    };
    game.send('sculptVisible|1');
    game.send('sculpt|1');
    window.addEventListener('keydown', onKey);
    window.addEventListener('resize', onResize);
    watchStage(900);
    return () => {
      offs.forEach((off) => off());
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('resize', onResize);
      clearTimeout(owedTimer);
      clearLiveDrag();
      if (stageWatch) cancelAnimationFrame(stageWatch);
      if (owed && active && editor) sendBrush(owed, true);
    };
  });

  const fileName = (path = '') => path.split('\\').pop();
</script>

<div class="sculpt {viewMode}" role="presentation" oncontextmenu={(event) => event.preventDefault()}>
  <!-- Focus mode darkens round its wireframe window; Split and Preview leave the world clear behind the live face. -->
  {#if viewMode === 'focus' && hole}
    <div class="matte">
      <span class="band" style:height="{hole.top}px" style:left="0" style:right="0" style:top="0"></span>
      <span class="band" style:top="{hole.top + hole.height}px" style:left="0" style:right="0" style:bottom="0"></span>
      <span class="band" style:top="{hole.top}px" style:height="{hole.height}px" style:left="0" style:width="{hole.left}px"></span>
      <span class="band" style:top="{hole.top}px" style:height="{hole.height}px" style:left="{hole.left + hole.width}px" style:right="0"></span>
    </div>
  {/if}

  <!-- The tools: the brushes, the brush in hand, and what is done to the whole head. -->
  <div class="tools">
    <Panel title="Sculpt" kicker="The player's head" flush>
      <div class="body" class:dim={view !== 'on'}>
        <div class="section">Brush</div>
        <!-- svelte-ignore a11y_no_static_element_interactions -->
        <div class="tiles" class:keyed={row === 'brushes'} onmouseenter={() => (at = 0)}>
          {#each tiles as type (type)}
            <button class="tile" class:on={editor?.brush === type} tabindex="-1" title={BRUSHES[type]?.note ?? ''} disabled={view !== 'on'} onclick={() => takeBrush(type)}>
              <span class="glow"></span>
              <Glyph paths={BRUSHES[type]?.glyph ?? MARKS.file} size={30} />
              <span class="word">{brushName(type)}</span>
            </button>
          {:else}
            {#each ORDER as type (type)}
              <span class="tile ghost"><Glyph paths={BRUSHES[type].glyph} size={30} /><span class="word">{BRUSHES[type].name}</span></span>
            {/each}
          {/each}
        </div>

        {#if brush}
          <div class="about">
            <div class="named">{brushName(brush.type)}</div>
            <div class="note">{BRUSHES[brush.type]?.note ?? ''}</div>
            <div class="side-view"><Profile {brush} /></div>
          </div>

          <div class="grooves">
            {#each used as property, i (property.id)}
              <!-- svelte-ignore a11y_no_static_element_interactions -->
              <div class="groove" class:selected={row === property.id} onmouseenter={() => (at = i + 1)} onmousedowncapture={hold}>
                <span class="name">{property.label}</span>
                <span class="figure">{shown(brush[property.id])}</span>
                <div class="track">
                  <Slider
                    value={brush[property.id].value}
                    min={brush[property.id].min}
                    max={brush[property.id].max}
                    step={brush[property.id].step || 0.01}
                    selected={row === property.id}
                    label={property.label}
                    onchange={(value) => setProperty(property.id, value, !held)}
                  />
                </div>
              </div>
            {/each}

            <!-- svelte-ignore a11y_no_static_element_interactions -->
            <div class="mirror-row" class:selected={row === 'mirror'} onmouseenter={() => (at = used.length + 1)}>
              <span class="mirror-mark"><Glyph paths={MARKS.mirror} size={22} /></span>
              <span class="names">
                <span class="name">Mirror</span>
                <span class="sub">Both sides of the face at once</span>
              </span>
              <Toggle checked={!!brush.mirror} selected={row === 'mirror'} label="Mirror" onchange={(on) => flipMirror(on)} />
            </div>
          </div>
        {/if}

        <div class="spacer"></div>

        <div class="actions">
          <div class="section">The whole head</div>
          <div class="pair">
            {#if canExport}
              <!-- svelte-ignore a11y_no_static_element_interactions -->
              <span class="slot" onmouseenter={() => (at = rows.indexOf('export'))}><Button label={exporting ? 'Writing' : 'Export'} icon="save" kind="ghost" selected={row === 'export'} disabled={view !== 'on' || exporting} onpick={() => openExport()} /></span>
            {/if}
            <!-- svelte-ignore a11y_no_static_element_interactions -->
            <span class="slot" onmouseenter={() => (at = rows.indexOf('import'))}><Button label="Import" icon="load" kind="ghost" selected={row === 'import'} disabled={view !== 'on'} onpick={startImport} /></span>
          </div>
          <!-- svelte-ignore a11y_no_static_element_interactions -->
          <span class="slot wide" onmouseenter={() => (at = rows.indexOf('clear'))}><Button label="Clear sculpt" icon="close" kind="danger" selected={row === 'clear'} disabled={view !== 'on'} onpick={() => press('clear')} /></span>
          {#if exported}
            <div class="written" class:failed={!exported.ok}>
              <Glyph paths={exported.ok ? ['M5 12.5L10 17.5L19 7'] : MARKS.warning} size={18} />
              <span>{exported.ok ? `Written: ${fileName(exported.path)}` : 'The head could not be written.'}</span>
            </div>
          {/if}
        </div>
      </div>
    </Panel>
  </div>

  <!-- The mirror the head is seen in, the live 3D face preview, or both side by side. -->
  <div class="middle">
    <div class="view-bar" role="toolbar" aria-label="Sculpt view">
      {#each VIEW_MODES as option (option.id)}
        <button
          type="button"
          class="view-tab"
          class:on={viewMode === option.id}
          aria-pressed={viewMode === option.id}
          title={option.note}
          tabindex="-1"
          onclick={() => setViewMode(option.id)}
        >
          {option.label}
        </button>
      {/each}
      <span class="view-key">V</span>
    </div>

    <div class="workspace">
      {#if viewMode !== 'preview'}
        <div class="sculpt-pane">
          <Viewport
            bind:this={viewport}
            {game}
            status={view}
            compact={viewMode === 'split'}
            onhole={(rect) => (hole = rect)}
            brush={brush ? brushName(brush.type) : ''}
            mirror={!!brush?.mirror}
            onretry={() => game.send('sculpt|1')}
          />
        </div>
      {/if}

      {#if viewMode !== 'focus'}
        <div class="live-pane">
          <!-- svelte-ignore a11y_no_static_element_interactions -->
          <div
            class="live-stage"
            class:dragging={liveDragging}
            bind:this={liveStage}
            onmousedown={grabLive}
            ondblclick={() => game.send('look|reset')}
            onwheel={wheelLive}
            oncontextmenu={(event) => event.preventDefault()}
          >
            {#each ['tl', 'tr', 'br', 'bl'] as corner}<span class="live-bracket {corner}"></span>{/each}
            <div class="live-tag">Live face</div>
          </div>

          <div class="live-foot">
            <div class="live-legend">
              <span class="live-pair"><b>LMB</b>Head</span>
              <span class="live-pair"><b>RMB</b>Turn</span>
              <span class="live-pair"><b>Wheel</b>Zoom</span>
            </div>
            <div class="live-switches" role="toolbar" aria-label="The character">
              <button type="button" class="live-turn" title="Turn left" tabindex="-1" onclick={() => game.send(`turn|${-TURN_STEP}`)}>
                <Icon name="left" size={16} />
              </button>
              {#each switches as one (one.id)}
                <button type="button" class="live-switch" class:on={one.on} aria-pressed={one.on} title={one.title} tabindex="-1" onclick={() => onflip(one)}>
                  <span class="live-lamp"></span>{one.label}
                </button>
              {/each}
              {#if character?.stage?.headTurned}
                <button type="button" class="live-switch on" title="Reset head look (middle-click or double-click)" tabindex="-1" onclick={() => game.send('look|reset')}>
                  <span class="live-lamp"></span>Reset head
                </button>
              {/if}
              <button type="button" class="live-turn" title="Turn right" tabindex="-1" onclick={() => game.send(`turn|${TURN_STEP}`)}>
                <Icon name="right" size={16} />
              </button>
            </div>
          </div>
        </div>
      {/if}
    </div>
  </div>

  <!-- The head's meshes, and what the editor has done. -->
  <div class="side">
    <div class="meshes">
      <Panel title="Meshes" kicker="The head's parts" flush>
        {#snippet aside()}<span class="count">{editor?.meshes?.length ?? ''}</span>{/snippet}
        <div class="mesh-list" style:height="calc(var(--u) * {Math.max(1, Math.min(editor?.meshes?.length ?? 1, 7)) * 58})">
          {#if editor?.meshes?.length}
            <Meshes meshes={editor.meshes} onchange={setMesh} />
          {:else}
            <div class="quiet">{view === 'waiting' ? 'Waiting for the editor' : 'No meshes'}</div>
          {/if}
        </div>
        {#if editor?.meshes?.some((mesh) => mesh.morphable === false)}
          <div class="footnote"><span class="only">Picture only</span>Sculpting it changes the picture here, never the game's head.</div>
        {/if}
      </Panel>
    </div>

    <div class="history">
      <Panel title="History" kicker={history.items?.length ? `${history.at + 1} of ${history.items.length}` : 'The editor'} flush>
        {#snippet aside()}
          <div class="steps">
            <button class="tool" title="Undo (Ctrl+Z)" disabled={!canUndo} onclick={undo}><Glyph paths={MARKS.undo} size={18} /><span>Undo</span></button>
            <button class="tool" title="Redo (Ctrl+Y)" disabled={!canRedo} onclick={redo}><span>Redo</span><Glyph paths={MARKS.redo} size={18} /></button>
          </div>
        {/snippet}
        <div class="history-body">
          <History {history} ongo={go} ready={view === 'on'} />
          <div class="leaving">
            <Glyph paths={MARKS.warning} size={18} />
            <span>Leaving Sculpt lets the editor go: the sculpt stays on the head, but this history is lost.</span>
          </div>
        </div>
      </Panel>
    </div>
  </div>
</div>

<Dialog
  open={clearing}
  art="warning"
  kicker="Sculpt"
  title="Clear the sculpt?"
  buttons={[{ label: 'Clear', kind: 'danger' }, { label: 'Back', kind: 'ghost' }]}
  bind:selected={clearButton}
  onpick={answerClear}
  width={640}
>
  <p class="said">Every mesh that is not locked loses its sculpt; masked vertices keep theirs.</p>
  <p class="said faint">It is one step in the history, and can be undone.</p>
</Dialog>

<Dialog
  open={exportDialog === 'name'}
  art="save"
  kicker="Sculpt"
  title="Export head"
  buttons={[{ label: exporting ? 'Writing' : 'Export' }, { label: 'Back', kind: 'ghost' }]}
  selected={0}
  onpick={(to) => (to === 0 ? submitExport() : closeExport())}
  width={720}
>
  <input
    class="entry"
    aria-label="Sculpt name"
    bind:this={exportField}
    bind:value={exportName}
    maxlength="80"
    spellcheck="false"
    readonly={exporting}
    oninput={() => (exportRefused = '')}
  />
  {#if exportRefused}
    <p class="said center refused">{exportRefused}</p>
  {:else}
    <p class="said center faint">Saved as <span class="file">{cleanSculptName(exportName) || '…'}.nif</span> (and .dds) in CharGen</p>
  {/if}
  {#if exportFiles === null}
    <p class="said center faint existing-empty">Reading CharGen…</p>
  {:else if exportFiles.length > 0}
    <div class="existing">
      <div class="existing-cap">Existing sculpts in CharGen — click to use a name</div>
      <div class="existing-list" role="listbox" aria-label="Existing sculpts">
        {#each exportFiles as file (file.file)}
          {@const matched = cleanSculptName(exportName).toLowerCase() === file.name.toLowerCase()}
          <button
            type="button"
            class="existing-row"
            class:matched
            tabindex="-1"
            role="option"
            aria-selected={matched}
            onmousedown={(event) => event.preventDefault()}
            onclick={() => pickExistingExport(file)}
          >
            <span class="existing-ico"><Glyph paths={MARKS.file} size={18} /></span>
            <span class="existing-name">{file.name}</span>
            <span class="existing-ext">.nif</span>
            {#if file.modified}
              <span class="existing-date">{when(file.modified)}</span>
            {/if}
          </button>
        {/each}
      </div>
    </div>
  {:else}
    <p class="said center faint existing-empty">No exported sculpts in CharGen yet.</p>
  {/if}
</Dialog>

<Dialog
  open={exportDialog === 'replace'}
  art="warning"
  kicker="Sculpt"
  title="Replace “{exportName}”?"
  buttons={[{ label: 'Replace it', kind: 'danger' }, { label: 'Back', kind: 'ghost' }]}
  bind:selected={exportChoice}
  onpick={(to) => answerReplace(to === 0)}
  width={640}
>
  <p class="said">A sculpt named “{exportName}.nif” is already in Data\SKSE\Plugins\CharGen. Replacing it overwrites both the .nif and .dds files.</p>
</Dialog>

<ImportDialog
  bind:this={importPart}
  open={!!importing}
  step={importing?.step ?? 'files'}
  files={importing?.files ?? null}
  browse={importing?.browse ?? null}
  reading={importing?.reading ?? null}
  meshes={editor?.meshes ?? []}
  onbrowse={browseFolder}
  onread={readFile}
  onmatch={pairUp}
  onback={otherFile}
  onclose={stopImport}
/>

<style>
  /* Three parts across the mode: the tools, the mirror and the head's parts. The frame decides where they
     stand (--uf); what is in them follows the UI scale (--u). The top right is left for the character's
     name and Finish, which App draws over the mode. */
  .sculpt {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    gap: calc(var(--uf) * 40);
    -webkit-user-select: none;
    user-select: none;
  }

  .tools,
  .side {
    display: flex;
    flex-direction: column;
    flex: none;
    min-height: 0;
  }

  .tools {
    width: calc(var(--uf) * 330);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .sculpt.split {
    gap: calc(var(--uf) * 24);
  }

  .middle {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
    min-height: 0;
    padding-top: 0;
    animation: ls-fade var(--ls-t4) ease both;
  }

  .side {
    width: calc(var(--uf) * 372);
    gap: calc(var(--uf) * 24);
    padding-top: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .06s both;
  }

  .sculpt.split .side {
    width: calc(var(--uf) * 344);
  }

  /* ---- View switcher (Split / Focus / Preview) ---- */

  .view-bar {
    display: inline-flex;
    align-items: center;
    align-self: flex-start;
    gap: calc(var(--u) * 4);
    flex: none;
    margin-bottom: calc(var(--uf) * 14);
    padding: calc(var(--u) * 4);
    background: var(--ls-plate);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
  }

  .view-tab {
    height: calc(var(--u) * 30);
    margin: 0;
    padding: 0 calc(var(--u) * 14);
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    background: transparent;
    font: inherit;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .view-tab:hover {
    color: var(--ls-ink);
  }

  .view-tab.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .55);
    background: rgba(var(--ls-ice-rgb), .14);
  }

  .view-key {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    min-width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    margin: 0 calc(var(--u) * 4) 0 calc(var(--u) * 2);
    padding: 0 calc(var(--u) * 5);
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .06em;
    color: var(--ls-mute);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-shadow-rgb), .35);
  }

  /* ---- Split / Focus / Preview workspace ---- */

  .workspace {
    display: flex;
    flex: 1;
    gap: calc(var(--uf) * 20);
    min-width: 0;
    min-height: 0;
  }

  .sculpt-pane {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
  }

  .sculpt.split .sculpt-pane {
    flex: 0 0 54%;
  }

  .live-pane {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
    min-height: 0;
  }

  .live-stage {
    position: relative;
    flex: 1;
    min-width: 0;
    min-height: 0;
    cursor: grab;
  }

  .live-stage.dragging {
    cursor: grabbing;
  }

  .live-bracket {
    position: absolute;
    width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    pointer-events: none;
    background:
      linear-gradient(rgba(var(--ls-ice-rgb), .42), rgba(var(--ls-ice-rgb), .42)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(var(--ls-ice-rgb), .42), rgba(var(--ls-ice-rgb), .42)) left top / 1px 100% no-repeat;
  }

  .live-bracket.tl {
    top: calc(var(--uf) * 8);
    left: 0;
  }

  .live-bracket.tr {
    top: calc(var(--uf) * 8);
    right: 0;
    transform: rotate(90deg);
  }

  .live-bracket.br {
    bottom: calc(var(--uf) * 8);
    right: 0;
    transform: rotate(180deg);
  }

  .live-bracket.bl {
    bottom: calc(var(--uf) * 8);
    left: 0;
    transform: rotate(270deg);
  }

  .live-tag {
    position: absolute;
    top: calc(var(--uf) * 18);
    left: calc(var(--u) * 16);
    padding: calc(var(--u) * 3) calc(var(--u) * 8);
    font-size: calc(var(--u) * 11);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .52);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    pointer-events: none;
  }

  .live-foot {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: calc(var(--u) * 8);
    flex: none;
    padding-top: calc(var(--uf) * 10);
  }

  .live-legend {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: center;
    gap: calc(var(--u) * 2) var(--ls-s3);
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  .live-pair b {
    margin-right: calc(var(--u) * 5);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .live-switches {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: center;
    gap: calc(var(--u) * 6);
  }

  .live-turn,
  .live-switch {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: calc(var(--u) * 6);
    height: calc(var(--u) * 30);
    margin: 0;
    padding: 0 calc(var(--u) * 10);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    background: var(--ls-plate);
    font: inherit;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink-2);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .live-turn {
    width: calc(var(--u) * 30);
    padding: 0;
  }

  .live-turn:hover,
  .live-switch:hover {
    color: var(--ls-ink);
    border-color: var(--ls-metal);
  }

  .live-switch.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .52);
  }

  .live-lamp {
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    transform: rotate(45deg);
    background: var(--ls-faint);
  }

  .live-switch.on .live-lamp {
    background: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .85);
  }

  .tools > :global(.panel),
  .history > :global(.panel) {
    flex: 1;
    min-height: 0;
  }

  .history {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .meshes {
    flex: none;
  }

  /* The matte: four bands of the dark round the window, fixed to the screen. */
  .matte {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: -1;
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  .band {
    position: absolute;
    background: rgba(var(--ls-canvas-rgb), .9);
  }

  /* ---- The tools ---- */

  .body {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    padding: var(--ls-s3) var(--ls-s5) var(--ls-s5);
    transition: opacity var(--ls-t2) ease;
  }

  .body.dim {
    opacity: .5;
  }

  .section {
    margin-bottom: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  /* Six tiles, three to a row: each brush's drawing and name. The one in hand is lit; a ring round it
     while the keys are on the brushes. */
  .tiles {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 8);
  }

  .tile {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: calc(var(--u) * 7);
    width: calc((100% - var(--u) * 16) / 3);
    height: calc(var(--u) * 84);
    margin: 0;
    padding: 0;
    box-sizing: border-box;
    font: inherit;
    color: var(--ls-mute);
    background: linear-gradient(180deg, rgba(255, 255, 255, .04), rgba(255, 255, 255, 0)), rgba(var(--ls-shadow-rgb), .3);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    cursor: pointer;
    overflow: hidden;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease, box-shadow var(--ls-t2) ease;
  }

  .tile.ghost {
    opacity: .4;
    cursor: default;
  }

  .tile:hover:enabled {
    color: var(--ls-ink);
    border-color: var(--ls-metal-soft);
  }

  .tile :global(.glyph),
  .tile .word {
    position: relative;
  }

  .word {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track);
  }

  /* The brush in hand: ice gathers under it, and its rim is lit. */
  .glow {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      radial-gradient(ellipse 80% 70% at 50% 100%, rgba(var(--ls-ice-rgb), .3), rgba(var(--ls-ice-rgb), 0)),
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .9), rgba(var(--ls-ice-rgb), 0)) center bottom / 80% 1px no-repeat;
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .tile.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .6);
  }

  .tile.on .glow {
    opacity: 1;
  }

  .tile.on :global(.glyph) {
    color: var(--ls-ice);
  }

  .keyed .tile.on {
    box-shadow: var(--ls-ring);
  }

  .tile:disabled {
    cursor: default;
  }

  .about {
    margin: var(--ls-s4) 0 var(--ls-s2);
    padding-bottom: var(--ls-s3);
    background: var(--ls-rule-lead) left bottom / 100% 1px no-repeat;
  }

  .named {
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    color: var(--ls-ink);
  }

  .note {
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-caption);
    line-height: var(--ls-leading);
    color: var(--ls-mute);
  }

  .side-view {
    margin-top: var(--ls-s3);
  }

  .grooves {
    display: flex;
    flex-direction: column;
  }

  .groove {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    margin: 0 calc(var(--u) * -10);
    padding: calc(var(--u) * 8) calc(var(--u) * 10) calc(var(--u) * 2);
    border-radius: var(--ls-radius);
    transition: background-color var(--ls-t1) ease;
  }

  .groove.selected,
  .mirror-row.selected {
    background-color: rgba(var(--ls-ice-rgb), .07);
  }

  .groove .name {
    flex: 1;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .groove.selected .name {
    color: var(--ls-ink);
  }

  .figure {
    font-size: var(--ls-text-small);
    font-variant-numeric: tabular-nums;
    color: var(--ls-ice);
  }

  .track {
    margin: 0 calc(var(--u) * -12);
    width: calc(100% + var(--u) * 24);
  }

  .track :global(.slider) {
    width: 100%;
  }

  .mirror-row {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    margin: var(--ls-s2) calc(var(--u) * -10) 0;
    padding: calc(var(--u) * 10);
    border-radius: var(--ls-radius);
    transition: background-color var(--ls-t1) ease;
  }

  .mirror-mark {
    color: var(--ls-ice);
  }

  .names {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
  }

  .mirror-row .name {
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
  }

  .mirror-row .sub {
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  .mirror-row :global(.toggle .word) {
    min-width: 0;
  }

  .spacer {
    flex: 1;
    min-height: var(--ls-s4);
  }

  .actions {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s3);
  }

  .actions .section {
    margin: 0;
  }

  .pair {
    display: flex;
    gap: var(--ls-s2);
  }

  .slot {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .slot :global(.button) {
    flex: 1;
    min-width: 0;
    padding: 0 calc(var(--u) * 12);
  }

  .written {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    font-size: var(--ls-text-caption);
    color: var(--ls-gain);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .written span {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .written.failed {
    color: var(--ls-loss);
  }

  /* ---- The head's parts and the history ---- */

  .count {
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-faint);
  }

  .mesh-list {
    display: flex;
    flex-direction: column;
    margin: var(--ls-s2) 0;
  }

  .footnote {
    margin: 0 var(--ls-s5) var(--ls-s4);
    padding-top: var(--ls-s2);
    font-size: var(--ls-text-caption);
    line-height: var(--ls-leading);
    color: var(--ls-faint);
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
  }

  .footnote .only {
    margin-right: var(--ls-s2);
    padding: 0 calc(var(--u) * 6);
    font-size: calc(var(--u) * 12);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-warm);
    border: 1px solid rgba(var(--ls-warm-rgb), .45);
    border-radius: var(--ls-radius);
  }

  .quiet {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    font-size: var(--ls-text-small);
    color: var(--ls-faint);
  }

  .history :global(.panel > .body) {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .history-body {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    padding-top: var(--ls-s2);
  }

  .leaving {
    display: flex;
    align-items: flex-start;
    gap: var(--ls-s2);
    flex: none;
    margin: var(--ls-s2) var(--ls-s5) var(--ls-s4);
    padding-top: var(--ls-s3);
    font-size: var(--ls-text-caption);
    line-height: var(--ls-leading);
    color: var(--ls-faint);
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
  }

  .leaving :global(.glyph) {
    margin-top: calc(var(--u) * 2);
    color: var(--ls-warm);
  }

  .steps {
    display: flex;
    gap: var(--ls-s1);
  }

  .tool {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 4);
    height: calc(var(--u) * 32);
    margin: 0;
    padding: 0 calc(var(--u) * 10);
    font: inherit;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    background: none;
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .tool:hover:not(:disabled) {
    color: var(--ls-ink);
    border-color: var(--ls-metal);
  }

  .tool:disabled {
    opacity: .35;
    cursor: default;
  }

  .said {
    margin: 0;
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
  }

  .said.faint {
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .said.center {
    margin-top: var(--ls-s3);
    text-align: center;
  }

  .said .file {
    color: var(--ls-ink-2);
    word-break: break-all;
  }

  .said.refused {
    color: var(--ls-loss);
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

  .entry:read-only {
    opacity: .6;
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .32);
  }

  .existing {
    margin-top: var(--ls-s4);
    text-align: left;
  }

  .existing-cap {
    margin-bottom: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .existing-empty {
    margin-top: var(--ls-s4);
  }

  .existing-list {
    max-height: calc(var(--uf) * 220);
    overflow-y: auto;
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-shadow-rgb), .3);
    padding: calc(var(--u) * 4);
  }

  .existing-row {
    display: flex;
    align-items: center;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 8) calc(var(--u) * 12);
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    background: transparent;
    font: inherit;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
    text-align: left;
    cursor: pointer;
  }

  .existing-row + .existing-row {
    margin-top: calc(var(--u) * 2);
  }

  .existing-row:hover,
  .existing-row.matched {
    border-color: rgba(var(--ls-ice-rgb), .42);
    background: rgba(var(--ls-ice-rgb), .08);
    color: var(--ls-ink);
  }

  .existing-ico {
    flex: none;
    display: flex;
    align-items: center;
    margin-right: calc(var(--u) * 10);
    color: var(--ls-mute);
  }

  .existing-row.matched .existing-ico {
    color: var(--ls-ice);
  }

  .existing-name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .existing-ext {
    flex: none;
    margin-left: calc(var(--u) * 4);
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  .existing-date {
    flex: none;
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
    white-space: nowrap;
  }
</style>
