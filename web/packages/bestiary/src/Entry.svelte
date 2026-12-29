<script>
  // A creature's entry: its picture standing in a pool of light, its variants, what is written of it, and what it
  // resists, what it fears and what it leaves behind. The counters the Bestiary keeps stand at the heading's right:
  // the kills always, as in the Bestiary's own menu, the summons and transformations once there are some.
  //   creature    the plugin's creature: { id, category, name, variants }
  //   variant     the variant shown, one of creature.variants
  //   variantAt   its place
  //   category    the category's name, as the page shows it
  //   picture     the variant's picture: a URL, null for none, undefined while it is coming
  //   ask         (key): asks the plugin for a picture
  //   onvariant   (index): the player picked a variant with the mouse
  // scroll(by) moves the text a step: the keys' and the pad's way to read on.
  import { figure } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import { named, trait, lootIcon } from './lore.js';

  let { creature, variant, variantAt = 0, category = '', picture, ask, onvariant } = $props();

  let area = $state();

  export function scroll(by) {
    return area?.scroll(by) ?? false;
  }

  $effect(() => {
    if (variant.picture && picture === undefined) ask(variant.picture);
  });

  const counters = $derived(
    [
      { art: 'damage', label: 'Slain', value: variant.kills, always: true },
      { art: 'summon', label: 'Summoned', value: variant.summons },
      { art: 'werewolf', label: 'Transformed', value: variant.transforms },
    ].filter((c) => c.always || c.value > 0),
  );

  const count = $derived(creature.variants.length);
  // The heading names the variant; the creature it is a kind of stands beside the category, when it is another.
  const title = $derived(named(variant.name) || named(creature.name) || named(variant.id));
  const kindOf = $derived(named(creature.name));
  const kicker = $derived(kindOf && kindOf !== title ? `${category} · ${kindOf}` : category);

  const resist = $derived(variant.resist);
  const weak = $derived(variant.weak);
  const loot = $derived(variant.loot);
</script>

{#snippet traits(list, tone)}
  {#if list === null}
    <span class="unknown">Not recorded</span>
  {:else if !list.length}
    <span class="unknown">None</span>
  {:else}
    {#each list as item}
      {@const t = trait(item.type)}
      <span class="trait {tone}" class:immune={item.immune}>
        <Art name={t.art} size={28} />
        <span class="word">{t.label}</span>
        {#if item.immune}<span class="immune-mark">Immune</span>{/if}
      </span>
    {/each}
  {/if}
{/snippet}

<Panel {kicker} {title}>
  {#snippet aside()}
    <div class="counters">
      {#each counters as c}
        <span class="counter">
          <Art name={c.art} size={30} glow />
          <span class="value">{figure(c.value)}</span>
          <span class="label">{c.label}</span>
        </span>
      {/each}
    </div>
  {/snippet}

  <div class="entry">
    <div class="stage">
      <div class="pool"></div>
      {#key variant.id}
        <div class="figure">
          {#if picture}
            <img src={picture} alt="" draggable="false" />
          {:else if picture === null || !variant.picture}
            <span class="missing"><Icon name="eye" size={40} /><span>No picture</span></span>
          {/if}
        </div>
      {/key}
      <div class="floor"></div>

      {#if count > 1}
        <div class="kinds" aria-label="Variants">
          <button class="step" aria-label="Previous variant" onclick={() => onvariant((variantAt - 1 + count) % count)}><Icon name="left" size={20} /></button>
          <div class="kind">
            <span class="name">{named(variant.name) || named(variant.id)}</span>
            {#if count <= 12}
              <span class="pips">
                {#each creature.variants as v, i (v.id)}
                  <button class="pip" class:on={i === variantAt} class:fresh={v.unread} aria-label={named(v.name) || named(v.id)} onclick={() => onvariant(i)}></button>
                {/each}
              </span>
            {:else}
              <span class="of">{variantAt + 1} of {count}</span>
            {/if}
          </div>
          <button class="step" aria-label="Next variant" onclick={() => onvariant((variantAt + 1) % count)}><Icon name="right" size={20} /></button>
        </div>
      {/if}
    </div>

    <div class="lore">
      <section class="part story">
        <div class="cap"><span class="word">Lore</span><span class="line"></span></div>
        <div class="text">
          {#key variant.id}
            <ScrollArea bind:this={area}>
              {#if variant.description}
                <p>{variant.description}</p>
              {:else}
                <p class="quiet">Nothing is written of this creature.</p>
              {/if}
            </ScrollArea>
          {/key}
        </div>
      </section>

      <div class="facts">
        <section class="part">
          <div class="cap"><span class="word">Resists</span><span class="line"></span></div>
          <div class="traits">{@render traits(resist, 'gain')}</div>
        </section>
        <section class="part">
          <div class="cap"><span class="word">Weak to</span><span class="line"></span></div>
          <div class="traits">{@render traits(weak, 'loss')}</div>
        </section>
        <section class="part loot">
          <div class="cap"><span class="word">Loot</span><span class="line"></span></div>
          <div class="traits">
            {#if loot === null}
              <span class="unknown">Not recorded</span>
            {:else if !loot.length}
              <span class="unknown">Nothing</span>
            {:else}
              {#each loot as thing}
                <span class="trait"><Art name={lootIcon(thing.icon)} size={28} /><span class="word">{named(thing.name)}</span></span>
              {/each}
            {/if}
          </div>
        </section>
      </div>
    </div>
  </div>
</Panel>

<style>
  /* The counters at the heading's right: each a lit icon, a figure and its word under a quiet rule. */
  .counters {
    display: flex;
    gap: var(--ls-s6);
  }

  .counter {
    display: grid;
    grid-template-columns: auto auto;
    grid-template-rows: auto auto;
    align-items: center;
    column-gap: var(--ls-s2);
  }

  .counter :global(.art) {
    grid-row: 1 / 3;
  }

  .counter .value {
    font-size: var(--ls-text-subhead);
    font-weight: 400;
    line-height: 1;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
  }

  .counter .label {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .entry {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  /* The picture's side: a pool of cold light, the creature in it, its shadow on the ground, and its variants
     under it. */
  .stage {
    position: relative;
    display: flex;
    flex-direction: column;
    flex: none;
    width: 42%;
    min-width: 0;
  }

  .pool {
    position: absolute;
    top: 4%;
    right: 0;
    bottom: 18%;
    left: 0;
    background:
      radial-gradient(ellipse 50% 46% at 50% 54%, rgba(var(--ls-ice-rgb), .2), rgba(var(--ls-ice-rgb), 0) 70%),
      radial-gradient(ellipse 34% 30% at 50% 60%, rgba(var(--ls-aurora-a-rgb), .1), rgba(var(--ls-aurora-a-rgb), 0) 80%);
    pointer-events: none;
  }

  .figure {
    position: relative;
    z-index: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    min-height: 0;
    animation: ls-fade var(--ls-t3) var(--ls-ease-out) both;
  }

  .figure img {
    max-width: 96%;
    max-height: 100%;
    object-fit: contain;
    filter: drop-shadow(0 calc(var(--u) * 10) calc(var(--u) * 14) rgba(0, 0, 0, .75));
  }

  .missing {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    opacity: .7;
  }

  .floor {
    flex: none;
    height: calc(var(--u) * 18);
    margin: calc(var(--u) * -30) 14% 0;
    border-radius: 50%;
    background: radial-gradient(ellipse at 50% 50%, rgba(0, 0, 0, .55), rgba(0, 0, 0, 0) 70%);
  }

  /* The variants, one at a time under the picture: its name lit between two arrows, and under it a pip for each
     (a warm one for a variant not yet read), or "3 of 22" when there are too many for pips. */
  .kinds {
    position: relative;
    z-index: 1;
    display: flex;
    align-items: center;
    flex: none;
    margin-top: var(--ls-s4);
  }

  .kinds button {
    margin: 0;
    padding: 0;
    border: 0;
    font: inherit;
    background: none;
    cursor: pointer;
  }

  .step {
    display: flex;
    flex: none;
    padding: var(--ls-s2) var(--ls-s3) !important;
    color: var(--ls-mute);
    transition: color var(--ls-t2) ease;
  }

  .step:hover {
    color: var(--ls-ink);
  }

  .kind {
    display: flex;
    flex-direction: column;
    align-items: center;
    flex: 1;
    min-width: 0;
    gap: calc(var(--u) * 8);
  }

  .kind .name {
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-small);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .45);
  }

  .pips {
    display: flex;
    gap: calc(var(--u) * 8);
  }

  .pip {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    border-radius: 50%;
    background: rgba(255, 255, 255, .22) !important;
    transition: background var(--ls-t2) ease, box-shadow var(--ls-t2) ease;
  }

  .pip.fresh {
    background: rgba(var(--ls-warm-rgb), .8) !important;
  }

  .pip.on {
    background: var(--ls-ink) !important;
    box-shadow: 0 0 calc(var(--u) * 8) var(--ls-glow-near);
  }

  .of {
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  /* The words' side: the lore, then the three lists of facts side by side. */
  .lore {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
    min-height: 0;
    margin-left: var(--ls-s7);
  }

  .part {
    display: flex;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  /* The lore takes what it needs, and scrolls past what the plate can give it; the facts follow it. */
  .story {
    flex: 0 1 auto;
    min-height: calc(var(--u) * 160);
  }

  .text {
    display: flex;
    flex: 1;
    min-height: 0;
    padding-left: calc(var(--u) * 4);
  }

  .text p {
    max-width: calc(var(--u) * 980);
    margin: 0;
    white-space: pre-wrap;
    font-size: var(--ls-text-body);
    line-height: 1.65;
    color: var(--ls-ink-2);
  }

  .text p.quiet {
    color: var(--ls-mute);
  }

  .facts {
    display: flex;
    flex: none;
    gap: var(--ls-s6);
    margin-top: var(--ls-s6);
  }

  .facts .part {
    flex: 1 1 0;
  }

  .facts .loot {
    flex: 1.3 1 0;
  }

  .cap {
    display: flex;
    align-items: flex-end;
    flex: none;
    margin-bottom: var(--ls-s3);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    white-space: nowrap;
  }

  .cap .line {
    flex: 1;
    height: 1px;
    margin: 0 0 calc(var(--u) * 6) var(--ls-s3);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0));
  }

  .traits {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s1);
  }

  /* A fact: its painted icon and its words. What it resists reads cool, what it fears warm; immunity is marked
     in gold. */
  .trait {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    min-width: 0;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .trait .word {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .trait.gain .word {
    color: var(--ls-ink);
  }

  .trait.loss .word {
    color: var(--ls-loss);
  }

  .immune-mark {
    flex: none;
    margin-left: auto;
    padding: 0 calc(var(--u) * 7);
    border: 1px solid rgba(var(--ls-gold-rgb), .5);
    border-radius: calc(var(--u) * 3);
    font-size: calc(var(--u) * 12);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    line-height: calc(var(--u) * 20);
    color: var(--ls-gold-lit);
  }

  .unknown {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }
</style>
