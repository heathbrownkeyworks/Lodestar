<script>
  import { connectMenu, listWindow } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import InspectorPane from './InspectorPane.svelte';
  import QuickPalette from './QuickPalette.svelte';
  import NearbyPicker from './NearbyPicker.svelte';

  let up = $state(false);
  let bound = $state({});
  let closeKeys = ['Backquote'];

  // Core console state
  let log = $state([]);
  let history = $state([]);
  let quick = $state([]);
  let selected = $state(null);
  let world = $state(null);
  let pick = $state(null);
  let inspectorOpen = $state(true);

  // Drill-down stack & lazy scripts
  let stack = $state([]);
  let scriptsData = $state(null);
  let scriptsLoading = $state(false);

  // Overlays
  let quickOpen = $state(false);
  let quickInitialTab = $state('All');
  let nearbyOpen = $state(false);
  let nearbyRefs = $state([]);
  let nearbyLoading = $state(false);

  // Input, history cursor & autocomplete
  let inputText = $state('');
  let historyCursor = $state(-1);
  let savedDraft = $state('');
  let completions = $state([]);
  let compIndex = $state(0);

  // Visual polish: toast & 3D pick reticle pulse
  let toast = $state('');
  let toastTimer = null;
  let reticle = $state(null);
  let reticleTimer = null;

  // Refs to DOM & child components
  let inputEl = $state(null);
  let logEl = $state(null);
  let logWin = $state(null);
  let inspectorRef = $state(null);
  let quickRef = $state(null);
  let nearbyRef = $state(null);

  let nextLineId = 1;

  function showToast(msg) {
    toast = msg;
    if (toastTimer) clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
      toast = '';
    }, 2200);
  }

  function appendLines(lines) {
    if (!Array.isArray(lines) || !lines.length) return;
    const stamped = lines.map((l) => ({ ...l, _id: nextLineId++ }));
    const merged = [...log, ...stamped];
    log = merged.length > 400 ? merged.slice(merged.length - 400) : merged;
    requestAnimationFrame(scrollLogBottom);
  }

  function syncLogScroll() {
    logWin = listWindow(logEl);
  }

  function scrollLogBottom() {
    if (!logEl) return;
    logEl.scrollTop = logEl.scrollHeight;
    syncLogScroll();
  }

  const menu = connectMenu({
    onShow(state, keys) {
      bound = keys ?? {};
      closeKeys = Array.isArray(state.closeKeys) && state.closeKeys.length ? state.closeKeys : ['Backquote'];
      up = true;
      log = (state.log ?? []).map((l) => ({ ...l, _id: nextLineId++ }));
      history = state.history ?? [];
      quick = state.quick ?? [];
      selected = state.selected ?? null;
      world = state.world ?? null;
      pick = state.pick ?? null;
      inspectorOpen = state.inspectorOpen ?? true;
      stack = [];
      scriptsData = null;
      scriptsLoading = false;
      quickOpen = false;
      nearbyOpen = false;
      inputText = '';
      historyCursor = -1;
      completions = [];
      compIndex = 0;
      requestAnimationFrame(() => {
        scrollLogBottom();
        inputEl?.focus();
      });
    },
    onHide() {
      up = false;
      quickOpen = false;
      nearbyOpen = false;
      completions = [];
    },
    onUpdate(msg) {
      if (msg.cleared) {
        log = [];
        syncLogScroll();
      }
      if (Array.isArray(msg.append)) {
        appendLines(msg.append);
      }
      if (Array.isArray(msg.history)) {
        history = msg.history;
      }
      if ('selected' in msg) {
        const prevId = selected?.id;
        selected = msg.selected ?? null;
        if (selected?.id !== prevId) {
          stack = [];
          scriptsData = null;
          scriptsLoading = false;
        }
      }
      if ('world' in msg) {
        world = msg.world ?? null;
      }
      if ('pick' in msg) {
        pick = msg.pick ?? null;
      }
      if (Array.isArray(msg.completions)) {
        if ((msg.completeQuery ?? '') === inputText) {
          completions = msg.completions;
          compIndex = 0;
        }
      }
      if ('inspectedForm' in msg) {
        if (msg.inspectedForm) {
          const top = stack[stack.length - 1];
          if (!top || top.id !== msg.inspectedForm.id) {
            stack = [...stack, msg.inspectedForm];
          }
          inspectorOpen = true;
        } else {
          showToast('Form not found');
        }
      }
      if ('scriptsData' in msg) {
        scriptsData = msg.scriptsData ?? null;
        scriptsLoading = false;
      }
      if (Array.isArray(msg.nearby)) {
        nearbyRefs = msg.nearby;
        nearbyLoading = false;
      }
      if (typeof msg.pasted === 'string' && msg.pasted.length) {
        insertPasted(msg.pasted);
      }
      if (typeof msg.toast === 'string' && msg.toast.length) {
        showToast(msg.toast);
      }
    },
    onAction(action) {
      if (!up) return;

      // Active modals own navigation first
      if (quickOpen && quickRef?.handleAction(action)) return;
      if (nearbyOpen && nearbyRef?.handleAction(action)) return;

      if (action === 'secondary') {
        openQuick('All');
        return;
      }
      if (action === 'tertiary') {
        openNearby();
        return;
      }
      if (action === 'previousTab') {
        if (!inspectorOpen) inspectorOpen = true;
        else inspectorRef?.stepTab(-1);
        return;
      }
      if (action === 'nextTab') {
        if (!inspectorOpen) inspectorOpen = true;
        else inspectorRef?.stepTab(1);
        return;
      }
      if (action === 'pageUp') {
        if (logEl) {
          logEl.scrollTop -= 140;
          syncLogScroll();
        }
        return;
      }
      if (action === 'pageDown') {
        if (logEl) {
          logEl.scrollTop += 140;
          syncLogScroll();
        }
        return;
      }
      if (action === 'up') {
        if (inspectorOpen) inspectorRef?.scrollBy(-72);
        return;
      }
      if (action === 'down') {
        if (inspectorOpen) inspectorRef?.scrollBy(72);
        return;
      }
      if (action === 'back') {
        if (completions.length) {
          completions = [];
          return;
        }
        if (stack.length) {
          stack = stack.slice(0, -1);
          scriptsData = null;
          return;
        }
        menu.close();
        return;
      }
      if (action === 'accept') {
        const active = document.activeElement;
        const typing = active && (active.tagName === 'INPUT' || active.tagName === 'TEXTAREA');
        if (!typing) openQuick('All');
      }
    },
  });

  // Hold Escape whenever a sub-layer (modal, autocomplete, drill-down breadcrumb) should be popped first.
  $effect(() => {
    if (!up) return;
    const hold = quickOpen || nearbyOpen || completions.length > 0 || stack.length > 0;
    menu.holdEscape(hold);
  });

  function runCommand(cmd) {
    const trimmed = (cmd ?? '').trim();
    if (!trimmed) return;
    completions = [];
    historyCursor = -1;
    menu.send(`exec|${trimmed}`);
  }

  function runRefCommand(id, cmd) {
    const trimmed = (cmd ?? '').trim();
    if (!id || !trimmed) return;
    completions = [];
    historyCursor = -1;
    menu.send(`refcmd|${id}|${trimmed}`);
  }

  function submitInput() {
    if (!inputText.trim()) return;
    const cmd = inputText;
    inputText = '';
    completions = [];
    historyCursor = -1;
    savedDraft = '';
    runCommand(cmd);
    inputEl?.focus();
  }

  function fillInput(text) {
    inputText = text;
    completions = [];
    requestAnimationFrame(() => {
      inputEl?.focus();
      inputEl?.setSelectionRange(text.length, text.length);
    });
  }

  function insertPasted(text) {
    if (text.includes('\n')) {
      // Multi-line batch paste (ConsolePlusPlus style): execute or join
      inputText = text.replace(/\r?\n/g, '; ');
      showToast('Pasted multi-line commands — press Enter to run');
    } else {
      inputText = inputText + text;
    }
    requestAnimationFrame(() => {
      inputEl?.focus();
    });
  }

  function openQuick(tab = 'All') {
    nearbyOpen = false;
    quickInitialTab = tab;
    quickOpen = true;
  }

  function openNearby() {
    quickOpen = false;
    nearbyOpen = true;
    nearbyLoading = true;
    menu.send('nearby');
  }

  function drillForm(formId) {
    if (!formId) return;
    menu.send(`inspect|form|${formId}`);
  }

  function loadScripts(formId) {
    if (!formId) return;
    scriptsLoading = true;
    menu.send(`inspect|scripts|${formId}`);
  }

  function copyText(text) {
    if (!text) return;
    menu.send(`copy|${text}`);
  }

  function selectRef(id) {
    menu.send(`select|${id}`);
  }

  function onStageClick(e) {
    if (e.target !== e.currentTarget) return;
    if (quickOpen || nearbyOpen) return;
    const nx = e.clientX / Math.max(1, window.innerWidth);
    const ny = e.clientY / Math.max(1, window.innerHeight);
    reticle = { x: e.clientX, y: e.clientY };
    if (reticleTimer) clearTimeout(reticleTimer);
    reticleTimer = setTimeout(() => {
      reticle = null;
    }, 520);
    menu.send(`pick|${nx.toFixed(4)}|${ny.toFixed(4)}`);
  }

  function onStageWheel(e) {
    if (!pick || pick.total <= 1) return;
    e.preventDefault();
    menu.send(`pickcycle|${e.deltaY > 0 ? 1 : -1}`);
  }

  function onInputChange() {
    historyCursor = -1;
    const val = inputText;
    if (val.trim().length > 0 && !val.trimStart().includes(' ')) {
      menu.send(`complete|${val}`);
    } else {
      completions = [];
    }
  }

  function acceptCompletion(comp) {
    if (!comp) return;
    const before = inputText.slice(0, comp.replaceStart);
    inputText = `${before}${comp.name} `;
    completions = [];
    compIndex = 0;
    requestAnimationFrame(() => {
      inputEl?.focus();
    });
  }

  function isCloseKey(e, typingInInput) {
    if (!closeKeys.includes(e.code) || e.ctrlKey || e.altKey || e.metaKey) return false;
    // On layouts such as PT-BR ABNT2, Shift+Backquote types '"' instead of closing the console.
    if (e.shiftKey && typingInInput && inputText.length > 0) return false;
    return true;
  }

  function onInputKeydown(e) {
    if (isCloseKey(e, true)) {
      e.preventDefault();
      menu.close();
      return;
    }
    if (e.ctrlKey && e.code === 'KeyL') {
      e.preventDefault();
      menu.send('clear');
      return;
    }
    if (e.ctrlKey && e.code === 'KeyR') {
      e.preventDefault();
      openQuick('History');
      return;
    }
    if (e.ctrlKey && e.code === 'KeyV') {
      e.preventDefault();
      menu.send('paste');
      return;
    }
    if (e.ctrlKey && e.code === 'KeyC') {
      const sel = window.getSelection()?.toString();
      if (!sel && selected?.id) {
        e.preventDefault();
        copyText(selected.id);
      }
      return;
    }
    if (e.code === 'Tab') {
      e.preventDefault();
      if (completions.length) {
        acceptCompletion(completions[compIndex] ?? completions[0]);
      } else if (inputText.trim()) {
        menu.send(`complete|${inputText}`);
      }
      return;
    }
    if (e.code === 'Enter' || e.code === 'NumpadEnter') {
      e.preventDefault();
      submitInput();
      return;
    }
    if (e.code === 'ArrowUp') {
      e.preventDefault();
      if (completions.length) {
        compIndex = (compIndex - 1 + completions.length) % completions.length;
        return;
      }
      if (!history.length) return;
      if (historyCursor === -1) {
        savedDraft = inputText;
        historyCursor = history.length - 1;
      } else if (historyCursor > 0) {
        historyCursor -= 1;
      }
      inputText = history[historyCursor] ?? '';
      return;
    }
    if (e.code === 'ArrowDown') {
      e.preventDefault();
      if (completions.length) {
        compIndex = (compIndex + 1) % completions.length;
        return;
      }
      if (historyCursor === -1) return;
      if (historyCursor < history.length - 1) {
        historyCursor += 1;
        inputText = history[historyCursor] ?? '';
      } else {
        historyCursor = -1;
        inputText = savedDraft;
      }
      return;
    }
    if (e.code === 'PageUp') {
      e.preventDefault();
      if (logEl) {
        logEl.scrollTop -= 160;
        syncLogScroll();
      }
      return;
    }
    if (e.code === 'PageDown') {
      e.preventDefault();
      if (logEl) {
        logEl.scrollTop += 160;
        syncLogScroll();
      }
      return;
    }
    if (e.code === 'Escape' && completions.length) {
      e.preventDefault();
      e.stopPropagation();
      completions = [];
    }
  }

  function onGlobalKeydown(e) {
    if (!up || e.target === inputEl) return;
    if (isCloseKey(e, false)) {
      e.preventDefault();
      menu.close();
    }
  }

  function onLogWheel(e) {
    if (!logEl) return;
    logEl.scrollTop += Math.sign(e.deltaY) * 60;
    syncLogScroll();
  }

  function onLogSeek(top) {
    if (!logEl) return;
    logEl.scrollTop = top * logEl.scrollHeight;
    syncLogScroll();
  }

  function copyFullLog() {
    const text = log.map((l) => (l.kind === 'cmd' ? `> ${l.text}` : l.text)).join('\n');
    if (text) copyText(text);
    else showToast('Terminal log is empty');
  }

  const promptLabel = $derived(selected ? selected.id : 'skyrim');

  const hints = $derived([
    { action: 'secondary', label: 'Quick Cmds', keys: ['Ctrl+R'], onpick: () => openQuick('All') },
    { action: 'tertiary', label: 'Nearby Refs', keys: [], onpick: () => openNearby() },
    { action: ['previousTab', 'nextTab'], label: 'Inspector Tab', keys: [], onpick: () => inspectorRef?.stepTab(1) },
    { action: ['pageUp', 'pageDown'], label: 'Scroll Log', keys: ['PgUp', 'PgDn'] },
    { action: 'back', label: stack.length ? 'Back' : 'Close', keys: ['~', 'Esc'], onpick: () => (stack.length ? (stack = stack.slice(0, -1)) : menu.close()) },
  ]);
</script>

<svelte:window onkeydown={onGlobalKeydown} />

{#if up}
  <div class="console-root" class:inspector-open={inspectorOpen}>
    <!-- Transparent 3D world click-to-pick region -->
    <div class="pick-stage" role="presentation" onclick={onStageClick} onwheel={onStageWheel}>
      <!-- Floating top-left target ribbon -->
      <div class="target-ribbon" role="presentation" onclick={(e) => e.stopPropagation()}>
        <span class="pulse-dot" class:live={!!selected}></span>
        {#if selected}
          <span class="tgt-name">{selected.name}</span>
          <button type="button" class="tgt-id" onclick={() => copyText(selected.id)} title="Copy Ref FormID">
            {selected.id}
          </button>
          {#if selected.lastModifiedBy}
            <span class="tgt-mod">{selected.lastModifiedBy}</span>
          {/if}
          {#if pick && pick.total > 1}
            <span class="hit-cycle">
              <button type="button" class="cycle-btn" onclick={() => menu.send('pickcycle|-1')} title="Previous overlapping ref">◀</button>
              <span>{pick.index}/{pick.total}</span>
              <button type="button" class="cycle-btn" onclick={() => menu.send('pickcycle|1')} title="Next overlapping ref">▶</button>
            </span>
          {/if}
        {:else}
          <span class="tgt-none">Click world to pick a reference</span>
        {/if}

        <span class="ribbon-sep"></span>
        <button type="button" class="rib-btn" onclick={() => selectRef('player')}>Player</button>
        <button type="button" class="rib-btn" onclick={openNearby}>Nearby</button>
        {#if selected}
          <button type="button" class="rib-btn" onclick={() => selectRef('clear')}>Unselect</button>
        {/if}
        {#if !inspectorOpen}
          <button type="button" class="rib-btn accent" onclick={() => (inspectorOpen = true)}>◂ Inspector</button>
        {/if}
      </div>

      {#if reticle}
        <div class="reticle" style:left="{reticle.x}px" style:top="{reticle.y}px"></div>
      {/if}
    </div>

    <!-- Bottom Console Terminal -->
    <section class="terminal" aria-label="Console Terminal" role="presentation" onclick={(e) => e.stopPropagation()}>
      <img class="win-corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
      <img class="win-corner far" src="{artBase()}icons/corner.png" alt="" draggable="false" />
      <div class="term-crown" aria-hidden="true"></div>
      <div class="term-foot" aria-hidden="true"></div>
      <div class="term-ticks-top" aria-hidden="true"></div>
      <div class="term-ticks-bot" aria-hidden="true"></div>

      <header class="term-bar">
        <div class="term-brand">
          <span class="term-led"></span>
          <span class="term-title">LODESTAR // TERMINAL</span>
          <span class="term-ctx">
            {#if selected}
              PRID {selected.id} · {selected.name}
            {:else}
              GLOBAL CONTEXT
            {/if}
          </span>
        </div>

        <div class="term-tools">
          <button type="button" class="tool-btn accent" onclick={() => openQuick('All')}>Quick Cmds</button>
          <button type="button" class="tool-btn" onclick={() => openQuick('History')}>History ({history.length})</button>
          <button type="button" class="tool-btn" onclick={openNearby}>Nearby</button>
          <button type="button" class="tool-btn" onclick={() => menu.send('paste')} title="Paste from clipboard (Ctrl+V)">Paste</button>
          <button type="button" class="tool-btn" onclick={copyFullLog} title="Copy console log to clipboard">Copy Log</button>
          <button type="button" class="tool-btn" onclick={() => menu.send('clear')} title="Clear terminal (Ctrl+L)">Clear</button>
          <button type="button" class="tool-btn" onclick={() => (inspectorOpen = !inspectorOpen)}>
            {inspectorOpen ? 'Hide Inspector' : 'Inspector'}
          </button>
        </div>
      </header>

      <div class="log-wrap">
        <div class="log" bind:this={logEl} onwheel={onLogWheel}>
          {#if !log.length}
            <div class="welcome">
              <span class="w-prompt">›</span>
              <span>Lodestar Console ready — type a command, click the 3D world to inspect, or open Quick Cmds.</span>
            </div>
          {:else}
            {#each log as line (line._id)}
              <div class="line {line.kind}">
                {#if line.kind === 'cmd'}
                  <button type="button" class="cmd-echo" onclick={() => fillInput(line.text)} title="Click to reuse command">
                    <span class="echo-chevron">›</span>
                    <span>{line.text}</span>
                  </button>
                {:else}
                  <span class="line-text">{line.text}</span>
                  {#if line.formId}
                    <button
                      type="button"
                      class="fid-link"
                      onclick={() => drillForm(line.formId)}
                      title="Inspect FormID {line.formId}"
                    >
                      Inspect {line.formId}
                    </button>
                  {/if}
                {/if}
              </div>
            {/each}
          {/if}
        </div>
        {#if logWin}
          <Scrollbar top={logWin.top} size={logWin.size} onseek={onLogSeek} />
        {/if}
      </div>

      <!-- Autocomplete Popup -->
      {#if completions.length > 0}
        <div class="comp-pop" role="listbox" aria-label="Command completions">
          {#each completions as c, idx}
            <button
              type="button"
              class="comp-row"
              class:selected={idx === compIndex}
              onmouseenter={() => (compIndex = idx)}
              onclick={() => acceptCompletion(c)}
            >
              <span class="comp-name">{c.name}</span>
              {#if c.shortName}
                <span class="comp-short">({c.shortName})</span>
              {/if}
              {#if c.params}
                <span class="comp-params">{c.params}</span>
              {/if}
              {#if c.help}
                <span class="comp-help">{c.help}</span>
              {/if}
            </button>
          {/each}
        </div>
      {/if}

      <form class="input-bar" onsubmit={(e) => { e.preventDefault(); submitInput(); }}>
        <span class="prompt">{promptLabel}›</span>
        <input
          bind:this={inputEl}
          type="text"
          class="cmd-input"
          autocomplete="off"
          spellcheck="false"
          placeholder="Type command (Tab to complete, ; to chain, Up/Down for history)..."
          bind:value={inputText}
          oninput={onInputChange}
          onkeydown={onInputKeydown}
        />
        <button type="submit" class="run-btn">RUN</button>
      </form>
    </section>

    <!-- Docked Right-Hand Inspector Drawer -->
    {#if inspectorOpen}
      <div class="inspector-dock" role="presentation" onclick={(e) => e.stopPropagation()}>
        <InspectorPane
          bind:this={inspectorRef}
          {selected}
          {world}
          {stack}
          {scriptsData}
          {scriptsLoading}
          onDrillForm={drillForm}
          onPopStack={() => { stack = stack.slice(0, -1); scriptsData = null; }}
          onLoadScripts={loadScripts}
          onCopy={copyText}
          onRun={runCommand}
          onRunRef={runRefCommand}
          onSelectRef={selectRef}
          onCollapse={() => (inspectorOpen = false)}
        />
      </div>
    {/if}

    <!-- Bottom HintBar -->
    <div class="hint-dock">
      <HintBar {hints} {bound} />
    </div>

    <!-- Modals -->
    {#if quickOpen}
      <QuickPalette
        bind:this={quickRef}
        {quick}
        {history}
        hasRef={!!selected}
        initialTab={quickInitialTab}
        onRun={runCommand}
        onFill={fillInput}
        onClose={() => { quickOpen = false; inputEl?.focus(); }}
      />
    {/if}

    {#if nearbyOpen}
      <NearbyPicker
        bind:this={nearbyRef}
        refs={nearbyRefs}
        loading={nearbyLoading}
        selectedId={selected?.id ?? ''}
        onPick={selectRef}
        onRefresh={() => { nearbyLoading = true; menu.send('nearby'); }}
        onClose={() => { nearbyOpen = false; inputEl?.focus(); }}
      />
    {/if}

    {#if toast}
      <div class="toast" role="status">{toast}</div>
    {/if}
  </div>
{/if}

<style>
  :global(html, body) {
    margin: 0;
    padding: 0;
    width: 100%;
    height: 100%;
    overflow: hidden;
    background: transparent;
    user-select: none;
  }

  .console-root {
    --insp-w: calc(var(--uf) * 480);
    --term-h: calc(var(--uf) * 410);
    --hint-h: calc(var(--uf) * 56);
    --pad: calc(var(--uf) * 20);
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    font-family: var(--ls-font);
    color: var(--ls-ink);
  }

  /* Open transparent 3D pick viewport */
  .pick-stage {
    position: fixed;
    top: 0;
    left: 0;
    right: 0;
    bottom: calc(var(--term-h) + var(--hint-h) + var(--uf) * 18);
    z-index: 1;
    cursor: crosshair;
  }

  .console-root.inspector-open .pick-stage {
    right: calc(var(--insp-w) + var(--pad) + var(--uf) * 12);
  }

  .target-ribbon {
    position: absolute;
    top: var(--pad);
    left: var(--pad);
    display: inline-flex;
    align-items: center;
    max-width: calc(100% - var(--pad) * 2);
    padding: calc(var(--u) * 7) calc(var(--u) * 12);
    background: var(--ls-term-plate);
    border: 0;
    border-radius: var(--ls-radius);
    box-shadow: var(--ls-elevation);
    cursor: default;
    animation: ls-rise var(--ls-t2) var(--ls-ease-out) both;
  }

  :global(html[data-theme="frost"]) .target-ribbon {
    background:
      var(--lsfr-edge-top) left top / 100% 1px no-repeat,
      var(--lsfr-edge-side) left top / 1px 100% no-repeat,
      var(--ls-term-plate);
  }

  :global(html[data-theme="regal"]) .target-ribbon {
    background:
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .24) 20%, rgba(var(--ls-ink-rgb), .85) 50%, rgba(var(--ls-ink-rgb), .24) 80%, rgba(var(--ls-ink-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .2) 50%, rgba(var(--ls-ink-rgb), 0)) left bottom / 100% 1px no-repeat,
      var(--ls-term-plate);
  }

  :global(html[data-theme="ostim"]) .target-ribbon {
    background:
      linear-gradient(90deg, rgba(119, 158, 203, .38), rgba(255, 182, 193, .82) 50%, rgba(119, 158, 203, .38)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(119, 158, 203, .28), rgba(255, 182, 193, .36) 50%, rgba(119, 158, 203, .28)) left bottom / 100% 1px no-repeat,
      var(--ls-term-plate);
  }

  .pulse-dot {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    border-radius: 50%;
    margin-right: calc(var(--u) * 9);
    background: var(--ls-term-dim);
  }

  .pulse-dot.live {
    background: var(--ls-term-accent);
    box-shadow: 0 0 calc(var(--u) * 8) var(--ls-term-glow);
  }

  :global(html[data-theme="frost"]) .pulse-dot {
    width: calc(var(--u) * 2);
    height: calc(var(--u) * 12);
    border-radius: 0;
  }

  :global(html[data-theme="frost"]) .pulse-dot.live {
    background: var(--lsfr-mark);
    box-shadow: var(--lsfr-mark-glow);
  }

  :global(html[data-theme="obsidian"]) .pulse-dot {
    width: calc(var(--u) * 10);
    height: 2px;
    border-radius: 0;
  }

  .tgt-name {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 16);
    font-weight: 500;
    color: var(--ls-ink);
    margin-right: calc(var(--u) * 8);
    white-space: nowrap;
  }

  .tgt-id {
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-formid);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    padding: calc(var(--u) * 2) calc(var(--u) * 7);
    margin-right: calc(var(--u) * 8);
    cursor: pointer;
  }

  .tgt-id:hover {
    border-color: var(--ls-term-accent);
  }

  .tgt-mod {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    color: var(--ls-term-accent);
    margin-right: calc(var(--u) * 8);
    white-space: nowrap;
  }

  .tgt-none {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-dim);
    margin-right: calc(var(--u) * 6);
  }

  .hit-cycle {
    display: inline-flex;
    align-items: center;
    margin-right: calc(var(--u) * 8);
    padding: calc(var(--u) * 1) calc(var(--u) * 5);
    border: 1px solid var(--ls-term-border);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-term-accent-rgb), .12);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    color: var(--ls-term-accent);
  }

  .cycle-btn {
    border: 0;
    background: transparent;
    color: var(--ls-term-accent);
    padding: 0 calc(var(--u) * 4);
    cursor: pointer;
  }

  .ribbon-sep {
    width: 1px;
    height: calc(var(--u) * 16);
    background: var(--ls-term-border-soft);
    margin: 0 calc(var(--u) * 8) 0 calc(var(--u) * 2);
  }

  .rib-btn {
    margin-left: calc(var(--u) * 5);
    padding: calc(var(--u) * 3) calc(var(--u) * 9);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-raised);
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .rib-btn:hover,
  .rib-btn.accent {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  .reticle {
    position: fixed;
    width: calc(var(--u) * 30);
    height: calc(var(--u) * 30);
    margin: calc(var(--u) * -15) 0 0 calc(var(--u) * -15);
    border: 2px solid var(--ls-term-accent);
    border-radius: 50%;
    box-shadow: 0 0 calc(var(--u) * 14) var(--ls-term-accent);
    pointer-events: none;
    animation: reticle-ping .48s var(--ls-ease-out) forwards;
  }

  @keyframes reticle-ping {
    from { opacity: 1; transform: scale(.55); }
    to { opacity: 0; transform: scale(1.45); }
  }

  /* Bottom Theme-Matched Console Window */
  .terminal {
    position: fixed;
    left: var(--pad);
    right: var(--pad);
    bottom: calc(var(--hint-h) + var(--uf) * 16);
    height: var(--term-h);
    z-index: 10;
    display: flex;
    flex-direction: column;
    background: var(--ls-term-plate);
    border: 0;
    border-radius: var(--ls-radius);
    box-shadow: var(--ls-elevation-high);
    overflow: visible;
    animation: ls-rise var(--ls-t2) var(--ls-ease-out) both;
  }

  .console-root.inspector-open .terminal {
    right: calc(var(--insp-w) + var(--pad) + var(--uf) * 14);
  }

  /* Default Lodestar corner knots (hidden on Regal, Obsidian, and Frost) */
  .win-corner {
    position: absolute;
    top: calc(var(--uf) * -7);
    left: calc(var(--uf) * -7);
    width: calc(var(--uf) * 48);
    height: calc(var(--uf) * 48);
    pointer-events: none;
    z-index: 4;
  }

  .win-corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -7);
    bottom: calc(var(--uf) * -7);
    transform: rotate(180deg);
  }

  :global(html[data-theme="regal"]) .win-corner,
  :global(html[data-theme="obsidian"]) .win-corner,
  :global(html[data-theme="frost"]) .win-corner,
  :global(html[data-theme="ostim"]) .win-corner {
    display: none;
  }

  .term-crown {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    z-index: 3;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, .56), rgba(169, 212, 245, .28) 45%, rgba(255, 255, 255, .08));
    pointer-events: none;
  }

  .term-foot {
    display: none;
    position: absolute;
    bottom: 0;
    left: 0;
    right: 0;
    z-index: 3;
    height: 1px;
    pointer-events: none;
  }

  .term-ticks-top,
  .term-ticks-bot {
    display: none;
    position: absolute;
    left: calc(var(--uf) * 5);
    right: calc(var(--uf) * 5);
    height: calc(var(--uf) * 16);
    pointer-events: none;
    z-index: 3;
  }

  /* Regal: double ivory crown with glowing silver studs & faint foot rule */
  :global(html[data-theme="regal"]) .term-crown {
    height: calc(var(--u) * 6 + 1px);
    background:
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .22) 20%, rgba(var(--ls-ink-rgb), .95) 50%, rgba(var(--ls-ink-rgb), .22) 80%, rgba(var(--ls-ink-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0) 34%, rgba(var(--ls-ink-rgb), .3) 34%, rgba(var(--ls-ink-rgb), .42) 50%, rgba(var(--ls-ink-rgb), .3) 66%, rgba(var(--ls-ink-rgb), 0) 66%) left bottom / 100% 1px no-repeat;
  }

  :global(html[data-theme="regal"]) .term-foot {
    display: block;
    background: linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .09) 25%, rgba(var(--ls-ink-rgb), .22) 50%, rgba(var(--ls-ink-rgb), .09) 75%, rgba(var(--ls-ink-rgb), 0));
  }

  :global(html[data-theme="regal"]) .terminal::before,
  :global(html[data-theme="regal"]) .terminal::after {
    content: '';
    position: absolute;
    top: calc(var(--u) * 6 - 2px);
    left: 34%;
    width: 5px;
    height: 5px;
    margin-left: -2px;
    border-radius: 50%;
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--lsreg-silver-rgb), .9);
    pointer-events: none;
    z-index: 4;
  }

  :global(html[data-theme="regal"]) .terminal::after {
    left: 66%;
    margin-left: -3px;
  }

  /* Obsidian: crisp white architectural corner L-ticks */
  :global(html[data-theme="obsidian"]) .term-crown {
    display: none;
  }

  :global(html[data-theme="obsidian"]) .term-ticks-top {
    display: block;
    top: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left top / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right top / 1px 100% no-repeat;
  }

  :global(html[data-theme="obsidian"]) .term-ticks-bot {
    display: block;
    bottom: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left bottom / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right bottom / 1px 100% no-repeat;
  }

  /* Frost: open glass frame (top hairline fading right, left hairline fading down) */
  :global(html[data-theme="frost"]) .term-crown {
    height: 1px;
    background: var(--lsfr-edge-top);
  }

  :global(html[data-theme="frost"]) .terminal::before {
    content: '';
    position: absolute;
    top: 0;
    left: 0;
    bottom: 0;
    width: 1px;
    background: var(--lsfr-edge-side);
    pointer-events: none;
    z-index: 3;
  }

  /* OStim: stepped Art-Deco twilight-blue & rose-blush corner clasps + corner jewels */
  :global(html[data-theme="ostim"]) .term-crown,
  :global(html[data-theme="ostim"]) .term-foot {
    display: block;
    height: calc(var(--uf) * 26);
  }

  :global(html[data-theme="ostim"]) .term-crown {
    background: var(--lsos-clasp-top);
  }

  :global(html[data-theme="ostim"]) .term-foot {
    background: var(--lsos-clasp-bot);
  }

  :global(html[data-theme="ostim"]) .term-crown::before,
  :global(html[data-theme="ostim"]) .term-crown::after,
  :global(html[data-theme="ostim"]) .term-foot::before,
  :global(html[data-theme="ostim"]) .term-foot::after {
    content: '';
    position: absolute;
    width: 4px;
    height: 4px;
    background: var(--lsos-pink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--lsos-pink-rgb), .9);
    pointer-events: none;
  }

  :global(html[data-theme="ostim"]) .term-crown::before { top: calc(var(--uf) * 7); left: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .term-crown::after { top: calc(var(--uf) * 7); right: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .term-foot::before { bottom: calc(var(--uf) * 7); left: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .term-foot::after { bottom: calc(var(--uf) * 7); right: calc(var(--uf) * 7); }

  .term-bar {
    position: relative;
    z-index: 2;
    flex: none;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: calc(var(--u) * 12) calc(var(--u) * 20) calc(var(--u) * 10);
    background: var(--ls-term-bg-head);
    border-bottom: 1px solid var(--ls-term-border-soft);
  }

  :global(html[data-theme="regal"]) .term-bar {
    padding-top: calc(var(--u) * 15);
  }

  :global(html[data-theme="ostim"]) .term-bar {
    padding: calc(var(--u) * 16) calc(var(--u) * 24) calc(var(--u) * 10);
  }

  :global(html[data-theme="ostim"]) .input-bar {
    padding: calc(var(--u) * 10) calc(var(--u) * 24) calc(var(--u) * 15);
  }

  .term-brand {
    display: flex;
    align-items: center;
    min-width: 0;
  }

  .term-led {
    flex: none;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-right: calc(var(--u) * 10);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-term-glow);
  }

  :global(html[data-theme="regal"]) .term-led {
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    box-sizing: border-box;
    border: 1px solid rgba(var(--ls-ink-rgb), .9);
    border-radius: 50%;
    background: var(--ls-canvas);
    transform: none;
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--lsreg-silver-rgb), .7);
  }

  :global(html[data-theme="obsidian"]) .term-led {
    width: calc(var(--u) * 14);
    height: 2px;
    transform: none;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(255, 255, 255, .55);
  }

  :global(html[data-theme="frost"]) .term-led {
    width: calc(var(--u) * 2);
    height: calc(var(--u) * 13);
    transform: none;
    background: var(--lsfr-mark);
    box-shadow: var(--lsfr-mark-glow);
  }

  :global(html[data-theme="ostim"]) .term-led {
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    box-sizing: border-box;
    border: 1px solid var(--lsos-pink);
    background: var(--ls-canvas);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--lsos-pink-rgb), .85);
  }

  .term-title {
    flex: none;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 14);
    font-weight: 600;
    letter-spacing: .16em;
    color: var(--ls-ink);
    margin-right: calc(var(--u) * 12);
  }

  :global(html[data-theme="regal"]) .term-title {
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--lsreg-silver-rgb), .42), 0 1px 2px rgba(0, 0, 0, .8);
  }

  :global(html[data-theme="ostim"]) .term-title {
    font-size: calc(var(--u) * 17);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--lsos-pink-rgb), .42), 0 1px 2px rgba(0, 0, 0, .85);
  }

  .term-ctx {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    color: var(--ls-term-dim);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .term-tools {
    flex: none;
    display: flex;
    align-items: center;
  }

  .tool-btn {
    margin-left: calc(var(--u) * 5);
    padding: calc(var(--u) * 4) calc(var(--u) * 9);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .tool-btn:hover {
    color: var(--ls-term-fg);
    border-color: var(--ls-term-border);
  }

  .tool-btn.accent {
    color: var(--ls-term-accent);
    border-color: var(--ls-term-border);
    background: rgba(var(--ls-term-accent-rgb), .12);
  }

  .log-wrap {
    position: relative;
    z-index: 2;
    flex: 1;
    min-height: 0;
    display: flex;
    padding: calc(var(--u) * 8) calc(var(--u) * 6) calc(var(--u) * 8) calc(var(--u) * 14);
    background: var(--ls-term-bg-deep);
  }

  .log {
    flex: 1;
    min-height: 0;
    overflow: hidden;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 14);
    line-height: 1.5;
    padding-right: calc(var(--u) * 8);
    user-select: text;
  }

  .welcome {
    color: var(--ls-term-dim);
    padding: calc(var(--u) * 4) 0;
  }

  .w-prompt {
    color: var(--ls-term-prompt);
    margin-right: calc(var(--u) * 8);
  }

  .line {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    padding: calc(var(--u) * 1.5) 0;
    word-break: break-word;
  }

  .line.out { color: var(--ls-term-fg); }
  .line.header { color: var(--ls-term-accent-2); font-weight: 600; margin-top: calc(var(--u) * 4); }
  .line.warn { color: var(--ls-term-warn); }
  .line.error { color: var(--ls-term-error); }

  .cmd-echo {
    display: inline-flex;
    align-items: baseline;
    padding: calc(var(--u) * 2) 0;
    border: 0;
    background: transparent;
    color: var(--ls-term-prompt);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 14);
    font-weight: 500;
    cursor: pointer;
    text-align: left;
  }

  .cmd-echo:hover {
    text-decoration: underline;
  }

  .echo-chevron {
    margin-right: calc(var(--u) * 8);
    color: var(--ls-term-accent);
  }

  .line-text {
    flex: 1;
    white-space: pre-wrap;
  }

  .fid-link {
    flex: none;
    margin-left: calc(var(--u) * 10);
    padding: calc(var(--u) * 1) calc(var(--u) * 7);
    border: 1px solid rgba(var(--ls-term-accent-2-rgb), .38);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-term-accent-2-rgb), .08);
    color: var(--ls-term-formid);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .fid-link:hover {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  /* Autocomplete Popup */
  .comp-pop {
    position: relative;
    z-index: 5;
    flex: none;
    max-height: calc(var(--u) * 190);
    overflow: hidden;
    background: var(--ls-term-bg-raised);
    border-top: 1px solid var(--ls-term-border);
    padding: calc(var(--u) * 4) calc(var(--u) * 8);
  }

  .comp-row {
    display: flex;
    align-items: baseline;
    width: 100%;
    text-align: left;
    padding: calc(var(--u) * 4) calc(var(--u) * 8);
    border: 0;
    border-left: 2px solid transparent;
    background: transparent;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    cursor: pointer;
  }

  .comp-row.selected {
    background: var(--ls-wash);
    border-left-color: var(--ls-term-accent);
  }

  .comp-name {
    color: var(--ls-term-prompt);
    font-weight: 600;
    margin-right: calc(var(--u) * 6);
  }

  .comp-short {
    color: var(--ls-term-accent-2);
    margin-right: calc(var(--u) * 10);
  }

  .comp-params {
    color: var(--ls-term-fg);
    margin-right: calc(var(--u) * 12);
  }

  .comp-help {
    color: var(--ls-term-dim);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  /* Command Input Line */
  .input-bar {
    position: relative;
    z-index: 2;
    flex: none;
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 10) calc(var(--u) * 20) calc(var(--u) * 12);
    background: var(--ls-term-bg-raised);
    border-top: 1px solid var(--ls-term-border-soft);
  }

  .prompt {
    flex: none;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 15);
    font-weight: 600;
    color: var(--ls-term-prompt);
    margin-right: calc(var(--u) * 10);
    text-shadow: 0 0 calc(var(--u) * 10) var(--ls-term-glow);
  }

  .cmd-input {
    flex: 1;
    border: 0;
    outline: none;
    background: transparent;
    color: var(--ls-ink);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 15);
    caret-color: var(--ls-term-accent);
    user-select: text;
  }

  .cmd-input::placeholder {
    color: var(--ls-term-dim);
    opacity: .72;
  }

  .run-btn {
    flex: none;
    margin-left: calc(var(--u) * 10);
    padding: calc(var(--u) * 5) calc(var(--u) * 14);
    border: 1px solid var(--ls-term-accent);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-term-accent-rgb), .18);
    color: var(--ls-term-accent);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    font-weight: 600;
    letter-spacing: .12em;
    cursor: pointer;
  }

  .run-btn:hover {
    background: var(--ls-term-accent);
    color: var(--ls-term-btn-ink);
  }

  /* Docked Right-Hand Inspector */
  .inspector-dock {
    position: fixed;
    top: var(--pad);
    right: var(--pad);
    bottom: calc(var(--hint-h) + var(--uf) * 16);
    width: var(--insp-w);
    z-index: 10;
    animation: ls-rise var(--ls-t2) var(--ls-ease-out) both;
  }

  /* Bottom HintBar */
  .hint-dock {
    position: fixed;
    left: var(--pad);
    right: var(--pad);
    bottom: 0;
    height: var(--hint-h);
    z-index: 10;
    display: flex;
    align-items: flex-end;
  }

  .toast {
    position: fixed;
    top: var(--pad);
    left: 50%;
    transform: translateX(-50%);
    z-index: 60;
    padding: calc(var(--u) * 8) calc(var(--u) * 18);
    background: var(--ls-term-bg-raised);
    border: 1px solid var(--ls-term-accent);
    border-radius: var(--ls-radius);
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 18) var(--ls-term-glow);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-accent);
    pointer-events: none;
    animation: ls-pop var(--ls-t1) var(--ls-ease-out) both;
  }
</style>
