<script>
  // The game's day and date, at the top right of a whole-screen menu.
  //   day    'Morndas, 9:42 in the evening'
  //   date   '17th of Last Seed, 4E 201'
  //   art    a painted icon (Art.svelte) after them: 'sun' by day, 'moons' by night
  import Art from './Art.svelte';

  let { day = '', date = '', art = '' } = $props();
</script>

<div class="clock">
  <div class="words">
    <div class="day">{day}</div>
    <div class="date">{date}</div>
  </div>
  {#if art}<span class="art"><Art name={art} size={52} glow /></span>{/if}
</div>

<style>
  .clock {
    display: inline-flex;
    align-items: center;
    text-align: right;
    text-shadow: var(--ls-text-shadow);
  }

  .day {
    font-size: calc(var(--u) * 18);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .date {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .art {
    flex: none;
    margin-left: calc(var(--u) * 14);
  }
</style>
