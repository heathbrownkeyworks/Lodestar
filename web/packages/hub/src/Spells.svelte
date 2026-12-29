<script>
  // A follower's second tab (Follower Character Sheets): the spells they can cast, a column for each of the five
  // schools of magic, and their powers in a sixth when they have any. In a column the spells run from Novice to
  // Master, each with its tier and its magicka cost (a second's, for one held). A long column scrolls with the wheel.
  //   spells   the plugin's spells of a follower: [{ name, school, tier, cost, perSecond }] (docs/contracts/hub.md)
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import { whole } from './sheet.js';

  let { spells = [] } = $props();

  const schools = [
    { id: 'alteration', label: 'Alteration', art: 'skill-alteration' },
    { id: 'conjuration', label: 'Conjuration', art: 'skill-conjuration' },
    { id: 'destruction', label: 'Destruction', art: 'skill-destruction' },
    { id: 'illusion', label: 'Illusion', art: 'skill-illusion' },
    { id: 'restoration', label: 'Restoration', art: 'skill-restoration' },
  ];
  const powers = { id: 'power', label: 'Powers', art: 'cat-powers' };
  const tiers = { novice: 'Novice', apprentice: 'Apprentice', adept: 'Adept', expert: 'Expert', master: 'Master' };

  const columns = $derived([...schools, ...(spells.some((spell) => spell.school === 'power') ? [powers] : [])]);
  const of = (school) => spells.filter((spell) => spell.school === school);
</script>

<div class="spells">
  <Panel art="hub-magic" kicker="By school of magic" title="Spells">
    {#snippet aside()}<span class="count"><b>{whole(spells.filter((spell) => spell.school !== 'power').length)}</b> spells</span>{/snippet}
    {#if spells.length}
      <div class="columns" style:--columns={columns.length}>
        {#each columns as school (school.id)}
          {@const list = of(school.id)}
          <div class="column" class:none={!list.length}>
            <div class="head">
              <Art name={school.art} size={44} glow={list.length > 0} dim={!list.length} />
              <span class="label">{school.label}</span>
              <span class="many">{whole(list.length)}</span>
            </div>
            <div class="list">
              <ScrollArea step={60}>
                {#each list as spell, i (`${spell.name}|${i}`)}
                  <div class="spell">
                    <span class="name" title={spell.name}>{spell.name}</span>
                    <span class="under">
                      <span class="tier {spell.tier}">{tiers[spell.tier] ?? ''}</span>
                      {#if school.id !== 'power'}
                        <span class="cost"><b>{whole(spell.cost)}</b>{spell.perSecond ? ' a second' : ''}</span>
                      {/if}
                    </span>
                  </div>
                {:else}
                  <div class="nothing">None</div>
                {/each}
              </ScrollArea>
            </div>
          </div>
        {/each}
      </div>
    {:else}
      <div class="middle">
        <Empty art="empty-magic" title="No spells." note="They know no spell of any school, and have no powers." />
      </div>
    {/if}
  </Panel>
</div>

<style>
  .spells {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  .spells > :global(.panel) {
    flex: 1;
    min-height: 0;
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

  .columns {
    display: grid;
    flex: 1;
    grid-template-columns: repeat(var(--columns), minmax(0, 1fr));
    min-height: 0;
    gap: calc(var(--u) * 22);
  }

  .column {
    display: flex;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  .head {
    display: flex;
    align-items: center;
    flex: none;
    margin-bottom: calc(var(--u) * 8);
    padding-bottom: calc(var(--u) * 6);
    gap: calc(var(--u) * 8);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .none .head {
    color: var(--ls-mute);
  }

  .label {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .many {
    flex: none;
    font-size: var(--ls-text-small);
    letter-spacing: normal;
    color: var(--ls-ink-2);
  }

  .list {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  .spell {
    display: flex;
    flex-direction: column;
    padding: calc(var(--u) * 8) calc(var(--u) * 4);
    background: linear-gradient(90deg, rgba(255, 255, 255, .1), rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .name {
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .under {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .tier {
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
  }

  .tier.expert,
  .tier.master {
    color: var(--ls-gold-lit);
  }

  .cost {
    white-space: nowrap;
  }

  .cost b {
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: rgb(var(--ls-ice-rgb));
  }

  .nothing {
    padding: calc(var(--u) * 8) calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
  }
</style>
