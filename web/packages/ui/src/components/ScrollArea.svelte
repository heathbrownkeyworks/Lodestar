<script>
  // A text longer than its window: a quest's story, a book, a help page. The page scrolls it, as it does a
  // list: the wheel moves it, area.scroll(1) or scroll(-1) moves it a step for the keys and the pad, and it
  // draws its own bar.
  //   step   how far a step is, in screen units (--u, as the text is)
  import { onMount } from 'svelte';
  import Scrollbar from './Scrollbar.svelte';
  import { unit } from '../unit.js';

  let { step = 90, children } = $props();

  let box;
  let content;
  let view = $state(null); // { top, size, above, below } as parts of the whole, or null when all of it shows

  function read() {
    if (!box || box.scrollHeight <= box.clientHeight + 1) {
      view = null;
      return;
    }
    view = {
      top: box.scrollTop / box.scrollHeight,
      size: box.clientHeight / box.scrollHeight,
      above: box.scrollTop > 1,
      below: box.scrollTop + box.clientHeight < box.scrollHeight - 1,
    };
  }

  // True when it moved: at an end, the keys are the page's to use for something else.
  export function scroll(by) {
    if (!box) return false;
    const before = box.scrollTop;
    box.scrollTop += by * step * unit();
    read();
    return box.scrollTop !== before;
  }

  // True while the text is longer than its window.
  export function scrolls() {
    return view !== null;
  }

  export function toTop() {
    if (!box) return;
    box.scrollTop = 0;
    read();
  }

  onMount(() => {
    read();
    window.addEventListener('resize', read);
    const watch = window.ResizeObserver ? new ResizeObserver(read) : null;
    watch?.observe(box);
    watch?.observe(content);
    return () => {
      window.removeEventListener('resize', read);
      watch?.disconnect();
    };
  });
</script>

<div class="area" class:above={view?.above} class:below={view?.below}>
  <div class="box" bind:this={box} onwheel={(event) => scroll(Math.sign(event.deltaY))}>
    <div bind:this={content}>{@render children?.()}</div>
  </div>
  {#if view}
    <Scrollbar
      top={view.top}
      size={view.size}
      onseek={(top) => {
        if (!box) return;
        box.scrollTop = top * box.scrollHeight;
        read();
      }}
    />
  {/if}
</div>

<style>
  .area {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
  }

  .box {
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  .above .box {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .box {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .box {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }
</style>
