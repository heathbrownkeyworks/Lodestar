<script>
  // What the page tells of the skill, or of the chosen perk while the keys are in the tree.
  // Of a skill: its level, how far the next one is, its perks taken, how often it was made legendary, what
  // effects add to it, and the game's line about it.
  // Of a perk: its rank, its state, what the rank does (and what the rank the player has does), and what
  // taking it asks for, each with a mark for met or not. The game's markup in a text is read by
  // @lodestar/ui/markup and never handed to the browser. A long text is cut short and fades out at its foot.
  //   skill    the skill's row of the game's list
  //   node     the chosen perk's node, or null for the skill itself
  //   told     tree.js's stateOf(node), with the perk
  //   leads    the names of the perks one of which leads to it
  //   points   the perks the player may take
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import { figure } from '@lodestar/ui';
  import { segments } from '@lodestar/ui/markup';
  import { artOf, groupOf, nameOf, part } from './names.js';

  let { skill, node = null, told = null, leads = [], points = 0 } = $props();

  const counted = (value) => typeof value === 'number' && isFinite(value);
  const perkName = (rank) => (typeof rank?.name === 'string' && rank.name.trim()) || 'Unnamed';

  // Marks a text that does not fit its box, so that it fades out at its foot.
  const clipped = (element) => void element.classList.toggle('cut', element.scrollHeight > element.clientHeight + 1);

  const base = $derived(counted(skill.level) ? skill.level - (counted(skill.mod) ? skill.mod : 0) : null);
  const percent = $derived(`${Math.round(part(skill.progress) * 100)}%`);

  // The rank the player has, when it is not the one shown.
  const held = $derived(told && told.taken > 0 && told.next ? told.ranks[told.taken - 1] : null);
  const does = $derived(segments(told?.shown?.description));
  const now = $derived(segments(held?.description));
  const about = $derived(segments(skill.description));

  const states = {
    taken: { label: 'Taken', tone: 'gain' },
    part: { label: 'Can go further', tone: 'plain' },
    can: { label: 'Can be taken', tone: 'warm' },
    not: { label: 'Not yet', tone: 'ice' },
  };

  // What the next rank asks for: [{ text, met, note }].
  const needs = $derived.by(() => {
    if (!told?.next) return [];
    const list = [];
    const level = told.next.level;
    if (level > 0) {
      const met = !told.lacks.includes('level');
      list.push({ text: `${nameOf(skill)} ${figure(level)}`, met, note: !met && skill.mod && base !== null ? `It is ${figure(base)} without effects.` : '' });
    }
    if (leads.length) list.push({ text: leads.length > 1 ? `One of: ${leads.join(', ')}` : leads[0], met: !told.lacks.includes('way') });
    if (told.lacks.includes('other')) list.push({ text: 'Other requirements', met: false });
    list.push({ text: points > 0 ? `One of your ${figure(points)} ${points === 1 ? 'perk' : 'perks'} to spend` : 'A perk to spend', met: points > 0 });
    return list;
  });
</script>

{#snippet prose(runs, quiet)}
  <p class="part prose" class:quiet use:clipped>{#each runs as run}{#if run.strong}<strong>{run.text}</strong>{:else}{run.text}{/if}{/each}</p>
{/snippet}

<div class="card">
  {#if node && told}
    <Panel art="perk" kicker={told.ranks.length > 1 ? `Rank ${Math.min(told.taken + 1, told.ranks.length)} of ${told.ranks.length}` : 'Perk'} title={perkName(told.shown)} tone="deep" flush>
      <div class="told">
        <div class="part marks"><Tag label={states[told.state].label} tone={states[told.state].tone} /></div>

        {#if !told.ranks.length}
          <p class="part prose quiet">The game says nothing of this perk.</p>
        {/if}
        {#if does.length}{@render prose(does, false)}{/if}
        {#if now.length}
          <div class="part cap">The rank you have</div>
          {@render prose(now, true)}
        {/if}

        {#if needs.length}
          <div class="part">
            <div class="cap">It asks for</div>
            <ul class="needs">
              {#each needs as need}
                <li class="need" class:met={need.met}>
                  <span class="mark"><Icon name={need.met ? 'check' : 'close'} size={15} /></span>
                  <span class="what">{need.text}{#if need.note}<span class="why">{need.note}</span>{/if}</span>
                </li>
              {/each}
            </ul>
          </div>
        {/if}
      </div>
    </Panel>
  {:else}
    <Panel art={artOf(skill)} kicker={groupOf(skill).word || 'Skill'} title={nameOf(skill)} tone="deep" flush>
      <div class="told">
        <div class="part figures">
          {#if counted(skill.level)}
            <div class="lead">
              <div class="amount" class:gain={skill.mod > 0} class:loss={skill.mod < 0}>{figure(skill.level)}</div>
              <div class="cap">Level</div>
            </div>
          {/if}
          {#if skill.perks?.of > 0}
            <div class="fact">
              <Art name="perk" size={30} />
              <div><div class="amount">{figure(skill.perks.taken)} of {figure(skill.perks.of)}</div><div class="cap">Perks</div></div>
            </div>
          {/if}
          {#if skill.legendary > 0}
            <div class="fact">
              <Art name="best" size={30} />
              <div><div class="amount">{figure(skill.legendary)}</div><div class="cap">Legendary</div></div>
            </div>
          {/if}
        </div>

        {#if counted(skill.progress)}
          <div class="part">
            <Meter slim tone="warm" label={counted(skill.level) ? `To level ${figure(skill.level + 1)}` : 'To the next perk'} text={percent} value={part(skill.progress)} max={1} />
          </div>
        {/if}

        {#if skill.mod || skill.canLegendary}
          <div class="part marks">
            {#if skill.mod > 0}<Tag label="Raised by {figure(skill.mod)}" art="buff" tone="gain" />{/if}
            {#if skill.mod < 0}<Tag label="Lowered by {figure(-skill.mod)}" art="debuff" tone="loss" />{/if}
            {#if skill.canLegendary}<Tag label="Can be made legendary" art="best" tone="warm" />{/if}
          </div>
        {/if}

        {#if about.length}{@render prose(about, false)}{/if}
      </div>
    </Panel>
  {/if}
</div>

<style>
  .card {
    display: flex;
    flex-direction: column;
    width: 100%;
    max-height: 100%;
    min-height: 0;
  }

  .card > :global(.panel) {
    min-height: 0;
  }

  /* A name of one long word breaks; Panel ends a name of more than two lines in an ellipsis. */
  .card :global(h2) {
    overflow-wrap: break-word;
  }

  .told {
    display: flex;
    flex-direction: column;
    min-height: calc(var(--u) * 14);
    overflow: hidden;
  }

  /* Each thing the card tells, with the plate's margin round them all. */
  .part {
    flex: none;
    margin: calc(var(--u) * 18) var(--ls-s5) 0;
  }

  .part:first-child {
    margin-top: var(--ls-s5);
  }

  .part:last-child {
    margin-bottom: calc(var(--u) * 28);
  }

  .figures {
    display: flex;
    flex-wrap: wrap;
    align-items: flex-end;
    gap: calc(var(--u) * 12) calc(var(--u) * 28);
  }

  .lead {
    margin-right: auto;
  }

  .fact {
    display: flex;
    align-items: center;
  }

  .fact :global(.art) {
    margin-right: calc(var(--u) * 8);
  }

  .amount {
    font-size: var(--ls-text-subhead);
    line-height: 1.2;
    white-space: nowrap;
    color: var(--ls-ink);
  }

  .lead .amount {
    font-size: var(--ls-text-display);
    line-height: 1;
  }

  .amount.gain {
    color: var(--ls-gain);
  }

  .amount.loss {
    color: var(--ls-loss);
  }

  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
  }

  .marks {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 8);
  }

  /* What it does, in words. A text gives way when the card is at its limit, and is never more than nine
     lines: what does not fit fades out. */
  .prose {
    position: relative;
    flex: 0 1 auto;
    min-height: calc(var(--u) * 29);
    max-height: calc(var(--u) * 261);
    overflow: hidden;
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    white-space: pre-line;
    overflow-wrap: break-word;
    color: var(--ls-ink-2);
  }

  .prose strong {
    font-weight: 600;
    color: var(--ls-ink);
  }

  .prose.quiet {
    max-height: calc(var(--u) * 100);
    margin-top: calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .prose:global(.cut)::after {
    content: '';
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: calc(var(--u) * 44);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .96));
  }

  /* What taking it asks for, each with a mark: met in green, missing in red. */
  .needs {
    margin: calc(var(--u) * 8) 0 0;
    padding: 0;
    list-style: none;
  }

  .need {
    display: flex;
    align-items: flex-start;
    padding: calc(var(--u) * 5) 0;
    font-size: var(--ls-text-small);
    line-height: 1.3;
    color: var(--ls-ink);
  }

  .mark {
    flex: none;
    margin: calc(var(--u) * 3) calc(var(--u) * 10) 0 0;
    color: var(--ls-loss);
  }

  .need.met .mark {
    color: var(--ls-gain);
  }

  .need.met .what {
    color: var(--ls-ink-2);
  }

  .what {
    min-width: 0;
    overflow-wrap: break-word;
  }

  .why {
    display: block;
    color: var(--ls-mute);
  }
</style>
