<script>
  // The Tab menu. A compass: the game's four menus on the four directions, as in the vanilla menu, around a
  // lodestar. A direction opens its menu at once. The star (accept) opens Lodestar's own list: the notification
  // history, the Character Sheet, the followers' sheets, and RaceMenu. Lodestar's settings are in the Journal (System, Lodestar Settings).
  // The page sends its surface 'open|<id>' for a menu, 'history' for the session's notifications, 'character'
  // for the Character Sheet, 'followers' for the followers' sheets, 'racemenu' to leave for RaceMenu and 'cheats|mod' or 'cheats|item' to leave for the
  // Cheat Menu (only when Enable Cheats is on); everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu, figure, keyLabel } from '@lodestar/ui';
  import { raceArt } from '@lodestar/ui/races';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import History from './History.svelte';
  import Character from './Character.svelte';

  const entries = [
    { id: 'skills', label: 'Skills', place: 'up', art: 'hub-skills' },
    { id: 'magic', label: 'Magic', place: 'left', art: 'hub-magic' },
    { id: 'items', label: 'Items', place: 'right', art: 'hub-items' },
    { id: 'map', label: 'Map', place: 'down', art: 'hub-map' },
  ];
  // Lodestar's own screens, behind the star, and the two Cheat Menu rows, which are there while Enable Cheats is on.
  const screens = [
    { id: 'history', label: 'Notification history', art: 'read', sub: 'What the game has told you since you began' },
    { id: 'character', label: 'Character Sheet', art: 'character', sub: 'Your attributes, skills, factions and titles' },
    { id: 'followers', label: 'Follower Character Sheets', art: 'follower', sub: 'The attributes, skills and spells of those with you' },
    { id: 'racemenu', label: 'RaceMenu', art: raceArt(''), sub: 'Change how your character looks' },
  ];
  const cheatRows = [
    { id: 'cheats|mod', label: 'Cheat Menu - Mod Search', art: 'mods', sub: 'Every item of a mod, by mod' },
    { id: 'cheats|item', label: 'Cheat Menu - Item Search', art: 'search', sub: 'Find any item by name' },
  ];

  // The compass rose: the marks round its ring, a longer one at every fourth, and a stone on each diagonal.
  // In the units of its drawing, which has the star at 0, 0.
  const ring = 168;
  const round = (n) => Math.round(n * 100) / 100;
  const ticks = Array.from({ length: 32 }, (_, i) => {
    const turn = (i * Math.PI) / 16;
    const from = ring - (i % 4 ? 7 : 16);
    return { x1: round(Math.cos(turn) * from), y1: round(Math.sin(turn) * from), x2: round(Math.cos(turn) * ring), y2: round(Math.sin(turn) * ring) };
  });
  const studs = [45, 135, 225, 315].map((degrees) => {
    const turn = (degrees * Math.PI) / 180;
    return { x: round(Math.cos(turn) * ring), y: round(Math.sin(turn) * ring) };
  });
  const stones = studs.map(({ x, y }) => `M${x} ${y - 7}L${x + 7} ${y}L${x} ${y + 7}L${x - 7} ${y}Z`);

  let shows = $state(0); // counts the times the page came up, to run the entrance again
  let view = $state('compass'); // 'compass', 'own', 'history', 'character' or 'followers'
  let chosen = $state(''); // the direction picked: its menu is on its way
  let over = $state(''); // the entry the pointer is on
  let ownAt = $state(0); // the selected row of the own list
  let lines = $state.raw(null); // the notification history, newest first: null until the plugin has answered
  let character = $state.raw(null); // the Character Sheet: null until the plugin has answered
  let party = $state.raw(null); // the followers' sheets: null until the plugin has answered
  let departing = $state(false); // RaceMenu or a Cheat Menu row was picked: the plugin is closing the menu
  let player = $state({});
  let keys = $state({});
  let screen = $state(); // the screen that is up, which takes the keys
  let screenHints = $state.raw([]); // and says what they do
  let menu;

  const own = $derived(player.cheats ? [...screens, ...cheatRows] : screens);
  const progress = $derived(Math.min(1, Math.max(0, player.progress ?? 0)));

  function onShow(state, bound) {
    player = state;
    keys = bound;
    view = 'compass';
    chosen = '';
    over = '';
    ownAt = 0;
    departing = false;
    shows += 1;
  }

  function open(id) {
    if (chosen || view !== 'compass') return;
    chosen = id;
    menu.send(`open|${id}`);
  }

  // Behind the star, Escape and the pad's B step back to the compass instead of ending the menu.
  function showOwn(on) {
    view = on ? 'own' : 'compass';
    menu.holdEscape(on);
  }

  // A row of the own list: a screen of this page's. The plugin is asked for what it shows. RaceMenu and the
  // Cheat Menu rows are no screens: the plugin closes the Tab menu and opens the menu.
  function pick(id) {
    if (departing) return;
    if (id === 'racemenu' || id.startsWith('cheats|')) {
      departing = true;
      menu.send(id);
      return;
    }
    view = id;
    lines = null;
    character = null;
    party = null;
    screenHints = [];
    menu.send(id);
  }

  // One screen back: from a screen to the list, from the list to the compass, and from the compass out.
  function back() {
    if (view === 'compass') menu.close();
    else if (view === 'own') showOwn(false);
    else view = 'own';
  }

  function onUpdate(message) {
    if (message.history) lines = message.history;
    if (message.character) character = message.character;
    if (message.followers) party = message.followers;
  }

  function onAction(action, event) {
    const leaving = action === 'cancel' || action === 'back';
    if (view === 'history' || view === 'character' || view === 'followers') {
      if (!leaving) screen?.action(action, event);
      else if (!event.repeat) back();
      return;
    }
    if (view === 'own') {
      if (action === 'up' || action === 'down') ownAt = (ownAt + (action === 'up' ? own.length - 1 : 1)) % own.length;
      else if (event.repeat) return;
      else if (action === 'accept') pick(own[ownAt].id);
      else if (leaving) back();
      return;
    }
    if (event.repeat) return;
    if (action === 'cancel') return menu.close();
    if (action === 'accept') return showOwn(true);
    const entry = entries.find((e) => e.place === action);
    if (entry) open(entry.id);
  }

  const key = (action) => keyLabel(keys[action]?.[0]);

  const hints = $derived(
    view === 'compass'
      ? [
          { action: 'accept', label: 'Lodestar', onpick: () => showOwn(true) },
          { keys: [], pad: ['dpad'], label: 'Open a menu' },
          { action: 'cancel', label: 'Close', onpick: back },
        ]
      : view === 'own'
        ? [
            { action: 'accept', label: 'Select', onpick: () => pick(own[ownAt].id) },
            { action: 'cancel', label: 'Back', onpick: back },
          ]
        : [...screenHints, { action: 'cancel', label: 'Back', onpick: back }],
  );

  function onHide() {
    chosen = '';
    over = '';
    departing = false;
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    // The keys that are no menu action (PageUp, PageDown) go to the screen that is up.
    const onKey = (event) => screen?.key?.(event);
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

<Screen ambient>
  <div class="hub">
    {#key shows}
      <div class="compass" class:away={view !== 'compass'} class:going={!!chosen}>
        <svg class="rose" viewBox="-230 -230 460 460" aria-hidden="true">
          <circle class="far" r="182" />
          <circle class="rim" r={ring} />
          <circle class="near" r="92" />
          {#each ticks as tick, i}<line class="tick" class:long={i % 4 === 0} {...tick} />{/each}
          {#each stones as d}<path class="stone" {d} />{/each}
          {#each studs as stud}<circle class="stud" cx={stud.x} cy={stud.y} r="4" />{/each}
        </svg>
        {#each entries as entry (entry.id)}
          <div class="ray {entry.place}"><div class="beam"></div></div>
        {/each}
        <button class="star" aria-label="Lodestar" onclick={() => showOwn(true)}>
          <span class="halo"></span>
          <Art name="lodestar" size={148} glow lit />
        </button>
        {#each entries as entry, i (entry.id)}
          {@const levelUp = entry.id === 'skills' && player.levelUp}
          <button
            class="entry {entry.place}"
            class:chosen={chosen === entry.id}
            class:levelup={levelUp}
            style:animation-delay="{60 + i * 50}ms"
            onmouseenter={() => (over = entry.id)}
            onmouseleave={() => (over = '')}
            onclick={() => open(entry.id)}
          >
            <span class="disc"><Art name={entry.art} size={128} glow lit={chosen === entry.id || over === entry.id} /></span>
            <span class="name">
              {#if key(entry.place)}<span class="cap"><KeyCap label={key(entry.place)} /></span>{/if}
              <span class="label">{entry.label}</span>
            </span>
            {#if levelUp}<span class="tag"><Art name="level-up" size={30} glow />Level up</span>{/if}
          </button>
        {/each}
      </div>
    {/key}

    {#if view === 'own'}
      <div class="own" style:--rows={own.length}>
        <Panel art="lodestar" kicker="Behind the star" title="Lodestar" flush>
          <div class="rows">
            <List items={own} bind:selected={ownAt} rowHeight={76} label="Lodestar" onpick={(item) => pick(item.id)}>
              {#snippet row(item, { selected })}
                <Row art={item.art} artSize={52} label={item.label} sub={item.sub} {selected} />
              {/snippet}
            </List>
          </div>
        </Panel>
      </div>
    {:else if view === 'history'}
      <div class="sheet">
        <History bind:this={screen} {lines} hint={(list) => (screenHints = list)} />
      </div>
    {:else if view === 'character'}
      <div class="sheet wide">
        <Character bind:this={screen} sheet={character} hint={(list) => (screenHints = list)} />
      </div>
    {:else if view === 'followers'}
      <div class="sheet wide">
        <Character bind:this={screen} {party} hint={(list) => (screenHints = list)} />
      </div>
    {/if}

    <div class="foot">
      <HintBar {hints} bound={keys}>
        {#snippet left()}
          {#if player.date}
            <span class="when"><Art name="wait" size={36} glow /><span class="date">{player.date}</span></span>
          {/if}
          {#if player.level}
            <span class="level" class:ready={player.levelUp}>
              <Art name={player.levelUp ? 'level-up' : 'level'} size={40} glow lit={player.levelUp} />
              <span class="rank">
                <span class="word">Level</span>
                <b>{figure(player.level)}</b>
              </span>
              {#if player.progress !== undefined}
                <span class="groove"><span class="fill" style:transform="scaleX({progress})"></span></span>
                <span class="part">{player.levelUp ? 'Ready' : player.sleepToLevelUp ? 'Sleep to level' : `${Math.floor(progress * 100)}%`}</span>
              {/if}
            </span>
          {/if}
        {/snippet}
      </HintBar>
    </div>
  </div>
</Screen>

<style>
  /* Every length is in units of a 1080-line screen, so the menu is the same size on any display: --uf, the full
     unit, for the frame (the compass's ring, rays and where its menus stand, the list and the sheets, the bar
     at the foot), and --u, the full unit at the UI scale, for what is in it (icons, words, rows). */
  .hub {
    --uf: calc(100vh / 1080);
    --u: calc(var(--uf) * var(--ls-scale, .8));
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  button {
    margin: 0;
    padding: 0;
    border: 0;
    background: none;
    color: inherit;
    font: inherit;
    letter-spacing: inherit;
    cursor: pointer;
  }

  /* ---- The compass ---- */

  /* A point at the middle of the screen, a little above centre. Its parts are placed around it. Behind the
     star it steps back and goes out. */
  .compass {
    position: absolute;
    top: 46%;
    left: 50%;
    width: 0;
    height: 0;
    transition:
      opacity var(--ls-t2) ease,
      transform var(--ls-t3) var(--ls-ease-out);
  }

  .compass.away {
    opacity: 0;
    transform: scale(.92);
    pointer-events: none;
  }

  /* The rose: a gold ring with its marks, a fainter one outside it and one round the star. */
  .rose {
    position: absolute;
    top: calc(var(--uf) * -230);
    left: calc(var(--uf) * -230);
    width: calc(var(--uf) * 460);
    height: calc(var(--uf) * 460);
    overflow: visible;
    pointer-events: none;
    animation: hub-rose var(--ls-t4) var(--ls-ease-out) both;
  }

  .rose circle {
    fill: none;
    stroke-width: 1;
  }

  .rim {
    stroke: rgba(var(--ls-gold-rgb), .62);
  }

  .far {
    stroke: rgba(255, 255, 255, .1);
  }

  .near {
    stroke: rgba(var(--ls-ice-rgb), .22);
    stroke-dasharray: 2 7;
  }

  .tick {
    stroke: rgba(var(--ls-gold-rgb), .42);
    stroke-width: 1;
  }

  .tick.long {
    stroke: rgba(var(--ls-gold-rgb), .8);
  }

  .stone {
    fill: rgb(var(--ls-canvas-rgb));
    stroke: rgba(var(--ls-gold-rgb), .9);
    stroke-width: 1.5;
  }

  /* A round mark in the stone's place, for a theme with no diamonds (shared/themes/). */
  .stud {
    display: none;
  }

  @keyframes hub-rose {
    from {
      opacity: 0;
      transform: scale(.82) rotate(-24deg);
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  /* The four rays from the star to the entries. Each .ray is the ray's box; the beam inside draws out of the
     star when the menu comes up. A ray runs from 78 content units out (just clear of the star) to the edge of
     its entry's icon, whose middle is 292 full units above or below the star, or 374 beside it. */
  .ray {
    position: absolute;
    overflow: hidden;
    pointer-events: none;
  }

  .ray.up,
  .ray.down {
    left: 0;
    width: 1px;
    height: calc(var(--uf) * 292 - var(--u) * 142);
  }

  .ray.left,
  .ray.right {
    top: 0;
    height: 1px;
    width: calc(var(--uf) * 374 - var(--u) * 142);
  }

  .ray.up {
    top: calc(var(--u) * 64 - var(--uf) * 292);
  }
  .ray.down {
    top: calc(var(--u) * 78);
  }
  .ray.left {
    left: calc(var(--u) * 64 - var(--uf) * 374);
  }
  .ray.right {
    left: calc(var(--u) * 78);
  }

  .beam {
    width: 100%;
    height: 100%;
    animation: var(--ls-t4) var(--ls-ease-out) 80ms both;
  }

  .up .beam {
    background: linear-gradient(0deg, var(--ls-ink), rgba(var(--ls-ice-rgb), .7) 35%, rgba(var(--ls-gold-rgb), .5));
    animation-name: hub-ray-up;
  }
  .down .beam {
    background: linear-gradient(180deg, var(--ls-ink), rgba(var(--ls-ice-rgb), .7) 35%, rgba(var(--ls-gold-rgb), .5));
    animation-name: hub-ray-down;
  }
  .left .beam {
    background: linear-gradient(270deg, var(--ls-ink), rgba(var(--ls-ice-rgb), .7) 35%, rgba(var(--ls-gold-rgb), .5));
    animation-name: hub-ray-left;
  }
  .right .beam {
    background: linear-gradient(90deg, var(--ls-ink), rgba(var(--ls-ice-rgb), .7) 35%, rgba(var(--ls-gold-rgb), .5));
    animation-name: hub-ray-right;
  }

  @keyframes hub-ray-up {
    from { transform: translateY(100%); }
    to { transform: none; }
  }
  @keyframes hub-ray-down {
    from { transform: translateY(-100%); }
    to { transform: none; }
  }
  @keyframes hub-ray-left {
    from { transform: translateX(100%); }
    to { transform: none; }
  }
  @keyframes hub-ray-right {
    from { transform: translateX(-100%); }
    to { transform: none; }
  }

  /* ---- The star ---- */

  /* Lodestar's mark and the fifth entry, with a light behind it that breathes. */
  .star {
    position: absolute;
    top: calc(var(--u) * -74);
    left: calc(var(--u) * -74);
    width: calc(var(--u) * 148);
    height: calc(var(--u) * 148);
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) both;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .star:hover {
    transform: scale(1.07);
  }

  .halo {
    position: absolute;
    top: calc(var(--u) * -60);
    right: calc(var(--u) * -60);
    bottom: calc(var(--u) * -60);
    left: calc(var(--u) * -60);
    background: radial-gradient(circle closest-side, rgba(var(--ls-ice-rgb), .42), rgba(var(--ls-ice-rgb), .12) 45%, rgba(var(--ls-ice-rgb), 0));
    animation: ls-breathe 4.2s ease-in-out infinite;
    pointer-events: none;
  }

  /* ---- The four menus ---- */

  /* An entry is its painted icon, placed by the icon's middle (in full units: the compass is the frame), with
     its name and key under it (over it, for the one at the top). */
  .entry {
    position: absolute;
    top: calc(var(--u) * -64);
    left: calc(var(--u) * -64);
    width: calc(var(--u) * 128);
    height: calc(var(--u) * 128);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
    transition: opacity var(--ls-t2) ease;
  }

  .entry.up {
    top: calc(var(--uf) * -292 - var(--u) * 64);
  }
  .entry.down {
    top: calc(var(--uf) * 292 - var(--u) * 64);
  }
  .entry.left {
    left: calc(var(--uf) * -374 - var(--u) * 64);
  }
  .entry.right {
    left: calc(var(--uf) * 374 - var(--u) * 64);
  }

  .disc {
    display: block;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .entry:hover .disc,
  .entry.chosen .disc {
    transform: scale(1.1);
  }

  .name {
    position: absolute;
    top: calc(100% + var(--u) * 10);
    left: 50%;
    display: flex;
    align-items: center;
    height: calc(var(--u) * 34);
    /* Centred under the icon, whatever its width. */
    transform: translateX(-50%);
    white-space: nowrap;
  }

  .up .name {
    top: auto;
    bottom: calc(100% + var(--u) * 10);
  }

  .cap {
    margin-right: calc(var(--u) * 12);
  }

  /* The pad needs no key: its directions are the compass's own. */
  :global(html[data-ml-input='gamepad']) .cap {
    display: none;
  }

  .label {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 27);
    font-weight: 500;
    letter-spacing: .2em;
    line-height: 1;
    text-transform: uppercase;
    color: var(--ls-ink-2);
    text-shadow: var(--ls-text-shadow);
    transition: color var(--ls-t2) ease;
  }

  .entry:hover .label,
  .entry.chosen .label,
  .entry.levelup .label {
    color: var(--ls-ink);
  }

  /* The menu on its way: the others stand back. */
  .going .entry:not(.chosen) {
    opacity: .28;
  }

  /* A level waiting to be taken: the vanilla menu renames Skills, this one marks it in gold. */
  .tag {
    position: absolute;
    bottom: calc(100% + var(--u) * 50);
    left: 50%;
    display: flex;
    align-items: center;
    padding-right: calc(var(--u) * 6);
    transform: translateX(-50%);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-gold-lit);
    text-shadow: var(--ls-text-shadow);
  }

  .tag :global(.art) {
    margin-right: calc(var(--u) * 8);
  }

  /* ---- Lodestar's own list, behind the star ---- */

  .own {
    position: absolute;
    top: 46%;
    left: 50%;
    width: calc(var(--uf) * 600);
    margin: calc(var(--uf) * -230) 0 0 calc(var(--uf) * -300);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .rows {
    display: flex;
    height: calc(var(--u) * 76 * var(--rows));
  }

  /* ---- A screen of Lodestar's own: the history ---- */

  .sheet {
    position: absolute;
    top: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 112);
    left: 50%;
    display: flex;
    width: calc(var(--uf) * 1180);
    margin-left: calc(var(--uf) * -590);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  /* The Character Sheet takes the width of the screen. */
  .sheet.wide {
    width: calc(var(--uf) * 1720);
    margin-left: calc(var(--uf) * -860);
  }

  /* ---- The foot: the date and the level, as on the vanilla menu, and what the keys do ---- */

  .foot {
    position: absolute;
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 64);
  }

  .when {
    display: flex;
    align-items: center;
    min-width: 0;
    margin-right: var(--ls-s5);
  }

  /* A date of any length keeps to its line. */
  .date {
    max-width: calc(var(--u) * 520);
    margin-left: calc(var(--u) * 10);
    overflow: hidden;
    font-size: calc(var(--u) * 18);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .level {
    display: flex;
    align-items: center;
    flex: none;
  }

  .rank {
    display: flex;
    align-items: baseline;
    margin: 0 calc(var(--u) * 14) 0 calc(var(--u) * 8);
  }

  .word {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .rank b {
    margin-left: calc(var(--u) * 8);
    font-size: calc(var(--u) * 22);
    font-weight: 500;
    color: var(--ls-ink);
  }

  /* How far the next level is: a groove in a gold rim, filled with light. */
  .groove {
    position: relative;
    width: calc(var(--u) * 170);
    height: calc(var(--u) * 7);
    overflow: hidden;
    background:
      linear-gradient(rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), .55)) left top / 100% 1px no-repeat,
      linear-gradient(rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), .55)) left bottom / 100% 1px no-repeat,
      rgba(0, 0, 0, .55);
  }

  .fill {
    position: absolute;
    top: 1px;
    right: 0;
    bottom: 1px;
    left: 0;
    transform-origin: left;
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .55), rgb(var(--ls-ice-rgb)));
  }

  .ready .fill {
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .6), var(--ls-gold-lit));
  }

  .part {
    min-width: calc(var(--u) * 46);
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .ready .part {
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    font-size: var(--ls-text-caption);
    color: var(--ls-gold-lit);
  }
</style>
