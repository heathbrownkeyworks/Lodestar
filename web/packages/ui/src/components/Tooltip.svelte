<script>
  // A few words about what the pointer is on, or what the keys have reached.
  //   text, title   what it says
  //   art           a painted icon (Art.svelte) at its left
  //   place         'top', 'bottom' or 'right' of what it is about
  //   show          it is up now, for the keys and the pad. The pointer brings it up by itself.
  //   children      what it is about
  import Art from './Art.svelte';

  let { text = '', title = '', art = '', place = 'top', show = false, children } = $props();
  let over = $state(false);
</script>

<span class="anchor" role="presentation" onmouseenter={() => (over = true)} onmouseleave={() => (over = false)}>
  {@render children?.()}
  {#if (show || over) && (text || title)}
    <span class="hold {place}">
      <span class="tip" role="tooltip">
        <span class="point"></span>
        {#if art}<span class="art"><Art name={art} size={44} glow /></span>{/if}
        <span class="words">
          {#if title}<span class="title">{title}</span>{/if}
          <span class="text">{text}</span>
        </span>
      </span>
    </span>
  {/if}
</span>

<style>
  .anchor {
    position: relative;
    display: inline-flex;
  }

  /* The holder puts the tip in its place; the tip inside it is free to move as it arrives. */
  .hold {
    position: absolute;
    display: flex;
    justify-content: center;
    z-index: 40;
    pointer-events: none;
  }

  .top {
    left: 50%;
    bottom: 100%;
    width: 0;
    padding-bottom: calc(var(--u) * 13);
  }

  .bottom {
    left: 50%;
    top: 100%;
    width: 0;
    padding-top: calc(var(--u) * 13);
  }

  .right {
    left: 100%;
    top: 50%;
    height: 0;
    align-items: center;
    justify-content: flex-start;
    padding-left: calc(var(--u) * 13);
  }

  /* A small plate of dark stone in a gold rim. */
  .tip {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
    width: max-content;
    max-width: calc(var(--u) * 360);
    box-sizing: border-box;
    padding: calc(var(--u) * 10) calc(var(--u) * 14);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    line-height: 1.35;
    letter-spacing: var(--ls-track);
    text-align: left;
    white-space: normal;
    color: var(--ls-ink-2);
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .1), rgba(255, 255, 255, 0) 46%) padding-box,
      linear-gradient(180deg, #232830, #11141a) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 24) calc(var(--u) * -8) rgba(var(--ls-gold-rgb), .6);
    animation: ls-pop var(--ls-t2) var(--ls-ease-out) both;
  }

  .art {
    position: relative;
    flex: none;
    margin: 0 calc(var(--u) * 12) 0 calc(var(--u) * -2);
  }

  .words {
    position: relative;
    display: block;
    min-width: 0;
  }

  .title {
    display: block;
    margin-bottom: calc(var(--u) * 2);
    font-weight: 600;
    color: var(--ls-gold-ink);
  }

  .text {
    display: block;
  }

  /* The point toward what the tip is about: a square on its corner, half hidden behind the tip, with the rim
     carried round its two outer sides. */
  .point {
    position: absolute;
    width: calc(var(--u) * 10);
    height: calc(var(--u) * 10);
    box-sizing: border-box;
    border: 1px solid transparent;
    transform: rotate(45deg);
  }

  .top .point {
    left: 50%;
    bottom: calc(var(--u) * -5.5);
    margin-left: calc(var(--u) * -5);
    border-right-color: #4a5563;
    border-bottom-color: #4a5563;
    background: #11141a;
  }

  .bottom .point {
    left: 50%;
    top: calc(var(--u) * -5.5);
    margin-left: calc(var(--u) * -5);
    border-left-color: #f2f6fb;
    border-top-color: #f2f6fb;
    background: #2e2922;
  }

  .right .point {
    top: 50%;
    left: calc(var(--u) * -5.5);
    margin-top: calc(var(--u) * -5);
    border-left-color: #a4b0bf;
    border-bottom-color: #a4b0bf;
    background: #201c17;
  }
</style>
