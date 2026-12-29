<script>
  // The Character Sheet's second tab: the factions the character belongs to and the rank they hold, the nine
  // holds with a seal lit for each where they are thane, and the sixteen Daedric princes with a stone lit for
  // each whose champion they are. The holds and the princes are all there, earned or not, so the tab is also
  // what is left to do.
  //   factions   the plugin's { guilds, thanes, champions } (docs/contracts/hub.md)
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import { guildArt, holdArt, whole } from './sheet.js';

  let { factions } = $props();

  const thanes = $derived(factions.thanes.filter((hold) => hold.earned).length);
  const champions = $derived(factions.champions.filter((prince) => prince.earned).length);

  // A prince's mark: the first letter of each word of the name.
  const initials = (name = '') =>
    name
      .split(/\s+/)
      .filter(Boolean)
      .map((word) => word[0])
      .join('')
      .slice(0, 2)
      .toUpperCase();
</script>

<div class="factions">
  <div class="col guilds-col">
    <Panel art="quest-companions" kicker="Factions" title="Allegiances">
      {#snippet aside()}<span class="count">{whole(factions.guilds.length)}</span>{/snippet}
      {#if factions.guilds.length}
        <div class="guilds">
          {#each factions.guilds as guild (guild.id)}
            <div class="guild">
              <span class="crest"><Art name={guildArt[guild.id] ?? 'quest-side'} size={48} glow /></span>
              <div class="guild-words">
                <span class="guild-name" title={guild.name}>{guild.name}</span>
                {#if guild.rank}<span class="rank" title={guild.rank}>{guild.rank}</span>{:else}<span class="rank none">Member</span>{/if}
              </div>
            </div>
          {/each}
        </div>
      {:else}
        <div class="middle">
          <Empty art="quest-side" title="No allegiances yet." note="Join a guild, a college or a side in the war, and it is kept here with the rank you reach." />
        </div>
      {/if}
    </Panel>
  </div>

  <div class="col holds-col">
    <Panel art="map-palace-whiterun" kicker="The nine holds" title="Thane">
      {#snippet aside()}<span class="count"><b>{thanes}</b> of {factions.thanes.length}</span>{/snippet}
      <div class="holds">
        {#each factions.thanes as hold (hold.id)}
          <div class="hold" class:earned={hold.earned}>
            <span class="seal"><Art name={holdArt(hold.city)} size={84} glow={hold.earned} lit={hold.earned} dim={!hold.earned} /></span>
            <span class="hold-name">{hold.hold}</span>
            <span class="city">{hold.city}</span>
          </div>
        {/each}
      </div>
    </Panel>
  </div>

  <div class="col princes-col">
    <Panel art="quest-daedric" kicker="The Daedric princes" title="Champion">
      {#snippet aside()}<span class="count"><b>{champions}</b> of {factions.champions.length}</span>{/snippet}
      <div class="princes">
        {#each factions.champions as prince (prince.id)}
          <div class="prince" class:earned={prince.earned}>
            <span class="stone"><span class="cut"></span><span class="letters">{initials(prince.name)}</span></span>
            <span class="prince-name">{prince.name}</span>
          </div>
        {/each}
      </div>
    </Panel>
  </div>
</div>

<style>
  .factions {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    gap: calc(var(--u) * 22);
  }

  .col {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .col > :global(.panel) {
    flex: 1;
  }

  .guilds-col {
    flex: 0 0 calc(var(--u) * 470);
  }

  .holds-col {
    flex: 1 1 0;
  }

  .princes-col {
    flex: 0 0 calc(var(--u) * 640);
  }

  .count {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .count b {
    font-size: calc(var(--u) * 26);
    font-weight: 500;
    color: var(--ls-gold-lit);
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
  }

  /* ---- Allegiances ---- */

  .guilds {
    display: flex;
    flex-direction: column;
  }

  .guild {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 7) 0;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .08) 15%, rgba(255, 255, 255, .08) 85%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .guild:last-child {
    background: none;
  }

  .crest {
    flex: none;
    display: flex;
    margin-right: calc(var(--u) * 14);
  }

  .guild-words {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  .guild-name,
  .rank {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .guild-name {
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
  }

  .rank {
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-gold-lit);
  }

  .rank.none {
    font-weight: 400;
    color: var(--ls-mute);
  }

  /* ---- The holds: a three by three map of seals ---- */

  .holds {
    display: grid;
    flex: 1;
    grid-template-columns: repeat(3, 1fr);
    grid-template-rows: repeat(3, 1fr);
    gap: calc(var(--u) * 10);
  }

  .hold {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    min-width: 0;
    padding: calc(var(--u) * 10) calc(var(--u) * 6);
    border: 1px solid rgba(255, 255, 255, .06);
    background: rgba(var(--ls-shadow-rgb), .25);
    text-align: center;
    transition: border-color var(--ls-t2) ease;
  }

  .hold.earned {
    border-color: rgba(var(--ls-gold-rgb), .55);
    background:
      radial-gradient(ellipse 70% 60% at 50% 35%, rgba(var(--ls-gold-rgb), .16), rgba(var(--ls-gold-rgb), 0)),
      rgba(var(--ls-shadow-rgb), .25);
    box-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-gold-rgb), .12);
  }

  .seal {
    display: flex;
  }

  .hold-name {
    max-width: 100%;
    margin-top: calc(var(--u) * 6);
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink-2);
  }

  .earned .hold-name {
    color: var(--ls-ink);
  }

  .city {
    max-width: 100%;
    overflow: hidden;
    font-size: var(--ls-text-caption);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-mute);
  }

  .earned .city {
    font-weight: 600;
    color: var(--ls-gold-lit);
  }

  /* ---- The princes: a four by four of cut stones, lit for each whose champion the character is ---- */

  .princes {
    display: grid;
    flex: 1;
    grid-template-columns: repeat(4, 1fr);
    grid-template-rows: repeat(4, 1fr);
    gap: calc(var(--u) * 8);
  }

  .prince {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    min-width: 0;
    border: 1px solid rgba(255, 255, 255, .05);
    background: rgba(var(--ls-shadow-rgb), .22);
  }

  .prince.earned {
    border-color: rgba(var(--ls-stone-amethyst-rgb), .35);
    background:
      radial-gradient(ellipse 60% 55% at 50% 40%, rgba(var(--ls-stone-amethyst-rgb), .2), rgba(var(--ls-stone-amethyst-rgb), 0)),
      rgba(var(--ls-shadow-rgb), .22);
  }

  .stone {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 80);
    height: calc(var(--u) * 80);
  }

  /* A square turned on its point, with a second line inside it: a cut stone, dark and unlit until the prince
     has named the character champion; then gold-rimmed with a violet fire in it. */
  .cut {
    position: absolute;
    top: calc(var(--u) * 15);
    left: calc(var(--u) * 15);
    width: calc(var(--u) * 50);
    height: calc(var(--u) * 50);
    border: 1px solid rgba(255, 255, 255, .14);
    background: rgba(var(--ls-shadow-rgb), .5);
    transform: rotate(45deg);
  }

  .cut::after {
    content: '';
    position: absolute;
    top: calc(var(--u) * 5);
    right: calc(var(--u) * 5);
    bottom: calc(var(--u) * 5);
    left: calc(var(--u) * 5);
    border: 1px solid rgba(255, 255, 255, .06);
  }

  .earned .cut {
    border-color: var(--ls-gold-lit);
    background:
      radial-gradient(circle closest-side, rgba(var(--ls-stone-amethyst-rgb), .75), rgba(var(--ls-stone-amethyst-rgb), .12)),
      rgba(var(--ls-shadow-rgb), .7);
    box-shadow: 0 0 calc(var(--u) * 18) rgba(var(--ls-stone-amethyst-rgb), .55), 0 0 calc(var(--u) * 4) rgba(var(--ls-gold-rgb), .6);
  }

  .earned .cut::after {
    border-color: rgba(var(--ls-gold-rgb), .45);
  }

  .letters {
    position: relative;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 20);
    font-weight: 500;
    letter-spacing: .06em;
    color: var(--ls-faint);
  }

  .earned .letters {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-stone-amethyst-rgb), 1);
  }

  .prince-name {
    max-width: 100%;
    margin-top: calc(var(--u) * 4);
    padding: 0 calc(var(--u) * 6);
    overflow: hidden;
    font-size: var(--ls-text-small);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-mute);
  }

  .earned .prince-name {
    color: var(--ls-ink);
  }
</style>
