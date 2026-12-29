<script>
  // One follower's unit frame in the HUD's follower stack, chosen in Lodestar Settings -> HUD -> Follower frame:
  //   'frost'      Frost Aperture (feathered circular portrait with gold speaking halo + stepped hairline bars)
  //   'chalkline'  Chalkline (portrait-free minimalist row with 2px state spine + razor hairline bars)
  import FrostFollower from './FrostFollower.svelte';
  import ChalkFollower from './ChalkFollower.svelte';

  let { style = 'frost', name = '', src = '', near = true, hp = 0, mp = 0, beast = false, talking = false, compact = false } = $props();
</script>

{#if style === 'chalkline'}
  <ChalkFollower {name} {near} {hp} {mp} {beast} {talking} {compact} />
{:else}
  <FrostFollower {name} {src} {near} {hp} {mp} {beast} {talking} />
{/if}
