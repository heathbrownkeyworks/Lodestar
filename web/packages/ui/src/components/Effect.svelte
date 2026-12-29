<script>
  // One of the magic effects on the player, at the corner of the HUD: its icon in a gold ring, its name, the
  // time it has left, and a line that runs down with the time.
  //   name   what it is
  //   time   the time left, in words: '2:14'
  //   part   how much of its time is left, 0 to 1
  //   art    a painted icon (Art.svelte)
  //   harm   it works against the player: its time and its line are red
  import Art from './Art.svelte';

  let { name = '', time = '', part = 1, art = '', harm = false } = $props();
</script>

<div class="effect" class:harm>
  <div class="words">
    <div class="name">{name}</div>
    <div class="time">{time}</div>
    <div class="run"><span style:transform="scaleX({Math.min(1, Math.max(0, part))})"></span></div>
  </div>
  <span class="seal">{#if art}<Art name={art} size={36} />{/if}</span>
</div>

<style>
  .effect {
    --tone: var(--ls-stone-emerald-rgb);
    display: flex;
    align-items: center;
    justify-content: flex-end;
    text-align: right;
    text-shadow: var(--ls-text-shadow);
  }

  .harm {
    --tone: var(--ls-stone-ruby-rgb);
  }

  .name {
    font-size: var(--ls-text-small);
    font-weight: 500;
    line-height: 1.2;
    color: var(--ls-ink);
  }

  .time {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    line-height: 1.3;
    color: var(--ls-gold-lit);
  }

  .harm .time {
    color: var(--ls-loss);
  }

  /* The time running down, towards the icon. */
  .run {
    width: calc(var(--u) * 132);
    height: calc(var(--u) * 3);
    margin: calc(var(--u) * 3) 0 0 auto;
    background: rgba(var(--ls-shadow-rgb), .6);
  }

  .run span {
    display: block;
    height: 100%;
    background: rgb(var(--tone));
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--tone), .9);
    transform-origin: right center;
    transition: transform var(--ls-t3) linear;
  }

  /* The icon's setting: a dark round face in a gold rim, lit in the effect's colour. */
  .seal {
    display: flex;
    flex: none;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 48);
    height: calc(var(--u) * 48);
    margin-left: calc(var(--u) * 12);
    border: 1px solid transparent;
    border-radius: 50%;
    box-sizing: border-box;
    background:
      radial-gradient(circle at 50% 30%, rgba(var(--tone), .34), rgba(var(--tone), 0) 70%) padding-box,
      linear-gradient(#11141a, #090b0e) padding-box,
      var(--ls-gold) border-box;
    box-shadow: 0 0 calc(var(--u) * 12) calc(var(--u) * -2) rgba(var(--tone), .8), 0 1px 3px rgba(var(--ls-shadow-rgb), .8);
  }
</style>
