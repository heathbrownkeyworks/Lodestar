<script>
  // The Journal's system tab: the tab's list as the game offers it, saving (a new save, or over another after
  // a yes), loading (after the game says the save may be loaded, and a yes), quitting (after a yes), and the
  // entry that gives the Journal back to the game's own movie: the mod configuration panel it hosts.
  // The part asks its code with 'open' each time the tab comes up and is answered with
  //   { hello, entries: [{ id, disabled, game }], asked, mayLoad }
  // 'saves|save' and 'saves|load' are answered a batch at a time with
  //   { saves: { saving, characters, from, rows, processed, total } }   the list's rows from row `from` on
  // and so are 'characters' (the characters there are saves of), 'character|<row>' (that one's saves),
  // 'character|all' (every character's) and 'list' (everything again). A row's number is the game's number
  // for it. 'stop' leaves the list. The list starts on the saves of the character being played.
  // 'detail|<row>' asks what the game knows of a save beyond its name, which it has to read the save for:
  // { detail: { row, name, raceName, level, playTime, dateString, ... } } once it has. Asked for the save the
  // selection rests on, as the game's own menu does.
  // 'delete|<row>' deletes a save (after a yes) and is answered with the whole list again.
  // 'save|<row>' saves. 'ask|<row>' asks the game whether a save may be loaded, { mayLoad: <row> } is its yes,
  // and then 'load|<row>' loads it, or 'noload' forgets it. 'quitlist' is answered { quit: { desktop } },
  // 'quit|menu' and 'quit|desktop' quit. 'mcm' and 'game' give the Journal back to the game's movie.
  // { idle } says that what the part waits for will not come. Every message has `menu`, the count of Journals
  // built: a new one starts the part over, the same one finds it as it was (the page steps aside for the
  // game's own messages).
  // What the frame gives a part and what a part may export is in App.svelte.
  //
  // The entries stand in a plate at the left. What the chosen one opens stands beside it: the saves with the
  // chosen save's picture, the ways to quit, or a page. A question and a wait stand over the whole menu.
  //
  // Settings, Lodestar's settings, controls and help are pages of the tab, each a part of its own (Settings.svelte,
  // LodestarSettings.svelte, Controls.svelte, Help.svelte) drawn in the tab's pane while its entry is open; an entry the plugin marks `game` opens the
  // game's own Journal instead. A page gets
  //   send(text)   to its code: 'system|<page>|<text>' (Tabs.h), answered with update()
  //   leave()      back to the tab's list
  //   game()       the game's own Journal instead, when the page cannot do what it is for
  //   hint(list)   the hints to show in the frame's bar while the page is up: [{ action, key, caption, text }],
  //                `action` a menu action (its key and the pad's button are shown), `key` a key code to show in
  //                place of the action's key, `caption` the keys as printed, a space between them, for a hint
  //                that has no action
  //   keys, pad    as the tab gets them
  // and may export
  //   update(message)       what its code sent with System::TellPage
  //   action(what, event)   a menu action; true when the page used it. Cancel and back it does not use leave
  //                         the page; every other action stays with the page either way
  //   key(event)            a key down; true when the page used it
  //   again()               the Journal's page was away for a message of the game's and is back
  import { keyLabel, padLabel, Filter } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Saves, { everyone, keptBy } from '@lodestar/ui/Saves.svelte';
  import About from './About.svelte';
  import Controls from './Controls.svelte';
  import Help from './Help.svelte';
  import Settings from './Settings.svelte';
  import LodestarSettings from './LodestarSettings.svelte';

  let { active, send, keys, pad } = $props();

  const labels = {
    save: 'Save',
    load: 'Load',
    settings: 'Settings',
    lodestar: 'Lodestar Settings',
    mcm: 'Mod Configuration',
    controls: 'Controls',
    help: 'Help',
    about: 'About',
    quit: 'Quit',
  };
  // And the painted icon for each.
  const arts = { save: 'save', load: 'load', settings: 'settings', lodestar: 'lodestar', mcm: 'mods', controls: 'controls', help: 'help', about: 'lodestar', quit: 'quit' };

  // What each entry is for, said beside the list while nothing is open: [title, note].
  const abouts = {
    save: ['Save the game', 'Keep the game as it stands, in a new save or over an old one.'],
    load: ['Load a game', 'Go back to a game you saved.'],
    settings: ["The game's settings", 'Gameplay, display and audio.'],
    lodestar: ["Lodestar's settings", 'How large its menus are drawn, and a page for each of its parts.'],
    mcm: ['Your mods', "What your mods let you set, in the game's own menu."],
    controls: ['Keys and buttons', 'What each key and button does, and another in its place.'],
    help: ['How to play', 'What the game tells of itself, a topic at a time.'],
    about: ['About Lodestar', 'Version, author and the works that shaped it.'],
    quit: ['Leave the game', 'To the main menu, or out to the desktop.'],
  };

  // The key that shows the characters in place of the saves to load. The pad's is 'tertiary' (Y).
  const charactersKey = 'KeyT';

  // The key that deletes the selected save, after a yes. The pad's is 'secondary' (X).
  const deleteKey = 'KeyX';

  const pages = { settings: Settings, lodestar: LodestarSettings, controls: Controls, help: Help, about: About };
  const toPage = Object.fromEntries(Object.keys(pages).map((id) => [id, (text) => send(`${id}|${text}`)]));
  let page = $state(); // the page that is up, when the view is one
  let pageHints = $state([]);
  let version = $state('0.94.0');

  let menu = -1; // the Journal the part's state is of
  let entries = $state(null); // null until the plugin has answered
  let at = $state(0); // the selected entry
  let view = $state('main'); // 'main', 'saves', 'quit', or the id of a page
  let saving = $state(false); // the list is to save in
  let characters = $state(false); // the list is of characters
  let rows = $state(null); // the game's rows; null while the game has yet to answer
  let rowAt = $state(0); // the selected row, of those shown
  let whose = $state(''); // whose saves the list is of, when not the character's being played
  let read = $state({ processed: 0, total: 0 }); // the saves the game has read so far, and those there are
  let ways = $state([]); // the ways to quit
  let wayAt = $state(0);
  let ask = $state(null); // the question up: { text, about, yes(), no() }
  let askAt = $state(0); // 0 is Yes
  let busy = $state(''); // what the part waits for the game to do
  // What the dialog says: the question ({ art, text, about }) or the wait ({ wait }) put up last. It stays
  // while the dialog sinks.
  let over = $state({});
  let started = $state(0); // counts the times the part started over: the last Journal's dialog is not the new one's
  let list = $state(); // the saves: Saves.svelte, which keeps the chosen row in view and takes the wheel

  // The characters come with a row for every character's saves, put first unless the game has one of its own
  // (a character with no id).
  // The game's own row for every character's saves: no id, or every bit of one set ('$ShowAllSave').
  const allFirst = $derived(characters && !!rows && !rows.some(everyone));
  const shown = $derived(rows && allFirst ? [{ all: true, text: 'All saves' }, ...rows] : rows);

  // Typing narrows the saves to those whose name holds what was typed. rowAt stays a place among them all.
  const filter = new Filter({ armed: () => active && view === 'saves' && !ask && !busy, onchange: refilter });
  const visible = $derived(keptBy(filter, shown, characters));
  const row = $derived(visible.includes(rowAt) ? shown?.[rowAt] : undefined);

  // The selected save stays selected while it is left, and the first that is left is selected when not.
  function refilter() {
    if (!visible.includes(rowAt) && visible.length) rowAt = visible[0];
  }

  function reset() {
    view = 'main';
    at = 0;
    rows = null;
    ask = null;
    busy = '';
    started += 1;
  }

  export function open() {
    send('open');
  }

  export function update(message) {
    if (message.hello) {
      if (message.menu !== menu) {
        menu = message.menu;
        reset();
      } else {
        // The page was away, for a message of the game's: what the part waited for has happened or will not.
        if (message.asked < 0) busy = '';
        if (view === 'saves') send('list'); // batches may have come meanwhile
        if (pages[view]) page?.again?.();
      }
    } else if (message.menu !== menu) {
      return; // from a Journal that has closed
    }
    if (pages[view] && message[view]) page?.update?.(message[view]);
    if (typeof message.version === 'string' && message.version) version = message.version;
    if (message.entries) {
      entries = message.entries;
      at = Math.min(at, Math.max(0, entries.length - 1));
    }
    if (message.saves && view === 'saves') {
      const s = message.saves;
      saving = s.saving;
      characters = s.characters;
      rows = [...(s.from ? (rows ?? []).slice(0, s.from) : []), ...s.rows];
      read = { processed: s.processed, total: s.total };
      rowAt = Math.min(rowAt, Math.max(0, shown.length - 1));
    }
    // The game has read a save: the row is the one asked about last, and is that save's when it has more
    // than its name.
    const d = message.detail;
    if (d && view === 'saves' && !characters && rows?.[d.row]?.text === d.text && (d.name !== undefined || d.corrupt || d.obsolete)) {
      Object.assign(rows[d.row], d, { detailed: true, shot: message.shot });
    }
    // The game read of a save what its file's name does not say: what the names told is dropped.
    if (message.fileless) rows?.forEach((r) => delete r.file);
    if (message.mayLoad >= 0 && view === 'saves' && !saving && !ask) {
      const which = message.mayLoad;
      busy = '';
      question('load', 'Load this game? All unsaved progress will be lost.', rows?.[which]?.text, () => wait('Loading...', `load|${which}`), () => send('noload'));
    }
    if (message.quit && view === 'main') {
      ways = [{ id: 'menu', text: 'Main Menu' }, ...(message.quit.desktop ? [{ id: 'desktop', text: 'Desktop' }] : [])];
      wayAt = 0;
      view = 'quit';
    }
    if (message.idle) busy = '';
  }

  // `art` is the painted icon the dialog carries: 'warning' is for what cannot be undone.
  function question(art, text, about, yes, no) {
    ask = { text, about: about ?? '', yes, no };
    askAt = 0;
    over = { art, text, about: about ?? '' };
  }

  function answer(yes) {
    const asked = ask;
    ask = null;
    (yes ? asked.yes : asked.no)?.();
  }

  function wait(what, message) {
    busy = what;
    over = { wait: what };
    send(message);
  }

  // Click on an entry in the left-hand System rail: works both at the main list and while another
  // secondary view (Save, Load, Settings, Lodestar Settings, Controls, Help, About, Quit) is open.
  function pickFromList(entry, index) {
    if (!entry || entry.disabled || ask || busy) return;
    if (view === 'main') {
      at = index;
      pick(entry);
      return;
    }
    // Clicking the entry that is already open does nothing.
    if (view === 'saves' && ((saving && entry.id === 'save') || (!saving && entry.id === 'load'))) return;
    if (view === entry.id) return;
    if (pages[view] && page?.locked?.()) return;

    const go = () => {
      at = index;
      pick(entry);
    };
    if (view === 'saves') {
      leaveSaves();
      go();
    } else if (pages[view] && page?.leaveThen) {
      page.leaveThen(() => {
        view = 'main';
        go();
      });
    } else {
      view = 'main';
      go();
    }
  }

  // Accept on an entry of the tab's list.
  function pick(entry) {
    if (!entry || entry.disabled || ask || busy) return;
    if (entry.id === 'mcm') {
      send('mcm');
    } else if (entry.game) {
      send('game');
    } else if (entry.id === 'save' || entry.id === 'load') {
      view = 'saves';
      saving = entry.id === 'save';
      characters = false;
      whose = '';
      rows = null;
      rowAt = 0;
      filter.clear();
      send(`saves|${entry.id}`);
    } else if (entry.id === 'quit') {
      send('quitlist');
    } else if (pages[entry.id]) {
      pageHints = [];
      view = entry.id;
    }
  }

  // Accept on a row of the list of saves. A new save is made as the game makes it, unasked; saving over one
  // and loading ask first.
  function choose(i) {
    const chosen = visible.includes(i) ? shown?.[i] : undefined;
    if (!chosen || ask || busy) return;
    rowAt = i;
    if (characters) {
      // The game's number for a character is its row among the game's rows.
      const which = chosen.all ? 'all' : i - (allFirst ? 1 : 0);
      whose = everyone(chosen) ? 'All saves' : (chosen.text ?? '');
      characters = false;
      rows = null;
      rowAt = 0;
      filter.clear();
      send(`character|${which}`);
    } else if (!saving) {
      wait('Asking the game...', `ask|${i}`);
    } else if (chosen.isNew) {
      wait('Saving...', `save|${i}`);
    } else {
      question('save', 'Save over this game?', chosen.text, () => wait('Saving...', `save|${i}`));
    }
  }

  function toCharacters() {
    if (view !== 'saves' || saving || characters || !rows || ask || busy) return;
    rows = null;
    rowAt = 0;
    filter.clear();
    send('characters');
  }

  function toDelete() {
    const chosen = visible.includes(rowAt) ? rows?.[rowAt] : undefined;
    if (view !== 'saves' || characters || !chosen || chosen.isNew || ask || busy) return;
    const which = rowAt;
    question('warning', 'Delete this save?', chosen.text, () => wait('Deleting...', `delete|${which}`));
  }

  function leaveSaves() {
    send('stop');
    view = 'main';
    rows = null;
    filter.clear();
  }

  function quit(way) {
    if (!way || ask || busy) return;
    question('quit', `Quit to ${way.id === 'menu' ? 'main menu' : 'desktop'}? Any unsaved progress will be lost.`, '', () => wait('Quitting...', `quit|${way.id}`));
  }

  // Cancel and back leave the question, the wait, the list of saves and the ways to quit, in that order; at
  // the tab's own list they are left to the frame, which closes the Journal.
  export function action(what, event) {
    if (!entries) return false;
    const leave = (what === 'cancel' || what === 'back') && !event.repeat;
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (ask) {
      if (what === 'left' || what === 'right') askAt = 1 - askAt;
      else if (what === 'accept' && !event.repeat) answer(askAt === 0);
      else if (leave) answer(false);
      return true;
    }
    if (busy) {
      // Never stuck: the game may not answer, or may refuse without a word.
      if (leave) {
        busy = '';
        send('noload');
      }
      return true;
    }
    if (pages[view]) {
      if (!page?.action?.(what, event) && leave) view = 'main';
      return true;
    }
    if (view === 'saves') {
      if (by) list?.act(what, event);
      else if (what === 'accept' && !event.repeat) choose(rowAt);
      else if (what === 'tertiary' && !event.repeat) toCharacters();
      else if (what === 'secondary' && !event.repeat) toDelete();
      else if (what === 'pageUp' || what === 'pageDown') key(event);
      else if (leave) leaveSaves();
      return true;
    }
    if (view === 'quit') {
      if (by && ways.length) wayAt = (wayAt + by + ways.length) % ways.length;
      else if (what === 'accept' && !event.repeat) quit(ways[wayAt]);
      else if (leave) view = 'main';
      return true;
    }
    if (by && entries.length) at = (at + by + entries.length) % entries.length;
    else if (what === 'accept' && !event.repeat) pick(entries[at]);
    else return false;
    return true;
  }

  // PageUp and PageDown over the list of saves, and the characters key. Away from the tab's own list the
  // frame's keys for the tabs wait.
  export function key(event) {
    if (view === 'main' && !ask && !busy) return false;
    if (pages[view] && page?.key?.(event)) return true;
    if (view === 'saves' && !ask && !busy) {
      // A window of rows less one, which the list counts.
      const turn = event.code === 'PageUp' ? 'pageUp' : event.code === 'PageDown' ? 'pageDown' : '';
      if (turn && list?.act(turn, event)) return true;
      if (event.code === charactersKey && !event.repeat) {
        toCharacters();
        return true;
      }
      if (event.code === deleteKey && !event.repeat) {
        toDelete();
        return true;
      }
    }
    return /^Digit[1-3]$/.test(event.code);
  }

  // Once the selection has rested on a save, the game is asked what it knows of it.
  let detailTimer;
  $effect(() => {
    clearTimeout(detailTimer);
    const rested = active && view === 'saves' && !characters && !ask && !busy && visible.includes(rowAt) ? rows?.[rowAt] : null;
    if (!rested || rested.isNew || rested.detailed) return;
    const at = rowAt;
    detailTimer = setTimeout(() => send(`detail|${at}`), 150);
    return () => clearTimeout(detailTimer);
  });

  // Accept, for the mouse on the hint: what it does on the row the selection is on.
  const accept = () => (view === 'saves' ? choose(rowAt) : view === 'quit' ? quit(ways[wayAt]) : pick(entries[at]));

  // A page's hint as the frame's bar takes one. A caption is keys as printed: where each is the key of an
  // action, or PgUp or PgDn, which the pad's triggers do too, the pad's control shows in their place.
  const paging = { PgUp: 'pageUp', PgDn: 'pageDown' };
  function pageHint(h) {
    if (h.caption) {
      const caps = h.caption.split(' ');
      const actions = caps.map((cap) => paging[cap] ?? Object.keys(keys).find((action) => keyLabel(keys[action]?.[0]) === cap));
      return actions.every(Boolean) ? { action: actions, keys: caps, label: h.text } : { keys: caps, pad: [], label: h.text };
    }
    if (h.key) return { keys: [keyLabel(h.key)], pad: [padLabel(h.action)], label: h.text };
    return { action: h.action, label: h.text };
  }

  // What the keys do here now, for the bar at the frame's foot. Nothing while the part waits for the game.
  // The part is in a view of its own, where the frame's keys for the tabs wait.
  export function deep() {
    return view !== 'main' || !!ask || !!busy;
  }

  export function hints() {
    if (!entries) return [];
    if (pages[view]) return pageHints.map(pageHint);
    if (ask) {
      return [
        { action: 'accept', label: 'Choose', onpick: () => answer(askAt === 0) },
        { action: 'cancel', label: 'No', onpick: () => answer(false) },
      ];
    }
    if (busy) return [];
    const saves = view === 'saves';
    if (saves && filter.typing) return filter.hints();
    return [
      { action: 'accept', label: !saves || characters ? 'Select' : saving ? 'Save' : 'Load', onpick: accept },
      saves && !saving && !characters && rows && { keys: [keyLabel(charactersKey)], pad: [padLabel('tertiary')], label: 'Characters', onpick: toCharacters },
      saves && !characters && row && !row.isNew && { keys: [keyLabel(deleteKey)], pad: [padLabel('secondary')], label: 'Delete', onpick: toDelete },
      saves && { keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'Page' },
      saves && filter.active && filter.clearHint(),
    ].filter(Boolean);
  }
</script>

{#if active && entries}
  <div class="system">
    <!-- The left-hand System rail stays clickable while secondary views are open (except under modals/waits). -->
    <div class="entries" class:away={!!ask || !!busy}>
      <Panel art="system" title="System" flush>
        <List
          items={entries}
          bind:selected={at}
          key={(e) => e.id}
          label="System"
          quiet={view !== 'main'}
          hoverSelect={view === 'main'}
          onpick={(e, i) => pickFromList(e, i)}
        >
          {#snippet row(e, here)}
            <Row
              art={arts[e.id] ?? 'system'}
              label={labels[e.id] ?? e.id}
              value={e.disabled ? 'Not now' : e.game ? "Game's menu" : ''}
              dim={e.disabled}
              selected={here.selected}
            />
          {/snippet}
        </List>
      </Panel>
    </div>

    <!-- What the chosen entry opens. A page draws its own plates in it. -->
    <div class="pane" class:short={view === 'quit'}>
      {#if view === 'saves'}
        <Saves
          bind:this={list}
          bind:selected={rowAt}
          art={characters ? 'character' : saving ? 'save' : 'load'}
          title={characters ? 'Characters' : `${saving ? 'Save' : 'Load'}${whose ? `: ${whose}` : ''}`}
          rows={shown}
          {characters}
          {read}
          {filter}
          {visible}
          place="journal/{characters ? 'characters' : saving ? 'save' : 'load'}/{whose}"
          onpick={(r, i) => choose(i)}
        />
      {:else if pages[view]}
        {@const Page = pages[view]}
        <Page
          bind:this={page}
          send={toPage[view]}
          leave={() => (view = 'main')}
          game={() => ((view = 'main'), send('game'))}
          hint={(list) => (pageHints = list ?? [])}
          {version}
          {keys}
          {pad}
        />
      {:else if view === 'quit'}
        <Panel art="quit" title="Quit to" flush>
          <div class="ways" style:height="calc(var(--u) * {56 * ways.length})">
            <List items={ways} bind:selected={wayAt} key={(w) => w.id} label="Quit to" onpick={(w) => quit(w)}>
              {#snippet row(w, here)}
                <Row art={w.id === 'menu' ? 'lodestar' : 'quit'} label={w.text} selected={here.selected} />
              {/snippet}
            </List>
          </div>
        </Panel>
      {:else if abouts[entries[at]?.id]}
        {@const [title, note] = abouts[entries[at].id]}
        <Panel>
          <div class="none">
            <Empty art={arts[entries[at].id]} {title} note={entries[at].disabled ? 'Not while the game has this shut.' : note} />
          </div>
        </Panel>
      {/if}
    </div>

    <!-- The question before anything that cannot be undone, or what the part waits for. A new Journal gets a
         new dialog: the one the last Journal closed under does not sink into it. -->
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
  </div>
{/if}

<style>
  /* Fills the frame's sheet: the entries in a plate at the left, and what the chosen one opens beside it. */
  .system {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
  }

  .entries {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 460);
  }

  .entries.away {
    pointer-events: none;
  }

  /* A bare box: a page fills it with plates of its own. */
  .pane {
    position: relative;
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    margin-left: calc(var(--uf) * 28);
  }

  .entries > :global(.panel),
  .pane > :global(.panel) {
    flex: 1;
  }

  /* The ways to quit are few: a plate as tall as they are. */
  .pane.short > :global(.panel) {
    flex: none;
    align-self: flex-start;
    width: calc(var(--uf) * 560);
  }

  /* Room under the last of them for the knot at the plate's corner. */
  .ways {
    display: flex;
    flex: none;
    margin-bottom: var(--ls-s5);
  }

  /* What the chosen entry is for: said in the middle of the plate. */
  .none {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  /* Under the question: the save it is about. Two lines at most. */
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
</style>
