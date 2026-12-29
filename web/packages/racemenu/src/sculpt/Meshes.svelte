<script>
  // The meshes of the head skee sculpts: each shown or hidden, drawn whole or as its wires, and locked (the
  // brush passes through it) or open to the brush. A mesh that is not morphable can be sculpted in the
  // picture only: the game's head never takes it, and its row says so.
  //   meshes    the editor's meshes
  //   onchange  (mesh, { visible, wireframe, locked }): one of its switches was flipped
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Glyph from './Glyph.svelte';
  import { MARKS, count } from './glyphs.js';

  let { meshes = [], onchange } = $props();

  const switches = [
    { id: 'visible', on: MARKS.eye, off: MARKS.hidden, said: ['Hidden: show it', 'Shown: hide it'] },
    { id: 'wireframe', on: MARKS.wire, off: MARKS.wire, said: ['Drawn whole: draw its wires', 'Drawn as wires: draw it whole'] },
    { id: 'locked', on: MARKS.locked, off: MARKS.open, said: ['Open to the brush: lock it', 'Locked, the brush passes through: open it'] },
  ];
</script>

<div class="meshes">
  <ScrollArea step={52}>
    {#each meshes as mesh (mesh.index)}
      <div class="mesh" class:hidden={!mesh.visible} class:locked={mesh.locked}>
        <div class="names">
          <span class="name" title={mesh.name}>{mesh.name || `Mesh ${mesh.index + 1}`}</span>
          <span class="sub">
            {count(mesh.vertices)} vertices
            {#if mesh.morphable === false}<span class="only" title="Sculpting this mesh changes only the picture here, never the game's head.">Picture only</span>{/if}
          </span>
        </div>
        <div class="switches">
          {#each switches as one (one.id)}
            <button
              class="switch"
              class:on={!!mesh[one.id]}
              title={one.said[mesh[one.id] ? 1 : 0]}
              aria-pressed={!!mesh[one.id]}
              tabindex="-1"
              onclick={() => onchange?.(mesh, { [one.id]: !mesh[one.id] })}
            >
              <Glyph paths={mesh[one.id] ? one.on : one.off} size={20} />
            </button>
          {/each}
        </div>
      </div>
    {/each}
  </ScrollArea>
</div>

<style>
  .meshes {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .mesh {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    height: calc(var(--u) * 58);
    padding: 0 var(--ls-s4) 0 var(--ls-s5);
    box-sizing: border-box;
    background: var(--ls-rule-soft) left bottom / 100% 1px no-repeat;
  }

  .mesh:last-child {
    background: none;
  }

  .names {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
  }

  .name {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
    transition: color var(--ls-t1) ease;
  }

  .hidden .name {
    color: var(--ls-faint);
  }

  .sub {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-faint);
  }

  /* Sculpting it changes the picture only. */
  .only {
    padding: 0 calc(var(--u) * 6);
    font-size: calc(var(--u) * 12);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    line-height: calc(var(--u) * 18);
    color: var(--ls-warm);
    border: 1px solid rgba(var(--ls-warm-rgb), .45);
    border-radius: var(--ls-radius);
  }

  .switches {
    display: flex;
    flex: none;
    gap: calc(var(--u) * 2);
  }

  .switch {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 34);
    height: calc(var(--u) * 34);
    margin: 0;
    padding: 0;
    color: var(--ls-faint);
    background: none;
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .switch:hover {
    color: var(--ls-ink);
    border-color: var(--ls-hairline);
  }

  .switch.on {
    color: var(--ls-ice);
    background: rgba(var(--ls-ice-rgb), .08);
  }
</style>
