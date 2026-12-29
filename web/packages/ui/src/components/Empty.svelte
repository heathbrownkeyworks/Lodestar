<script>
  // What a list or a panel shows when it has nothing: said plainly, with what would put something here.
  //   icon          what kind of thing is missing, as a line icon in a gold ring
  //   art           or as a painted one (Art.svelte), drawn large and lit in its stone's colour
  //   title, note   that there is none, and why or what to do
  //   children      a button, when there is something to do about it
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';
  import Rule from './Rule.svelte';

  let { icon = 'lodestar', art = '', title = '', note = '', children } = $props();
</script>

<div class="empty">
  {#if art}<div class="painted"><Art name={art} size={168} glow /></div>{:else}<div class="seal"><Icon name={icon} size={38} /></div>{/if}
  {#if title}
    <div class="rule"><Rule mark /></div>
    <div class="title">{title}</div>
  {/if}
  {#if note}<div class="note">{note}</div>{/if}
  {#if children}<div class="more">{@render children()}</div>{/if}
</div>

<style>
  .empty {
    display: flex;
    flex-direction: column;
    align-items: center;
    max-width: calc(var(--u) * 420);
    padding: var(--ls-s5);
    text-align: center;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  /* The line icon stands in a ring of gold. */
  .seal {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 92);
    height: calc(var(--u) * 92);
    margin-bottom: var(--ls-s3);
    border: calc(var(--u) * 2) solid transparent;
    border-radius: 50%;
    box-sizing: border-box;
    color: var(--ls-gold-lit);
    background:
      radial-gradient(circle at 50% 30%, rgba(var(--ls-ice-rgb), .2), rgba(var(--ls-ice-rgb), 0) 70%) padding-box,
      linear-gradient(180deg, #232830, #0f1216) padding-box,
      var(--ls-gold) border-box;
    box-shadow: 0 0 calc(var(--u) * 36) calc(var(--u) * -8) rgba(var(--ls-ice-rgb), .5), 0 calc(var(--u) * 6) calc(var(--u) * 14) calc(var(--u) * -6) rgba(var(--ls-shadow-rgb), .8);
  }

  .painted {
    margin-bottom: var(--ls-s2);
    padding: var(--ls-s3);
  }

  .rule {
    width: calc(var(--u) * 220);
    margin-bottom: var(--ls-s2);
  }

  .title {
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
  }

  .note {
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .more {
    margin-top: var(--ls-s5);
  }
</style>
