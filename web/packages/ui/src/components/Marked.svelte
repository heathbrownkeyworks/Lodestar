<script>
  // A name with the letters a list's filter matched lit in it (filter.svelte.js).
  //   text   the name
  //   find   what the player typed: '' draws the name as it is
  import { marks } from '../filter.svelte.js';

  let { text = '', find = '' } = $props();

  const parts = $derived.by(() => {
    const found = find ? marks(text, find) : null;
    if (!found?.length) return [{ text, lit: false }];
    const out = [];
    let from = 0;
    for (const [start, end] of found) {
      if (start > from) out.push({ text: text.slice(from, start), lit: false });
      out.push({ text: text.slice(start, end), lit: true });
      from = end;
    }
    if (from < text.length) out.push({ text: text.slice(from), lit: false });
    return out;
  });
</script>

{#each parts as part}<span class:lit={part.lit}>{part.text}</span>{/each}

<style>
  /* Gold, with a thread of it under the letters: warm against the white and ice of a name, whatever the
     theme's metal is (--ls-gold-*, steel since 2026-11-23). */
  .lit {
    color: #f6dc9a;
    text-shadow: 0 0 calc(var(--u) * 10) rgba(226, 178, 92, .55);
    background: linear-gradient(rgba(226, 178, 92, .8), rgba(226, 178, 92, .8)) left bottom / 100% 1px no-repeat;
  }
</style>
