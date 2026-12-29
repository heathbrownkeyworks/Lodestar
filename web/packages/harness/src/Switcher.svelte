<script>
  // The harness's front page: any menu, any scenario, at the three screen sizes, with everything the page and
  // the stand-in game say to each other listed beside it. Dev only.
  import { onMount, untrack } from 'svelte';

  // Every menu with its scenarios' names (catalogue() in menus/index.js).
  let { menus } = $props();
  const sizes = [
    { id: '1080', w: 1920, h: 1080 },
    { id: '1440', w: 2560, h: 1440 },
    { id: 'wide', w: 3440, h: 1440 },
  ];
  const backdrops = ['dungeon', 'snow', 'tundra', 'title', 'black'];
  // The themes Core may send (src/core/Theme.cpp kThemes): picked here, the page switches in place.
  const themes = [
    { id: 'skyrim', label: 'Lodestar' },
    { id: 'regal', label: 'Regal' },
    { id: 'obsidian', label: 'Obsidian' },
    { id: 'frost', label: 'Frost' },
    { id: 'ostim', label: 'OStim' },
  ];

  const saved = new URLSearchParams(location.hash.slice(1));
  let menuId = $state(menus.some((m) => m.id === saved.get('menu')) ? saved.get('menu') : menus[0]?.id);
  let scenarioId = $state(saved.get('scenario'));
  let sizeId = $state(saved.get('size') ?? '1080');
  let backdrop = $state(saved.get('backdrop') ?? 'dungeon');
  let theme = $state(saved.get('theme') ?? 'skyrim');
  let asPad = $state(saved.get('input') === 'pad');
  let showPainted = $state(false);

  let log = $state([]);
  let events = $state([]);
  let up = $state(false);
  let frame = $state();
  let pane = $state();
  let room = $state({ w: 1, h: 1 });

  const menu = $derived(menus.find((m) => m.id === menuId));
  const scenario = $derived(menu?.scenarios.find((s) => s.id === scenarioId) ?? menu?.scenarios[0]);
  const size = $derived(sizes.find((s) => s.id === sizeId) ?? sizes[0]);
  const scale = $derived(Math.min(room.w / size.w, room.h / size.h, 1));
  // The frame is loaded anew for a menu, a scenario or a backdrop, and not for the pad: that is switched in place.
  // A new theme does not load the page again: it is sent to the page as Core would (see the effect below).
  const src = $derived(`/stage.html?${new URLSearchParams({ menu: menu?.id ?? '', scenario: scenario?.id ?? '', backdrop, theme: untrack(() => theme) })}`);
  const lines = $derived(showPainted ? log : log.filter((e) => !(e.way === 'toGame' && e.text.startsWith('painted|'))));

  $effect(() => {
    const place = new URLSearchParams({ menu: menu?.id ?? '', scenario: scenario?.id ?? '', backdrop, size: sizeId, theme });
    if (asPad) place.set('input', 'pad');
    history.replaceState(null, '', `#${place}`);
  });

  // A new page in the frame: its log starts empty.
  $effect(() => {
    src;
    log = [];
    events = [];
    up = false;
  });

  const harness = () => frame?.contentWindow?.__harness;

  $effect(() => {
    const id = theme;
    untrack(() => harness()?.theme?.(id));
  });
  const focus = () => frame?.contentWindow?.focus();

  function act(run) {
    run(harness());
    focus();
  }

  function loaded() {
    if (asPad) harness()?.input?.setKeyboardAsPad(true);
    focus();
  }

  onMount(() => {
    const heard = (message) => {
      const data = message.data;
      if (!data?.harness) return;
      if (data.log) log.push(data.log);
      if (data.mounted) events = data.mounted.events;
      if ('up' in data) up = data.up;
    };
    window.addEventListener('message', heard);
    const watch = new ResizeObserver(([entry]) => (room = { w: entry.contentRect.width, h: entry.contentRect.height }));
    watch.observe(pane);
    return () => {
      window.removeEventListener('message', heard);
      watch.disconnect();
    };
  });

  const arrow = { toGame: 'page >', toPage: '> page', note: '' };
</script>

<div class="harness">
  <aside>
    <h1>Lodestar harness</h1>
    <p class="help"><a href="/foundation.html" target="_blank" rel="noreferrer">The design foundation</a></p>

    <h2>Menus</h2>
    <div class="list">
      {#each menus.filter((m) => m.kind === 'menu') as m (m.id)}
        <button class:on={m.id === menuId} onclick={() => ((menuId = m.id), (scenarioId = null))}>{m.title}</button>
      {/each}
    </div>
    <h2>HUD</h2>
    <div class="list">
      {#each menus.filter((m) => m.kind === 'hud') as m (m.id)}
        <button class:on={m.id === menuId} onclick={() => ((menuId = m.id), (scenarioId = null))}>{m.title}</button>
      {/each}
    </div>

    {#if menu}
      <h2>Scenario {#if menu.invented}<span class="tag">invented data</span>{/if}</h2>
      <div class="list">
        {#each menu.scenarios as s (s.id)}
          <button class:on={s.id === scenario?.id} onclick={() => (scenarioId = s.id)} title={s.label}>
            <b>{s.id}</b>
            {s.label === s.id ? '' : s.label}
          </button>
        {/each}
      </div>

      <h2>Screen</h2>
      <div class="row">
        {#each sizes as s (s.id)}
          <button class:on={s.id === sizeId} onclick={() => (sizeId = s.id)}>{s.w}x{s.h}</button>
        {/each}
      </div>
      <div class="row">
        {#each backdrops as b (b)}
          <button class:on={b === backdrop} onclick={() => (backdrop = b)}>{b}</button>
        {/each}
      </div>

      <h2>Theme</h2>
      <div class="row">
        {#each themes as t (t.id)}
          <button class:on={t.id === theme} onclick={() => ((theme = t.id), focus())}>{t.label}</button>
        {/each}
      </div>

      <h2>Input</h2>
      <div class="row">
        <button class:on={asPad} onclick={() => act((h) => ((asPad = !asPad), h?.input?.setKeyboardAsPad(asPad)))}>
          Keyboard as pad (F2)
        </button>
        {#if menu.kind === 'menu'}
          <button onclick={() => act((h) => (up ? h?.close() : h?.open()))}>{up ? 'Close' : 'Open (F4)'}</button>
        {/if}
      </div>
      <p class="help">
        Pad: {menu.pad === 'none' ? 'none (HUD view)' : menu.pad === 'keys' ? 'typed as keys' : 'sent as actions'}.
        {#if asPad}Arrows d-pad, WASD stick, Enter A, Backspace B, X, Y, Q LB, E RB, Z LT, C RT.{/if}
      </p>

      {#if events.length}
        <h2>Game events</h2>
        <div class="list">
          {#each events as e (e.id)}
            <button onclick={() => act((h) => h?.event(e.id))}>{e.label}</button>
          {/each}
        </div>
      {/if}

      <p class="help"><a href={src} target="_blank" rel="noreferrer">Open the stage alone</a></p>
    {/if}
  </aside>

  <main bind:this={pane}>
    {#if menu}
      {#key src}
        <iframe
          bind:this={frame}
          title="stage"
          {src}
          style:width="{size.w}px"
          style:height="{size.h}px"
          style:transform="scale({scale})"
          onload={loaded}
        ></iframe>
      {/key}
      <div class="scale">{size.w}x{size.h} at {Math.round(scale * 100)}%</div>
    {:else}
      <p class="none">No menus yet: add src/menus/&lt;menu&gt;.js and fixtures/&lt;menu&gt;.json.</p>
    {/if}
  </main>

  <section class="log">
    <header>
      <h2>Messages</h2>
      <label><input type="checkbox" bind:checked={showPainted} /> painted</label>
      <button onclick={() => (log = [])}>Clear</button>
    </header>
    <ol>
      {#each lines as e, i (i)}
        <li class={e.way}>
          <span class="at">{e.at}</span>
          <span class="way">{arrow[e.way]}</span>
          {#if e.channel}<span class="channel">{e.channel}</span>{/if}
          <span class="text">{e.text}</span>
        </li>
      {/each}
    </ol>
  </section>
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: #16181c;
    color: #d6d9de;
    font: 13px/1.4 'Segoe UI', system-ui, sans-serif;
  }

  .harness {
    display: grid;
    grid-template-columns: 250px 1fr 380px;
    height: 100vh;
  }

  aside,
  .log {
    overflow-y: auto;
    padding: 12px;
    background: #1d2025;
  }

  h1 {
    margin: 0 0 8px;
    font-size: 15px;
  }

  h2 {
    margin: 14px 0 6px;
    font-size: 11px;
    font-weight: 600;
    letter-spacing: 0.08em;
    text-transform: uppercase;
    color: #8b929c;
  }

  .tag {
    margin-left: 6px;
    padding: 1px 6px;
    border-radius: 8px;
    background: #5a4a1e;
    color: #f0d48a;
    letter-spacing: 0;
    text-transform: none;
  }

  button {
    padding: 4px 8px;
    border: 1px solid #343941;
    border-radius: 4px;
    background: #262a31;
    color: inherit;
    font: inherit;
    text-align: left;
    cursor: pointer;
  }

  button:hover {
    border-color: #56606e;
  }

  button.on {
    border-color: #6fa8d6;
    background: #223447;
    color: #fff;
  }

  .list {
    display: flex;
    flex-direction: column;
    gap: 3px;
  }

  .list button {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .row {
    display: flex;
    flex-wrap: wrap;
    gap: 3px;
    margin-bottom: 3px;
  }

  .help {
    margin: 6px 0 0;
    color: #8b929c;
  }

  a {
    color: #a9d4f5;
  }

  main {
    position: relative;
    overflow: hidden;
    margin: 12px;
  }

  iframe {
    position: absolute;
    top: 0;
    left: 0;
    border: 0;
    transform-origin: top left;
    background: #000;
  }

  .scale {
    position: absolute;
    right: 0;
    bottom: 0;
    padding: 2px 8px;
    background: rgba(0, 0, 0, 0.6);
    color: #8b929c;
  }

  .none {
    margin: 40px;
  }

  .log header {
    display: flex;
    align-items: center;
    gap: 10px;
  }

  .log header h2 {
    flex: 1;
    margin: 0;
  }

  ol {
    margin: 8px 0 0;
    padding: 0;
    list-style: none;
    font: 12px/1.45 Consolas, monospace;
  }

  li {
    padding: 2px 0;
    border-bottom: 1px solid #272b31;
    word-break: break-word;
  }

  .at {
    color: #5d646e;
  }

  .way {
    color: #8b929c;
  }

  .toGame .channel {
    color: #f0d48a;
  }

  .toPage .channel {
    color: #a9d4f5;
  }

  .note .text {
    color: #8fbf8f;
  }

  .text {
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 6;
  }
</style>
