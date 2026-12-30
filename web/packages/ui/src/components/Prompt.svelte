<script>
  // What the crosshair is on, in a small window (the HUD holds it at the lower right of the screen): the
  // thing's name, its numbers, a few lines about it, and, once it is near enough to use, the key and what the
  // key would do to it.
  //   name         what, or who, it is
  //   art          a painted icon (Art.svelte) before the name
  //   note         a quieter word after the name: 'Empty', a count
  //   stats        [{ art, text }] under the name: a damage, a weight and a value
  //   facts        [{ art, text, tone }] the lines about it: 'Level 24 · Nord', 'Locked · Expert'. tone is ''
  //                (plain), 'foe', 'friend', 'warn' (a lock, a grudge), 'crime' (whose it is), 'good' or 'mute'
  //   keys, pad    the key and the pad's control (Hint.svelte): it shows the one for what was used last
  //   device       'auto', or 'keys' or 'pad' to show one whatever was used last
  //   verb         'Talk', 'Take', 'Open', 'Steal'. With no verb and nothing to press the window has no key
  //                row: the thing is too far off to use, or the game names it with no deed (a door's
  //                destination)
  //   crime        doing it is a crime: the deed is red, and the window's light with it
  //   part         'whole': the plate and its words. A window that keeps one plate while its words change (the
  //                HUD's) draws them apart: 'words', with no plate but the room round them, and 'plate', the
  //                plate alone, filling its box
  //   opacity      how solid the window plate is, 0 to 100 (default 30); only the plate changes, not the words
  import Art from './Art.svelte';
  import Hint from './Hint.svelte';

  let { keys = ['E'], pad = ['A'], device = 'auto', verb = '', name = '', art = '', note = '', stats = [], facts = [], lore = '', crime = false, secondary = null, part = 'whole', opacity = 30 } = $props();

  const acts = $derived(!!(verb || keys.length || pad.length || secondary?.label));
  const loreText = $derived(typeof lore === 'string' ? lore.trim() : '');
  const alpha = $derived(Math.min(100, Math.max(0, Number.isFinite(opacity) ? opacity : 30)) / 100);
</script>

{#if part === 'plate'}
  <div class="plate fill" class:crime style:opacity={alpha}></div>
{:else}
  <div class="prompt" class:plate={part === 'whole'} class:crime>
    <div class="what">
      {#if art}<span class="art"><Art name={art} size={40} glow /></span>{/if}
      <span class="name">{name}</span>
      {#if note}<span class="note">{note}</span>{/if}
    </div>
    {#if stats.length || facts.length || loreText || acts}<span class="line"></span>{/if}
    {#if stats.length}
      <div class="stats">
        {#each stats as stat, at}
          {#if at}<span class="dot"></span>{/if}
          {#if stat.art}<span class="mark"><Art name={stat.art} size={22} /></span>{/if}
          <span>{stat.text}</span>
        {/each}
      </div>
    {/if}
    {#if facts.length}
      <div class="facts">
        {#each facts as fact}
          <div class="fact is-{fact.tone || 'plain'}">
            {#if fact.art}<span class="mark"><Art name={fact.art} size={22} /></span>{:else}<span class="pip"></span>{/if}
            <span class="words">{fact.text}</span>
          </div>
        {/each}
      </div>
    {/if}
    {#if loreText}
      <div class="lore">
        <span class="lore-text">{loreText}</span>
      </div>
    {/if}
    {#if acts}
      <div class="act">
        {#if verb || keys.length || pad.length}<Hint label={verb} {keys} {pad} {device} />{/if}
        {#if secondary?.label}
          <span class="secondary" class:is-crime={!!secondary.crime}><Hint label={secondary.label} keys={secondary.keys ?? []} pad={[]} device="keys" join="+" /></span>
        {/if}
      </div>
    {/if}
  </div>
{/if}

<style>
  .prompt {
    display: inline-flex;
    flex-direction: column;
    align-items: stretch;
    min-width: calc(var(--u) * 240);
    max-width: calc(var(--u) * 460);
    box-sizing: border-box;
    padding: calc(var(--u) * 12) calc(var(--u) * 18) calc(var(--u) * 13);
    border: 1px solid transparent;
    text-align: left;
    text-shadow: var(--ls-text-shadow);
  }

  /* A small plate of dark stone in a gold rim, dark enough to read over snow, rimmed and lit enough to be
     found in a cave. */
  .plate {
    --light: var(--ls-gold-rgb);
    box-sizing: border-box;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 4);
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .08), rgba(255, 255, 255, 0) 42%) padding-box,
      linear-gradient(180deg, rgba(34, 30, 24, .94), rgba(13, 11, 9, .94)) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 26) calc(var(--u) * -8) rgba(var(--light), .55);
  }

  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  .crime {
    --light: var(--ls-stone-ruby-rgb);
  }

  .what,
  .stats,
  .fact {
    display: flex;
    align-items: center;
    min-width: 0;
  }

  .art {
    margin: calc(var(--u) * -4) calc(var(--u) * 10) calc(var(--u) * -4) calc(var(--u) * -4);
  }

  .name {
    min-width: 0;
    overflow: hidden;
    font-size: calc(var(--u) * 24);
    line-height: var(--ls-leading-heading);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .note {
    flex: none;
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .line {
    height: 1px;
    margin: calc(var(--u) * 7) 0 calc(var(--u) * 2);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .85), rgba(var(--ls-gold-rgb), .35) 60%, rgba(var(--ls-gold-rgb), 0));
  }

  .stats {
    margin-top: calc(var(--u) * 6);
    overflow: hidden;
    font-size: var(--ls-text-small);
    font-weight: 500;
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .mark {
    flex: none;
    margin-right: calc(var(--u) * 6);
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 11);
    background: rgb(var(--ls-gold-rgb));
    transform: rotate(45deg);
  }

  .facts {
    margin-top: calc(var(--u) * 5);
  }

  .fact {
    --tone: var(--ls-gold-rgb);
    margin-top: calc(var(--u) * 3);
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink-2);
  }

  .words {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  /* A line with no icon of its own is marked by a small stone in its tone, where the icon would be. */
  .pip {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: 0 calc(var(--u) * 14) 0 calc(var(--u) * 8);
    background: rgb(var(--tone));
    box-shadow: 0 0 calc(var(--u) * 6) rgba(var(--tone), .8);
    transform: rotate(45deg);
  }

  .is-foe {
    --tone: var(--ls-stone-ruby-rgb);
    color: #f09a92;
  }

  .is-friend {
    --tone: var(--ls-stone-emerald-rgb);
    color: #8fe0ab;
  }

  .is-warn {
    --tone: var(--ls-stone-amber-rgb);
    color: #f2c77e;
  }

  .is-crime {
    --tone: var(--ls-stone-ruby-rgb);
    color: var(--ls-loss);
  }

  .is-good {
    --tone: var(--ls-stone-turquoise-rgb);
    color: var(--ls-gain);
  }

  .is-mute {
    --tone: 150, 150, 150;
    color: var(--ls-mute);
  }

  /* The key and the deed, at the foot, once the thing can be used. */
  .act {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 14);
    margin-top: calc(var(--u) * 9);
    padding-top: calc(var(--u) * 8);
    border-top: 1px solid rgba(var(--ls-gold-rgb), .22);
  }

  .secondary.is-crime :global(.label) {
    color: var(--ls-loss) !important;
  }

  .secondary:not(.is-crime) :global(.label) {
    color: var(--ls-ink) !important;
  }

  .act :global(.hint) {
    padding: 0;
  }

  .act :global(.label) {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink);
  }

  .crime .act :global(.label) {
    color: var(--ls-loss);
  }

  /* Compact world-item LoreBox excerpt: literary italic serif with subtle theme-warm left hairline. */
  .lore {
    margin-top: calc(var(--u) * 8);
    padding: calc(var(--u) * 5) calc(var(--u) * 8) calc(var(--u) * 5) calc(var(--u) * 10);
    border-left: 2px solid rgba(var(--ls-warm-rgb), .52);
    background: var(--ls-wash-soft);
  }

  .lore-text {
    display: -webkit-box;
    -webkit-line-clamp: 3;
    -webkit-box-orient: vertical;
    max-height: calc(var(--u) * 72);
    overflow: hidden;
    font-family: var(--ls-font-book);
    font-style: italic;
    font-size: calc(var(--u) * 17);
    line-height: 1.35;
    color: var(--ls-ink-2);
  }
</style>
