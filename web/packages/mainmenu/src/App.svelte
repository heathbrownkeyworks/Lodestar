<script>
  // The main menu: the game's entries in a plate at the right, the save Continue loads in one at the left,
  // and the game's own scene (its logo in the smoke) left open between them. Load puts the list of saves over
  // the left and the middle. docs/contracts/mainmenu.md has every message.
  //
  // The state the page is shown: { entries: [{ id, text, disabled, game }], last, version, resumed, mayLoad }.
  // `last` is the save Continue loads, as a row of the list of saves, or null. `resumed`: the page stepped
  // aside for something of the game's and is back where the player left it. The game sends `entries`, `last`
  // and `version` again, on 'update', when it has set its menu up anew or a save is gone.
  // The page says 'continue', 'new' and 'quit' after a yes, and 'game|<id>' for an entry that is a menu of the
  // game's own. The list of saves is the Journal's, message for message (System.svelte): 'saves|load',
  // 'characters', 'character|<row>', 'character|all', 'list', 'detail|<row>', 'ask|<row>' then 'load|<row>'
  // or 'noload', 'delete|<row>', 'stop'.
  // Nothing here closes the menu: only the game does. Everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu, keyLabel, padLabel, Filter } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import SaveCard from '@lodestar/ui/SaveCard.svelte';
  import { keptBy } from '@lodestar/ui/Saves.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Atmosphere from './Atmosphere.svelte';
  import LoadPanel from './LoadPanel.svelte';

  // The page's words and painted icon for the entries it knows. Any other entry shows the game's words.
  const labels = { continue: 'Continue', new: 'New', load: 'Load', creations: 'Creations', credits: 'Credits', quit: 'Quit' };
  const arts = { continue: 'lodestar', new: 'character', load: 'load', creations: 'mods', credits: 'note', quit: 'quit' };
  const rowTall = 68; // an entry's row, in units

  // The key that shows the characters in place of the saves. The pad's is 'tertiary' (Y).
  const charactersKey = 'KeyT';
  // The key that deletes the selected save, after a yes. The pad's is 'secondary' (X).
  const deleteKey = 'KeyX';

  let up = $state(false);
  let hasSession = false;
  let keys = $state({});
  let entries = $state([]);
  let last = $state(null);
  let version = $state('');
  let atmosphere = $state(true);
  let nativeAtmosphere = $state(false);
  let warnings = $state.raw([]);
  let warningsDismissed = $state(false);
  let yielded = $state(false);
  let at = $state(0); // the selected entry
  let view = $state('main'); // 'main' or 'saves'
  let characterList = $state(null); // { total, selected, items: [{ id, text, count? }] }
  let selectedChar = $state('all'); // numeric character ID or 'all'
  let focusPane = $state('saves'); // 'characters' or 'saves'
  let charCursor = $state(0); // 0 = All Characters, 1..N = characterList.items[i-1]
  let rows = $state(null); // the game's rows; null while the game has yet to answer
  let rowAt = $state(0); // the selected row, of those shown
  let read = $state({ processed: 0, total: 0 }); // the saves the game has read so far, and those there are
  let ask = $state(null); // the question up: { yes(), no() }
  let askAt = $state(0); // 0 is Yes
  let busy = $state(''); // what the page waits for the game to do
  let forget = false; // leaving the wait tells the game to forget the save it was asked about
  // What the dialog says: the question ({ art, text, about }) or the wait ({ wait }) put up last. It stays
  // while the dialog sinks.
  let over = $state({});
  let started = $state(0); // counts the menus begun: the last one's dialog is not the new one's
  let list = $state(); // the saves: LoadPanel.svelte
  let menu;

  // Typing narrows the saves to those whose name holds what was typed. rowAt stays a place among them all.
  const filter = new Filter({ armed: () => up && view === 'saves' && focusPane === 'saves' && !ask && !busy, onchange: refilter });
  const visible = $derived(keptBy(filter, rows, false));
  const row = $derived(visible.includes(rowAt) ? rows?.[rowAt] : undefined);

  function charIndexOf(idOrAll, listObj = characterList) {
    if (idOrAll === 'all' || !listObj?.items?.length) return 0;
    const found = listObj.items.findIndex((c) => c.id === idOrAll);
    return found >= 0 ? found + 1 : 0;
  }

  // The selected save stays selected while it is left, and the first that is left is selected when not.
  function refilter() {
    if (!visible.includes(rowAt) && visible.length) rowAt = visible[0];
  }

  const nameOf = (entry) => labels[entry.id] ?? (entry.text?.trim() ? entry.text : entry.id);
  const placeOf = (save) => (save?.text?.trim() ? save.text : 'Unnamed');

  function onShow(state, bound) {
    keys = bound;
    entries = state.entries ?? [];
    last = state.last ?? null;
    version = state.version ?? '';
    if (typeof state.atmosphere === 'boolean') atmosphere = state.atmosphere;
    if (typeof state.nativeAtmosphere === 'boolean') nativeAtmosphere = state.nativeAtmosphere;
    warnings = Array.isArray(state.warnings) ? state.warnings : [];
    yielded = false;
    // Escape and the pad's B are the page's: they leave a question or the list, and never the menu.
    menu.holdEscape(true);
    if (state.resumed && hasSession) {
      // Back from under something of the game's: what the page waited for has happened or will not.
      up = true;
      busy = '';
      at = Math.min(at, Math.max(0, entries.length - 1));
      if (view === 'saves') menu.send('list');
      if (state.mayLoad >= 0 && view === 'saves') askLoad(state.mayLoad);
      return;
    }
    up = true;
    hasSession = true;
    view = 'main';
    at = Math.max(0, entries.findIndex((entry) => !entry.disabled));
    characterList = null;
    selectedChar = 'all';
    focusPane = 'saves';
    charCursor = 0;
    rows = null;
    ask = null;
    busy = '';
    started += 1;
  }

  function onUpdate(message) {
    // The game has set its menu up anew, or a save is gone: the entries, the save Continue loads and the
    // version, each as it is now. The light stays on the entry it was on while that entry can be chosen.
    if (message.entries) {
      const was = entries[at]?.id;
      entries = message.entries;
      const same = entries.findIndex((entry) => entry.id === was && !entry.disabled);
      at = same >= 0 ? same : Math.max(0, entries.findIndex((entry) => !entry.disabled));
    }
    if (message.last !== undefined) last = message.last;
    if (message.version !== undefined) version = message.version;
    if (typeof message.atmosphere === 'boolean') atmosphere = message.atmosphere;
    if (typeof message.nativeAtmosphere === 'boolean') nativeAtmosphere = message.nativeAtmosphere;
    if (Array.isArray(message.warnings)) warnings = message.warnings;
    if (typeof message.yielded === 'boolean') yielded = message.yielded;
    if (message.characterList && view === 'saves') {
      characterList = message.characterList;
      selectedChar = message.characterList.selected ?? 'all';
      charCursor = charIndexOf(selectedChar, characterList);
    }
    if (message.saves && view === 'saves') {
      const s = message.saves;
      if (!s.characters) {
        rows = [...(s.from ? (rows ?? []).slice(0, s.from) : []), ...s.rows];
        read = { processed: s.processed, total: s.total };
        rowAt = Math.min(rowAt, Math.max(0, rows.length - 1));
      }
    }
    // The game has read a save: the row is the one asked about last, and is that save's when it has more
    // than its name.
    const d = message.detail;
    if (d && view === 'saves' && rows?.[d.row]?.text === d.text && (d.name !== undefined || d.corrupt || d.obsolete)) {
      Object.assign(rows[d.row], d, { detailed: true, shot: message.shot });
    }
    // The game read of a save what its file's name does not say: what the names told is dropped.
    if (message.fileless) rows?.forEach((r) => delete r.file);
    if (message.mayLoad >= 0 && view === 'saves' && !ask) {
      busy = '';
      askLoad(message.mayLoad);
    }
    if (message.idle) busy = '';
  }

  // `art` is the painted icon the dialog carries: 'warning' is for what cannot be undone.
  function question(art, text, about, yes, no) {
    ask = { yes, no };
    askAt = 0;
    over = { art, text, about: about ?? '' };
  }

  function answer(yes) {
    const asked = ask;
    ask = null;
    (yes ? asked.yes : asked.no)?.();
  }

  // `forgets`: leaving the wait tells the game to forget the save it was asked about.
  function wait(what, message, forgets = false) {
    busy = what;
    forget = forgets;
    over = { wait: what };
    menu.send(message);
  }

  const askLoad = (which) =>
    question('load', 'Load this game?', placeOf(rows?.[which]), () => wait('Loading...', `load|${which}`, true), () => menu.send('noload'));

  // Click on a main menu entry: also works while Load (saves) is open, leaving Load first.
  function pickFromList(entry, index) {
    if (!entry || entry.disabled || ask || busy) return;
    if (view === 'saves') {
      if (entry.id === 'load') return;
      leaveSaves();
    }
    at = index;
    pick(entry);
  }

  // Accept on an entry.
  function pick(entry) {
    if (!entry || entry.disabled || ask || busy) return;
    if (entry.game) {
      menu.send(`game|${entry.id}`);
    } else if (entry.id === 'continue') {
      question('lodestar', 'Continue from your last saved game?', last ? placeOf(last) : '', () => wait('Loading...', 'continue'));
    } else if (entry.id === 'new') {
      question('character', 'Start a new game?', '', () => wait('Loading...', 'new'));
    } else if (entry.id === 'load') {
      view = 'saves';
      characterList = null;
      selectedChar = 'all';
      focusPane = 'saves';
      charCursor = 0;
      rows = null;
      rowAt = 0;
      filter.clear();
      menu.send('saves|load');
    } else if (entry.id === 'quit') {
      question('quit', 'Quit to desktop?', '', () => wait('Quitting...', 'quit'));
    }
  }

  function selectCharacter(idOrAll) {
    if (ask || busy) return;
    if (idOrAll === selectedChar && rows !== null) {
      focusPane = 'saves';
      return;
    }
    selectedChar = idOrAll;
    charCursor = charIndexOf(idOrAll);
    rows = null;
    rowAt = 0;
    filter.clear();
    focusPane = 'saves';
    menu.send(idOrAll === 'all' ? 'character|all' : `character|id|${idOrAll}`);
  }

  // Accept on a save row: ask the game whether the save may be loaded.
  function choose(i) {
    const chosen = visible.includes(i) ? rows?.[i] : undefined;
    if (!chosen || ask || busy) return;
    rowAt = i;
    wait('Asking the game...', `ask|${i}`, true);
  }

  function toggleCharactersFocus() {
    if (view !== 'saves' || ask || busy) return;
    if (focusPane === 'characters') {
      focusPane = 'saves';
    } else {
      charCursor = charIndexOf(selectedChar);
      focusPane = 'characters';
    }
  }

  function toDelete() {
    const chosen = visible.includes(rowAt) ? rows?.[rowAt] : undefined;
    if (view !== 'saves' || !chosen || ask || busy) return;
    const which = rowAt;
    question('warning', 'Delete this save?', placeOf(chosen), () => wait('Deleting...', `delete|${which}`));
  }

  function leaveSaves() {
    menu.send('stop');
    view = 'main';
    characterList = null;
    selectedChar = 'all';
    focusPane = 'saves';
    charCursor = 0;
    rows = null;
    filter.clear();
  }

  // Release Magelight UI mode so external overlays (Community Shaders, ENB, SkyrimNet, etc.) can open and
  // receive input at the main menu.
  function yieldOverlays() {
    if (!up || view !== 'main' || ask || busy || yielded) return;
    menu.send('yield');
  }

  // Cancel and back leave the question, the wait and the list of saves, in that order. At the entries they do
  // nothing: the game's main menu has no way out but its entries.
  function onAction(action, event) {
    if (!up || yielded) return;
    const leave = (action === 'cancel' || action === 'back') && !event.repeat;
    const by = action === 'up' ? -1 : action === 'down' ? 1 : 0;
    if (ask) {
      if (action === 'left' || action === 'right') askAt = 1 - askAt;
      else if (action === 'accept' && !event.repeat) answer(askAt === 0);
      else if (leave) answer(false);
    } else if (busy) {
      // Never stuck: the game may not answer, or may refuse without a word.
      if (leave) {
        busy = '';
        if (forget) menu.send('noload');
      }
    } else if (view === 'saves') {
      if (focusPane === 'characters') {
        const count = (characterList?.items?.length ?? 0) + 1;
        if (by && count > 0) charCursor = (charCursor + by + count) % count;
        else if (action === 'accept' && !event.repeat) {
          const idOrAll = charCursor === 0 ? 'all' : characterList?.items?.[charCursor - 1]?.id ?? 'all';
          selectCharacter(idOrAll);
        } else if (action === 'right' || leave || (action === 'tertiary' && !event.repeat)) {
          focusPane = 'saves';
        }
      } else {
        if (by) list?.act(action, event);
        else if (action === 'accept' && !event.repeat) choose(rowAt);
        else if (action === 'left' || (action === 'tertiary' && !event.repeat)) toggleCharactersFocus();
        else if (action === 'secondary' && !event.repeat) toDelete();
        else if (action === 'pageUp' || action === 'pageDown') list?.act(action, event);
        else if (leave) leaveSaves();
      }
    } else if (by && entries.length) at = (at + by + entries.length) % entries.length;
    else if (action === 'accept' && !event.repeat) pick(entries[at]);
  }

  // The keys that are this menu's alone: End releases UI mode for external overlays at the main entries; over
  // the list of saves, PageUp/PageDown, the characters key and the delete key.
  function onKey(event) {
    if (!up || ask || busy || yielded) return;
    if (view === 'main') {
      if (!event.repeat && event.code === 'End') yieldOverlays();
      return;
    }
    if (view !== 'saves') return;
    if (focusPane === 'saves' && (event.code === 'PageUp' || event.code === 'PageDown')) {
      list?.act(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    } else if (event.repeat) return;
    else if (event.code === charactersKey) toggleCharactersFocus();
    else if (event.code === deleteKey && focusPane === 'saves') toDelete();
  }

  // Once the selection has rested on a save, the game is asked what it knows of it.
  let detailTimer;
  $effect(() => {
    clearTimeout(detailTimer);
    const rested = up && view === 'saves' && !ask && !busy && visible.includes(rowAt) ? rows?.[rowAt] : null;
    if (!rested || rested.detailed) return;
    const which = rowAt;
    detailTimer = setTimeout(() => menu.send(`detail|${which}`), 150);
    return () => clearTimeout(detailTimer);
  });

  // What the keys do here now, for the bar at the foot. Nothing while the page waits for the game or yielded.
  const hints = $derived.by(() => {
    if (!up || busy || yielded) return [];
    if (ask) {
      return [
        { action: 'accept', label: 'Choose', onpick: () => answer(askAt === 0) },
        { action: 'cancel', label: 'No', onpick: () => answer(false) },
      ];
    }
    if (view === 'saves' && focusPane === 'characters') {
      return [
        {
          action: 'accept',
          label: 'Select',
          onpick: () => selectCharacter(charCursor === 0 ? 'all' : characterList?.items?.[charCursor - 1]?.id ?? 'all'),
        },
        { action: 'cancel', label: 'Back', onpick: () => (focusPane = 'saves') },
      ];
    }
    if (view === 'saves' && filter.typing) return filter.hints();
    if (view === 'saves') {
      return [
        { action: 'accept', label: 'Load', onpick: () => choose(rowAt) },
        { keys: [keyLabel(charactersKey)], pad: [padLabel('tertiary')], label: 'Characters', onpick: toggleCharactersFocus },
        row && { keys: [keyLabel(deleteKey)], pad: [padLabel('secondary')], label: 'Delete', onpick: toDelete },
        { keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'Page' },
        filter.active && filter.clearHint(),
        { action: 'cancel', label: 'Back', onpick: leaveSaves },
      ].filter(Boolean);
    }
    return [
      entries.length && { action: 'accept', label: 'Select', onpick: () => pick(entries[at]) },
      { keys: ['End'], label: 'Mod overlays', onpick: yieldOverlays },
    ].filter(Boolean);
  });

  function onHide() {
    up = false;
    clearTimeout(detailTimer);
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    return () => {
      clearTimeout(detailTimer);
      window.removeEventListener('keydown', onKey);
    };
  });
</script>

<!-- Drawn only while the menu is up: a list measures itself as it is built. -->
{#if up}
  <!-- The game's scene is the menu's picture: it is dimmed only under the list of saves. -->
  <Screen scrim={view === 'saves'} ambient={!atmosphere && !yielded}>
    {#if atmosphere && !nativeAtmosphere && !yielded}<Atmosphere dimmed={view === 'saves'} />{/if}
    <div class="menu">
      {#if yielded}
        <div class="yielded" role="status">
          <span class="yielded-dot"></span>
          <span class="yielded-text">Mod overlays active — open Community Shaders, ENB, or SkyrimNet. Press <strong>Esc</strong> or <strong>B</strong> to return.</span>
        </div>
      {:else}
      <div class="sheet">
        <!-- The left and the middle: the save Continue loads, or the list of saves over both. -->
        <div class="pane">
          {#if view === 'saves'}
            <LoadPanel
              bind:this={list}
              bind:selected={rowAt}
              bind:charCursor
              {characterList}
              {selectedChar}
              {focusPane}
              {rows}
              {read}
              {filter}
              {visible}
              onSelectCharacter={selectCharacter}
              onpick={(r, i) => choose(i)}
            />
          {:else if (!warningsDismissed && warnings.length > 0) || last}
            <div class="left-col">
              {#if !warningsDismissed && warnings.length > 0}
                <div class="compat" role="alert" aria-label="Compatibility warnings">
                  <Panel kicker="Setup check" title={warnings.length === 1 ? 'Conflicting mod detected' : `${warnings.length} conflicting mods detected`} art="warning">
                    {#snippet aside()}
                      <Button label="Dismiss" icon="close" kind="ghost" onpick={() => (warningsDismissed = true)} />
                    {/snippet}
                    <div class="compat-scroll">
                      <ScrollArea step={60}>
                        <ul class="compat-list">
                          {#each warnings as w (w.id)}
                            <li class="compat-item" class:error={w.severity === 'error'}>
                              <span class="compat-icon"><Icon name="warning" size={18} /></span>
                              <div class="compat-copy">
                                <div class="compat-title">{w.title}</div>
                                <div class="compat-detail">{w.detail}</div>
                              </div>
                            </li>
                          {/each}
                        </ul>
                      </ScrollArea>
                    </div>
                  </Panel>
                </div>
              {/if}
              {#if last}
                <!-- Lit while Continue is the chosen entry: it is what Continue loads. -->
                <div class="last" class:lit={entries[at]?.id === 'continue'}>
                  <Panel kicker="Last saved game" title={placeOf(last)} art="save">
                    <SaveCard row={last} art={last.corrupt ? 'save-broken' : 'save'} size="calc(var(--uf) * 488 - var(--ls-s5) * 2)" />
                  </Panel>
                </div>
              {/if}
            </div>
          {/if}
        </div>

        <!-- The main menu rail stays clickable while Load is open (except under modals/waits). -->
        <div class="entries" class:away={!!ask || !!busy}>
          <Panel flush>
            <div class="rows" style:height="calc(var(--u) * {rowTall * entries.length})">
              <List
                items={entries}
                bind:selected={at}
                rowHeight={rowTall}
                key={(e) => e.id}
                label="Main menu"
                quiet={view !== 'main'}
                hoverSelect={view === 'main'}
                onpick={(e, i) => pickFromList(e, i)}
              >
                {#snippet row(e, here)}
                  <Row art={arts[e.id] ?? 'info'} artSize={52} label={nameOf(e)} value={e.disabled ? 'Off' : ''} dim={e.disabled} selected={here.selected} />
                {/snippet}
              </List>
            </div>
          </Panel>
        </div>
      </div>

      <div class="foot">
        <HintBar bound={keys} {hints}>
          {#snippet left()}
            {#if version}<span class="version">{version}</span>{/if}
          {/snippet}
        </HintBar>
      </div>
      {/if}
    </div>

    <!-- The question before the game is left, loaded over or a save deleted, or what the page waits for. A
         menu begun anew gets a new dialog: the one the last closed under does not sink into it. -->
    {#key started}
      <Dialog
        open={!!ask || !!busy}
        title={over.wait ? '' : over.text}
        art={over.wait ? '' : over.art}
        buttons={over.wait ? [] : [{ label: 'Yes', kind: over.art === 'warning' ? 'danger' : 'action' }, { label: 'No' }]}
        bind:selected={askAt}
        onpick={(to) => ask && answer(to === 0)}
        width={over.wait ? 400 : 780}
      >
        {#if over.wait}
          <div class="waiting"><Spinner label={over.wait} /></div>
        {:else if over.about}
          <div class="asked">{over.about}</div>
        {/if}
      </Dialog>
    {/key}
  </Screen>
{/if}

<style>
  /* The plates, and the bar of hints at the foot. Where these stand and how wide the entries' column and the
     last save's card are is the frame's (--uf): they keep their places at any UI scale, and what is in them
     follows it (--u). */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 64) calc(var(--uf) * 96) calc(var(--uf) * 18);
  }

  .sheet {
    display: flex;
    flex: 1;
    min-height: 0;
    margin-bottom: calc(var(--uf) * 22);
  }

  /* All but the entries' column. What stands in it is in the middle of its height: the last save at the
     left, the list of saves across it. */
  .pane {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    min-height: 0;
    margin-right: calc(var(--uf) * 28);
  }

  .pane > :global(.panel) {
    align-self: stretch;
    flex: 1;
    min-width: 0;
  }

  /* The left column: optional startup compatibility notice above the last saved game card. */
  .left-col {
    display: flex;
    flex-direction: column;
    justify-content: center;
    flex: none;
    width: calc(var(--uf) * 488);
    max-height: 100%;
  }

  .compat {
    flex: none;
    width: 100%;
    margin-bottom: calc(var(--uf) * 18);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .compat:last-child {
    margin-bottom: 0;
  }

  .compat-scroll {
    display: flex;
    max-height: calc(var(--uf) * 280);
  }

  .compat-list {
    margin: 0;
    padding: 0;
    list-style: none;
  }

  .compat-item {
    display: flex;
    align-items: flex-start;
    padding: calc(var(--u) * 8) 0;
    border-top: 1px solid rgba(var(--ls-ink-rgb), 0.08);
  }

  .compat-item:first-child {
    padding-top: 0;
    border-top: none;
  }

  .compat-icon {
    display: flex;
    flex: none;
    margin: calc(var(--u) * 2) calc(var(--u) * 10) 0 0;
    color: var(--ls-warm);
  }

  .compat-item.error .compat-icon {
    color: var(--ls-loss);
  }

  .compat-copy {
    flex: 1;
    min-width: 0;
  }

  .compat-title {
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-ink);
    line-height: 1.3;
  }

  .compat-detail {
    margin-top: calc(var(--u) * 3);
    font-size: var(--ls-text-caption);
    color: var(--ls-ink-2);
    line-height: 1.35;
  }

  /* The save Continue loads. It stands back until Continue is the chosen entry. Its picture fills the plate
     (SaveCard's size), whatever the UI scale. */
  .last {
    flex: none;
    width: calc(var(--uf) * 488);
    opacity: .62;
    transition: opacity var(--ls-t3) ease;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .12s both;
  }

  .last.lit {
    opacity: 1;
  }

  /* The entries, in the middle of the column's height. */
  .entries {
    display: flex;
    flex-direction: column;
    justify-content: center;
    flex: none;
    width: calc(var(--uf) * 460);
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .entries.away {
    pointer-events: none;
  }

  .entries > :global(.panel) {
    flex: none;
  }

  /* As tall as the entries are, up to twelve of them: more than that scroll. Room above and below them for
     the knots at the plate's corners. */
  .rows {
    display: flex;
    flex: none;
    max-height: calc(var(--u) * 816);
    margin: calc(var(--u) * 14) 0;
  }

  /* The entries are the menu: their names are larger than a list's. */
  .rows :global(.row) {
    padding-left: calc(var(--u) * 18);
    font-size: var(--ls-text-subhead);
    letter-spacing: .02em;
  }

  /* Over the dialog's veil: the hints say what the keys do in it. */
  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }

  /* The game's version, quiet at the left of the bar. A long one ends in an ellipsis. */
  .version {
    display: block;
    max-width: calc(var(--u) * 620);
    overflow: hidden;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-mute);
  }

  /* The save a question is about. */
  .asked {
    display: -webkit-box;
    overflow: hidden;
    color: var(--ls-ink-2);
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
  }

  .waiting {
    padding: var(--ls-s3) 0 var(--ls-s2);
  }

  /* Slim unobtrusive bottom pill while UI mode is released for external mod overlays (Community Shaders, ENB, SkyrimNet). */
  .yielded {
    margin: auto auto 0;
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 10) calc(var(--u) * 20);
    background: var(--ls-plate);
    border: 1px solid rgba(var(--ls-gold-rgb), .35);
    border-radius: calc(var(--u) * 4);
    box-shadow: 0 calc(var(--u) * 8) calc(var(--u) * 24) rgba(0, 0, 0, .55);
    animation: ls-fade var(--ls-t2) ease both;
  }

  .yielded-dot {
    flex: none;
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin-right: calc(var(--u) * 12);
    border-radius: 50%;
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .8);
  }

  .yielded-text {
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
    letter-spacing: .01em;
  }

  .yielded-text strong {
    font-weight: 600;
    color: var(--ls-ink);
  }
</style>
