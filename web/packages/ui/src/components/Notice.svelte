<script>
  // One line of the notifications at the corner of the HUD: something added, something learned. A gold edge at
  // its left and a shade that fades out to the right, so it reads over any sky.
  //   text   the line, as the game writes it for its own movie: a mod may colour a part of it with a font tag
  //          (<font color="#63ff64">New Spell Learned</font>: Sparks). It is drawn as the game draws it: the
  //          colour, bold and italic kept, every tag read and none shown (markup.js), nothing run as markup.
  //   art    a painted icon (Art.svelte) before it
  import Art from './Art.svelte';
  import { runs } from '../markup.js';

  let { text = '', art = '' } = $props();
</script>

<div class="notice">
  {#if art}<span class="art"><Art name={art} size={34} glow /></span>{/if}
  <span class="text">{#each runs(text) as run}<span class="run" class:bold={run.bold} class:italic={run.italic} style:color={run.color || null}>{run.text}</span>{/each}</span>
</div>

<style>
  .notice {
    display: flex;
    align-items: center;
    min-height: calc(var(--u) * 44);
    padding: calc(var(--u) * 6) calc(var(--u) * 72) calc(var(--u) * 6) calc(var(--u) * 14);
    box-sizing: border-box;
    background:
      linear-gradient(180deg, #f2f6fb, #a4b0bf 45%, #4a5563) left top / calc(var(--u) * 2) 100% no-repeat,
      linear-gradient(90deg, rgba(var(--ls-shadow-rgb), .58), rgba(var(--ls-shadow-rgb), .3) 60%, rgba(var(--ls-shadow-rgb), 0));
    font-size: var(--ls-text-body);
    line-height: 1.3;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .art {
    margin-right: calc(var(--u) * 10);
  }

  /* A new line the game wrote (<br>) is one. */
  .text {
    white-space: pre-line;
  }

  .bold {
    font-weight: 600;
  }

  .italic {
    font-style: italic;
  }
</style>
