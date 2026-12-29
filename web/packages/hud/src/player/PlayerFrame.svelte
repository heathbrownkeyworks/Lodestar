<script>
  // The player's HUD frame at the lower left, chosen in Lodestar Settings -> HUD -> Player frame:
  //   'frost'      Frost Aperture (feathered circular portrait, orbital gold XP arc, bare hairline bars)
  //   'chalkline'  Chalkline (portrait-free editorial monogram, 2px gold XP rule, co-planar hairline bars)
  // Props:
  //   me        { name, level, xp, style } (the vitals channel's)
  //   src       the portrait's address (portraitUrl), or '' for none yet: a silhouette (Frost Aperture)
  //   bars      health, magicka, stamina, left, right: { value, max, up } and a hand's art; up false fades it
  //   ammo      { name, count, up }, or null
  //   percent   a charge as the whole percent left
  import FrostAperture from './FrostAperture.svelte';
  import Chalkline from './Chalkline.svelte';

  let { me, src = '', bars, ammo, percent } = $props();
</script>

{#if me.style === 'chalkline'}
  <Chalkline {me} {bars} {ammo} {percent} />
{:else}
  <FrostAperture {me} {src} {bars} {ammo} {percent} />
{/if}
