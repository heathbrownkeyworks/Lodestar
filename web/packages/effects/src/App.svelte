<script>
  // Active effects: the timed magic effects on the player. The plugin sends the whole list on 'effects' as
  // JSON whenever it has changed, about once a second while a time is running, and an empty text when it
  // hides the view. The page keeps no clock of its own, so a paused game holds every time still.
  // Drawn with the shared Effect, down the upper right corner as the design sheet has it. The survival rows
  // (survival.js) come first: no time, their need's word in its place, and a line for how near the next stage is.
  import { onMount } from 'svelte';
  import { bridge, connectCore, sendLayout, shiftOf } from '@lodestar/ui';
  import Effect from '@lodestar/ui/Effect.svelte';
  import { artOf } from './art.js';
  import { ladders, needs, stageName } from './survival.js';

  // The survival rows first, { id, name, need, stage, part, warming }, then the timed ones, { id, name, left,
  // total, harm, from, arch, resist, av, school }, the soonest to end first. left and total in seconds; the rest
  // is what art.js reads the icon from.
  let rows = $state([]);

  // A ladder's row keeps its place through its stages, so its stage before is known: when it gets worse the
  // row beats once (beat counts up, and the row is drawn anew to play it). Every row gets a unique stable
  // `_key` across namespaces so survival rows and timed effects can never collide.
  let stages = new Map();
  const beats = new Map();
  let beat = 0;

  bridge.onRaw('effects', (raw) => {
    const list = raw ? JSON.parse(raw) : [];
    const seen = new Map();
    const counts = new Map();
    rows = list.map((row) => {
      const base = row.need
        ? ladders.has(row.need)
          ? `need:${row.need}`
          : `surv:${row.id}`
        : `eff:${row.id}`;
      const count = (counts.get(base) ?? 0) + 1;
      counts.set(base, count);
      const _key = count === 1 ? base : `${base}#${count}`;
      if (!row.need) return { ...row, _key };
      if (ladders.has(row.need)) {
        if (stages.has(_key) && row.stage > stages.get(_key)) beats.set(_key, ++beat);
        seen.set(_key, row.stage);
      }
      return { ...row, _key, beat: beats.get(_key) ?? 0 };
    });
    // A need gone is forgotten: when it comes back it fades in, and does not beat.
    for (const key of beats.keys()) if (!seen.has(key)) beats.delete(key);
    stages = seen;
  });

  // 0:07, 2:32, and with an hour or more 7:40:00.
  function clock(seconds) {
    const two = (value) => String(value).padStart(2, '0');
    const minutes = Math.floor(seconds / 60);
    const tail = `:${two(seconds % 60)}`;
    return minutes < 60 ? `${minutes}${tail}` : `${Math.floor(minutes / 60)}:${two(minutes % 60)}${tail}`;
  }

  const part = (row) => (row.total > 0 ? Math.min(row.left / row.total, 1) : 0);

  // What a survival row shows where a timed one has its time.
  const word = (row) => (row.warming ? 'Warming up' : (needs[row.need]?.word ?? ''));

  // The room the column takes with six rows (as the plugin sends no more): the longest name, then the icon's
  // setting, 48 tall and 14 apart, at the UI's scale.
  const layout = ({ wide, scale }) => {
    const w = 380 + 60 * scale;
    return [{ name: 'Active effects', x: wide - 56 - w, y: 56, w, h: (6 * 62 - 14) * scale }];
  };

  onMount(() => {
    connectCore();
    sendLayout(layout);
  });
</script>

{#if rows.length}
  <div class="list" style:translate={shiftOf('Active effects')}>
    {#each rows as row (row._key)}
      {#if row.need}
        <div class="row need" class:bare={!(row.part >= 0)} class:warming={row.warming}>
          {#key row.beat}
            <div class="beat">
              <Effect name={stageName(row.name, row.need)} time={word(row)} part={row.part >= 0 ? row.part : 0} art={needs[row.need]?.art ?? 'debuff'} harm />
              {#if row.beat > 0}<span class="worse"></span>{/if}
            </div>
          {/key}
        </div>
      {:else}
        <div class="row"><Effect name={row.name} time={clock(row.left)} part={part(row)} art={artOf(row)} harm={row.harm} /></div>
      {/if}
    {/each}
  </div>
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Every length is in units of a 1080-line screen: where the column stands and how wide a name may run in
     full units (--uf), the rows themselves at the UI scale (--u). Down from the upper right corner, beside the
     compass. */
  .list {
    position: fixed;
    top: calc(var(--uf) * 56);
    right: calc(var(--uf) * 56);
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    -webkit-font-smoothing: antialiased;
  }

  .row {
    margin-bottom: calc(var(--u) * 14);
    animation: ls-fade var(--ls-t3) ease backwards;
  }

  /* A survival row's line grows as the need nears its next stage; a need the mod keeps no value for has none.
     Warming, its word is the gold of a timed effect's time. */
  .bare :global(.run) {
    visibility: hidden;
  }

  .warming :global(.time) {
    color: var(--ls-gold-lit);
  }

  /* A need gets worse: a red light flares round its setting once and fades (opacity alone, for Ultralight). */
  .beat {
    position: relative;
  }

  .worse {
    position: absolute;
    top: 50%;
    right: 0;
    width: calc(var(--u) * 48);
    height: calc(var(--u) * 48);
    margin-top: calc(var(--u) * -24);
    border-radius: 50%;
    box-shadow: 0 0 calc(var(--u) * 26) calc(var(--u) * 6) rgba(var(--ls-stone-ruby-rgb), 1);
    opacity: 0;
    pointer-events: none;
    animation: worse 1.2s ease-out;
  }

  @keyframes worse {
    0% {
      opacity: 1;
    }

    100% {
      opacity: 0;
    }
  }

  /* A long name is cut with an ellipsis, so the column keeps to its corner. */
  .row :global(.name) {
    max-width: calc(var(--uf) * 380);
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }
</style>
