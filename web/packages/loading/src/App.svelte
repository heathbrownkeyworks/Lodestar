<script>
  // The loading screen's overlay: what the game's loading menu drew over the art (the level meter, the tip),
  // drawn by Lodestar instead. The art stays the game's, so the page keeps to the edges: the character at the
  // bottom left, the five highest skills at the bottom centre, gold and followers above the bottom right
  // loading spinner, and the day, the place and the tracked quest at the top right. A save that is loading
  // has only its header, so only the character and the loading spinner are drawn, with where the save was
  // made and the time played. A new game has no character yet (RaceMenu comes after the load), so it draws
  // Lodestar's seal and a line in the character's place alongside the loading spinner.
  // The plugin sends it all on 'loading' as JSON as the screen opens, and an empty text when it closes
  // (docs/contracts/loading.md). The page sends nothing.
  import { onMount } from 'svelte';
  import { bridge, connectCore, figure } from '@lodestar/ui';
  import Art from '@lodestar/ui/Art.svelte';
  import Clock from '@lodestar/ui/Clock.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Readout from '@lodestar/ui/Readout.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import AstrolabeSpinner from './AstrolabeSpinner.svelte';
  import { raceArt, skillArt, played, clipped } from './words.js';

  const MOST_FOLLOWERS = 6; // past this, the last line says how many more

  let shown = $state(null);

  bridge.onRaw('loading', (raw) => {
    shown = raw ? JSON.parse(raw) : null;
  });

  const save = $derived(shown?.kind === 'save');
  const fresh = $derived(shown?.kind === 'new');
  const level = $derived(Number.isFinite(shown?.level) ? shown.level : 0);
  const progress = $derived(Math.min(Math.max(Number(shown?.progress) || 0, 0), 1));
  const skills = $derived((shown?.skills ?? []).slice(0, 5));
  const followers = $derived(shown?.followers ?? []);
  const listed = $derived(followers.length > MOST_FOLLOWERS ? followers.slice(0, MOST_FOLLOWERS - 1) : followers);
  const more = $derived(followers.length - listed.length);
  const notes = $derived(
    [
      shown?.perks > 0 && { art: 'perk', text: shown.perks === 1 ? 'Perk point' : 'Perk points', count: figure(shown.perks) },
      shown?.souls > 0 && { art: 'dragon-soul', text: shown.souls === 1 ? 'Dragon soul' : 'Dragon souls', count: figure(shown.souls) },
      shown?.bounty?.gold > 0 && {
        art: 'bounty',
        text: shown.bounty.hold ? `Bounty in ${clipped(shown.bounty.hold, 28)}` : 'Bounty',
        count: figure(shown.bounty.gold),
      },
    ].filter(Boolean),
  );
  // The level first: a mod's race name may be long, and is the part cut.
  const standing = $derived(fresh ? 'New game' : [level ? `Level ${level}` : '', shown?.race].filter(Boolean).join('  ·  '));
  const time = $derived(save ? played(shown?.played) : '');
  const corner = $derived(!save && (shown?.day || shown?.date || shown?.location || shown?.quest));

  onMount(() => connectCore());
</script>

{#if shown}
  <div class="overlay" class:save>
    <div class="shade"></div>

    {#if corner}
      <header class="corner">
        {#if shown.day || shown.date}
          <Clock day={shown.day ?? ''} date={shown.date ?? ''} art={shown.night ? 'moons' : 'sun'} />
        {/if}
        {#if shown.location}
          <div class="place">
            <span class="where">{clipped(shown.location, 48)}</span>
            <span class="pin"><Art name="map-player" size={26} /></span>
          </div>
        {/if}
        {#if shown.quest?.name}
          <div class="quest">
            <div class="quest-words">
              <div class="quest-name">{clipped(shown.quest.name, 48)}</div>
              {#if shown.quest.objective}<div class="objective">{clipped(shown.quest.objective, 150)}</div>{/if}
            </div>
            <span class="quest-art"><Art name={shown.quest.art || 'quest-misc'} size={44} glow /></span>
          </div>
        {/if}
      </header>
    {/if}

    <footer class="band">
      <section class="who">
        <div class="person">
          <span class="race"><Art name={fresh ? 'lodestar' : raceArt(shown.raceId, shown.sex)} size={78} glow lit /></span>
          <div class="names">
            <div class="name">{fresh ? 'A new life begins' : shown.name || 'Prisoner'}</div>
            {#if standing}<div class="standing">{standing}</div>{/if}
          </div>
        </div>

        {#if save}
          <div class="facts">
            {#if shown.location}<Readout art="load" text={clipped(shown.location, 44)} />{/if}
            {#if time}<Readout art="wait" text={time} />{/if}
          </div>
        {:else}
          {#if level}
            <div class="meter">
              <Meter value={progress} max={1} tone="warm" label={`To level ${level + 1}`} text={`${Math.floor(progress * 100)}%`} />
            </div>
          {/if}
          {#if notes.length}
            <div class="notes">
              {#each notes as note}<Readout art={note.art} text={note.text} count={note.count} />{/each}
            </div>
          {/if}
        {/if}
      </section>

      {#if !save && skills.length}
        <section class="skills" aria-label="Highest skills">
          {#each skills as skill, i}
            {#if i}<span class="divide"></span>{/if}
            <div class="skill">
              <Art name={skillArt(skill.id)} size={58} glow />
              <div class="skill-level">{skill.level}</div>
              <div class="skill-name">{clipped(skill.name, 26)}</div>
            </div>
          {/each}
        </section>
      {/if}

      {#if !save && (Number.isFinite(shown.gold) || followers.length)}
        <section class="purse">
          {#if Number.isFinite(shown.gold)}
            <div class="gold">
              <span class="coin">{figure(shown.gold)}</span>
              <span class="gold-word">Gold</span>
              <Art name="gold" size={46} glow />
            </div>
          {/if}
          {#if followers.length}
            <div class="company">
              <Rule soft />
              <div class="kicker">{followers.length === 1 ? 'Follower' : `Followers  ·  ${followers.length}`}</div>
              {#each listed as follower}
                <div class="follower">
                  <span class="who-name">{follower.name || 'Someone'}</span>
                  {#if follower.level}<span class="follower-level">{follower.level}</span>{/if}
                  <Art name="follower" size={24} />
                </div>
              {/each}
              {#if more}<div class="follower more">and {more} more</div>{/if}
            </div>
          {/if}
        </section>
      {/if}
    </footer>

    <div class="spinner-slot">
      <AstrolabeSpinner size={64} />
    </div>
  </div>
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Where things stand is in full units of a 1080-line screen (--uf); what they are drawn with is at the UI
     scale (--u). */
  .overlay {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    -webkit-font-smoothing: antialiased;
    animation: ls-fade var(--ls-t3) var(--ls-ease-out) backwards;
  }

  /* A dark band rising from the bottom edge, so the words read over bright art. The top corner has only the
     text's own shadow. */
  .shade {
    position: absolute;
    left: 0;
    right: 0;
    bottom: 0;
    height: calc(var(--uf) * 440);
    background: linear-gradient(
      180deg,
      rgba(var(--ls-shadow-rgb), 0) 0%,
      rgba(var(--ls-shadow-rgb), .42) 45%,
      rgba(var(--ls-shadow-rgb), .78) 100%
    );
  }

  /* The bottom: three groups standing on one line, the skills in the middle. */
  .band {
    position: absolute;
    left: calc(var(--uf) * 72);
    right: calc(var(--uf) * 72);
    bottom: calc(var(--uf) * 56);
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) backwards;
  }

  /* The character. */
  .who {
    flex: none;
    width: calc(var(--u) * 440);
  }

  .person {
    display: flex;
    align-items: center;
  }

  .race {
    margin-right: calc(var(--u) * 16);
  }

  .names {
    flex: 1;
    min-width: 0;
  }

  .name {
    overflow: hidden;
    font-size: var(--ls-text-title);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-tight);
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .standing,
  .kicker,
  .skill-name,
  .gold-word,
  .quest-name {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .standing {
    overflow: hidden;
    margin-top: calc(var(--u) * 6);
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .meter {
    margin-top: calc(var(--u) * 18);
  }

  .notes,
  .facts {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 6) calc(var(--u) * 22);
    margin-top: calc(var(--u) * 14);
  }

  .facts {
    flex-direction: column;
    gap: calc(var(--u) * 8);
    margin-top: calc(var(--u) * 18);
  }

  /* The five highest skills, apart by fading rules. Lined up from the top, so a name on two lines leaves the
     icons and levels in a row; each name has room for two. */
  .skills {
    display: flex;
    align-items: flex-start;
    padding: 0 calc(var(--u) * 24);
  }

  .skill {
    display: flex;
    flex-direction: column;
    align-items: center;
    width: calc(var(--u) * 118);
    text-align: center;
  }

  .skill-level {
    margin-top: calc(var(--u) * 6);
    font-size: calc(var(--u) * 34);
    font-weight: 500;
    line-height: 1;
    color: var(--ls-gold-lit);
  }

  .skill-name {
    margin-top: calc(var(--u) * 8);
    height: calc(var(--u) * 34);
    overflow: hidden;
    font-size: calc(var(--u) * 13);
    line-height: 1.3;
    color: var(--ls-ink-2);
  }

  .divide {
    flex: none;
    align-self: stretch;
    width: 1px;
    margin: calc(var(--u) * 10) calc(var(--u) * 4) calc(var(--u) * 20);
    background: linear-gradient(180deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .45), rgba(var(--ls-gold-rgb), 0));
  }

  /* Gold and the followers, set to the right edge above the bottom-right loading spinner. */
  .purse {
    flex: none;
    width: calc(var(--u) * 360);
    margin-bottom: calc(var(--u) * 84);
    text-align: right;
  }

  /* Bottom-right loading spinner shown on all load screens (travel, save, new game). */
  .spinner-slot {
    position: absolute;
    right: calc(var(--uf) * 72);
    bottom: calc(var(--uf) * 48);
    display: flex;
    align-items: center;
    justify-content: center;
    animation: ls-fade var(--ls-t4) var(--ls-ease-out) backwards;
  }

  .gold {
    display: flex;
    align-items: center;
    justify-content: flex-end;
  }

  .coin {
    font-size: calc(var(--u) * 38);
    font-weight: 500;
    line-height: 1;
  }

  .gold-word {
    margin: 0 calc(var(--u) * 12) 0 calc(var(--u) * 10);
  }

  .company {
    margin-top: calc(var(--u) * 12);
  }

  .kicker {
    margin: calc(var(--u) * 8) 0 calc(var(--u) * 6);
  }

  .follower {
    display: flex;
    align-items: center;
    justify-content: flex-end;
    height: calc(var(--u) * 30);
    font-size: var(--ls-text-body);
  }

  .who-name {
    overflow: hidden;
    max-width: calc(var(--u) * 260);
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .follower-level {
    margin: 0 calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .follower :global(.art) {
    margin-left: calc(var(--u) * 2);
  }

  .follower.more {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  /* The top right: the day, the place and the tracked quest. */
  .corner {
    position: absolute;
    top: calc(var(--uf) * 48);
    right: calc(var(--uf) * 72);
    display: flex;
    flex-direction: column;
    align-items: flex-end;
    width: calc(var(--u) * 520);
    text-align: right;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) backwards;
  }

  .place {
    display: flex;
    align-items: center;
    margin-top: calc(var(--u) * 14);
    font-size: var(--ls-text-subhead);
  }

  .pin {
    margin-left: calc(var(--u) * 12);
  }

  .quest {
    display: flex;
    align-items: flex-start;
    margin-top: calc(var(--u) * 16);
  }

  .quest-words {
    min-width: 0;
  }

  .objective {
    margin-top: calc(var(--u) * 4);
    font-size: var(--ls-text-body);
    line-height: 1.35;
    color: var(--ls-ink-2);
    overflow-wrap: break-word;
    word-wrap: break-word;
  }

  .quest-art {
    margin-left: calc(var(--u) * 12);
  }
</style>
