<script module>
  // How tall the last card's body was. A card that still waits for the game keeps that height: its heading
  // would otherwise drop to the foot of the screen and climb back each time the selection moves.
  let lastHeight = 0;
</script>

<script>
  // The selected item's card: what the game tells of it besides its place in the list. Under the heading,
  // the figure that matters most for the kind stands large (damage, armor rating, a spell's cost, an effect's
  // time left) with weight and value beside it; then a weapon's charge as a bar and a soul gem's soul as
  // five stones, the marks of its state, what it does in words, an ingredient's four effects, a shout's
  // three words, and the chance of taking it from a pocket. A field the game did not send, or sent empty,
  // shows nothing. The game's markup in a text is read by markup.js and never handed to the browser.
  // Nothing in the card scrolls: a long text is cut short and fades out at its foot.
  //   card   the game's card for the item (docs/contracts/items-shared.md), or null until it is in
  //   row    the item's row of the list: its name ('text'), and its 'weight' and 'value' where the list has them
  //   kind   { art, word }: what kind of thing it is (kinds.js)
  //   gains  for the Currently Equipped card: what changes if the player swaps this for the item they look at,
  //          by figure ({ damage, armor, weight, value }: the looked-at one's less this one's). Each is drawn
  //          beside its figure, green when the swap is better (more damage, armor or value, less weight) and red
  //          when worse
  //   brief  only what weighs the item against another: its figures, charge, marks and effects. The card
  //          keeps no height for the next one
  import Panel from './Panel.svelte';
  import Art from './Art.svelte';
  import Meter from './Meter.svelte';
  import Tag from './Tag.svelte';
  import { figure } from '../index.js';
  import { segments } from '../markup.js';
  import { onUnit } from '../unit.js';

  let { card = null, row, kind, gains = null, brief = false } = $props();
  let body = $state();
  // The height this card keeps until the game has answered.
  const held = lastHeight;

  // The kinds of card the game has ('type') that the page asks about by name.
  const ARMOR = 1;
  const WEAPON = 2;
  const SPELL = 7;
  const SOUL_GEM = 12;

  const souls = ['Empty', 'Petty', 'Lesser', 'Common', 'Greater', 'Grand'];
  // The skill a spell asks for, from the least 'castLevel' that is called so.
  const levels = [[100, 'Master'], [75, 'Expert'], [50, 'Adept'], [25, 'Apprentice'], [0, 'Novice']];

  const said = (value) => typeof value === 'string' && value.trim() !== '';
  const counted = (value) => typeof value === 'number' && isFinite(value);

  // Seconds in plain words, to the two largest parts: "5 hours 59 minutes".
  function lasting(seconds) {
    let left = Math.round(seconds);
    const parts = [];
    for (const [size, name] of [[86400, 'day'], [3600, 'hour'], [60, 'minute'], [1, 'second']]) {
      const count = Math.floor(left / size);
      left -= count * size;
      if (count) parts.push(`${figure(count)} ${name}${count === 1 ? '' : 's'}`);
      else if (parts.length) break;
      if (parts.length === 2) break;
    }
    return parts.join(' ');
  }

  // Marks a text that does not fit its box, so that it fades out at its foot.
  function clipped(node, _trigger) {
    const check = () => {
      node.classList.toggle('cut', node.scrollHeight > node.clientHeight + 1);
    };
    check();
    const unwatch = onUnit(check);
    const watch = window.ResizeObserver ? new ResizeObserver(check) : null;
    watch?.observe(node);
    return {
      update() {
        check();
      },
      destroy() {
        unwatch();
        watch?.disconnect();
      },
    };
  }

  const c = $derived(card ?? {});

  // What stands large: [{ art, value, cap, spoken }]. An armor rating of none is not armor, and only a spell
  // says that it costs nothing.
  const leads = $derived.by(() => {
    const list = [];
    if (counted(c.damage)) list.push({ key: 'damage', art: 'damage', value: figure(c.damage), cap: 'Damage' });
    // Compared with armor, armor of no rating (a ring, clothes) says so.
    if (c.armor > 0 || (counted(gains?.armor) && counted(c.armor)))
      list.push({ key: 'armor', art: 'armor-rating', value: figure(c.armor), cap: said(c.skillText) ? c.skillText : 'Armor' });
    if (counted(c.spellCost) && (c.spellCost > 0 || c.type === SPELL)) list.push({ art: 'magicka', value: figure(c.spellCost), cap: 'Cost' });
    if (c.timeRemaining > 0) list.push({ art: 'wait', value: lasting(c.timeRemaining), cap: 'Left', spoken: true });
    return list;
  });

  // What stands beside it: [{ art, value, cap }]. The list's row has the weight and the value of an item
  // whose card has neither.
  const facts = $derived.by(() => {
    const list = [];
    const level = counted(c.castLevel) && levels.find(([from]) => c.castLevel >= from);
    const weight = c.weight ?? row.weight;
    const value = c.value ?? row.value;
    if (said(c.skillText) && !(c.armor > 0)) list.push({ value: c.skillText, cap: 'Skill' });
    // The heading says a spell's school already, when the list files it under one.
    if (said(c.magicSchoolName) && c.magicSchoolName.toLowerCase() !== kind.word.toLowerCase()) list.push({ value: c.magicSchoolName, cap: 'School' });
    if (level) list.push({ value: level[1], cap: 'Level' });
    if (c.castTime > 0) list.push({ value: `${figure(c.castTime)} s`, cap: 'Cast time' });
    if (counted(weight)) list.push({ key: 'weight', art: 'weight', value: figure(weight), cap: 'Weight' });
    if (counted(value)) list.push({ key: 'value', art: 'gold', value: figure(value), cap: 'Value' });
    return list;
  });

  // Skyrim's RE::ItemCard::SetItem emits 'charge' as 0..100 current charge percentage (and 'usedCharge' as
  // post-strike percent). Legacy phase-1 harness fixtures store raw charge points (> 100) with 'usedCharge' as
  // current points. Handle both cleanly so 0% drained weapons still display a charge bar.
  const charge = $derived.by(() => {
    if (!counted(c.charge) || c.charge < 0) return null;
    if (c.charge <= 100) return { left: Math.round(c.charge), of: 100, percent: true };
    return { left: counted(c.usedCharge) ? Math.min(c.charge, Math.max(0, c.usedCharge)) : c.charge, of: c.charge, percent: false };
  });
  // An empty soul gem says that it is empty; nothing else does.
  const soul = $derived(counted(c.soulLVL) && (c.soulLVL > 0 || c.type === SOUL_GEM) ? c.soulLVL : null);

  const effects = $derived(segments(c.effects));
  const description = $derived(segments(c.description));
  const lore = $derived(said(c.lore) ? c.lore.split('\n').map((line) => line.trim()).filter(Boolean) : []);
  // A weapon or a piece of armor that does something is enchanted.
  const enchanted = $derived((c.type === WEAPON || c.type === ARMOR) && effects.length > 0);
  const enchantStatus = $derived(row.enchantStatus ?? c.enchantStatus ?? '');
  const teachesSkill = $derived(said(row.teachesSkill) ? row.teachesSkill : said(c.teachesSkill) ? c.teachesSkill : '');
  const skillArt = $derived(row.skillArt ?? c.skillArt ?? 'skill-up');
  const readBook = $derived(Boolean(row.read || c.read));

  // An ingredient's effects, in the game's order. One not yet learned is an empty text.
  const traits = $derived([c.itemEffect0, c.itemEffect1, c.itemEffect2, c.itemEffect3].filter((trait) => typeof trait === 'string'));

  // A shout's words: [{ dragon, meaning, open, wait }]. A shout's 'spellCost' is each word's recharge in
  // seconds, with commas between.
  const words = $derived.by(() => {
    const waits = typeof c.spellCost === 'string' ? c.spellCost.split(',') : [];
    return [0, 1, 2]
      .filter((at) => said(c[`dragonWord${at}`]) || said(c[`word${at}`]))
      .map((at) => ({ dragon: c[`dragonWord${at}`], meaning: c[`word${at}`], open: !!c[`unlocked${at}`], wait: waits[at] }));
  });

  // What a swap changes of a figure: '+14' or '−3', and whether that is better. None when nothing changes.
  function gainOf(key) {
    const by = gains?.[key];
    if (!counted(by)) return null;
    const step = Math.round(by * 100) / 100;
    if (step === 0) return null;
    return { text: `${step > 0 ? '+' : '−'}${figure(Math.abs(step))}`, better: key === 'weight' ? step < 0 : step > 0 };
  }

  // Once the card is drawn, its height is what the next card waits at: to the fraction of a pixel, as units
  // at the UI scale seldom come out whole, and a rounded height moves the heading.
  $effect(() => {
    if (card && body && !brief) lastHeight = body.getBoundingClientRect().height;
  });
</script>

{#snippet gain(key)}
  {@const by = gainOf(key)}
  {#if by}<span class="gain" class:better={by.better} class:worse={!by.better}>{by.text}</span>{/if}
{/snippet}

{#snippet prose(runs, quiet)}
  <p class="part prose" class:quiet use:clipped={{ runs, quiet, card }}>{#each runs as run}{#if run.strong}<strong>{run.text}</strong>{:else}{run.text}{/if}{/each}</p>
{/snippet}

<div class="itemcard {row.stolen || c.stolen ? 'stolen' : (row.tint ?? '')}" class:brief>
  <Panel art={kind.art} kicker={kind.word} title={row.text.trim() || 'Unnamed'} tone="deep" flush>
    <div class="told" bind:this={body} style:min-height={card ? null : `${held}px`}>
      {#if card}
        {#if leads.length || facts.length}
          <div class="part figures" class:plain={!leads.length}>
            {#each leads as lead}
              <div class="lead" class:spoken={lead.spoken}>
                <Art name={lead.art} size={52} glow />
                <div class="figure">
                  <div class="amount">{lead.value}{@render gain(lead.key)}</div>
                  <div class="cap">{lead.cap}</div>
                </div>
              </div>
            {/each}
            {#each facts as fact}
              <div class="fact">
                {#if fact.art}<Art name={fact.art} size={30} />{/if}
                <div class="figure">
                  <div class="amount">{fact.value}{@render gain(fact.key)}</div>
                  <div class="cap">{fact.cap}</div>
                </div>
              </div>
            {/each}
          </div>
        {/if}

        {#if charge}
          <div class="part"><Meter slim tone="magicka" label="Charge" text={charge.percent ? `${figure(charge.left)}%` : `${figure(charge.left)} of ${figure(charge.of)}`} value={charge.left} max={charge.of} /></div>
        {/if}

        {#if soul !== null && !brief}
          <div class="part soul">
            <div class="said"><span class="cap">Soul</span><span class="size">{souls[soul] ?? figure(soul)}</span></div>
            <div class="sizes">{#each souls.slice(1) as size, at (size)}<span class="size-step" class:lit={at < soul}></span>{/each}</div>
          </div>
        {/if}

        {#if row.quest || c.quest || enchanted || enchantStatus || teachesSkill || readBook || c.stolen || c.poisoned}
          <div class="part marks">
            {#if row.quest || c.quest}<Tag label="Quest Item" art="quest-marker" tone="warm" />{/if}
            {#if enchantStatus === 'learnable'}<Tag label="Enchanted · Learnable" art="disenchant" tone="warm" />
            {:else if enchantStatus === 'known'}<Tag label="Enchanted · Known" art="enchanted" tone="ice" />
            {:else if enchanted}<Tag label="Enchanted" art="enchanted" tone="ice" />{/if}
            {#if teachesSkill}<Tag label="Teaches {teachesSkill}" art={skillArt} tone="gain" />{/if}
            {#if readBook}<Tag label="Read" icon="eye" tone="ice" />{/if}
            {#if c.poisoned}<Tag label="Poisoned" art="poisoned" tone="gain" />{/if}
            {#if c.stolen}<Tag label="Stolen" art="stolen" tone="loss" />{/if}
          </div>
        {/if}

        {#if effects.length}{@render prose(effects, false)}{/if}

        {#if traits.length && !brief}
          <div class="part">
            <div class="cap">Effects</div>
            <ul class="traits">
              {#each traits as trait}
                <li class="trait" class:unknown={!said(trait)}><span class="pip"></span><span class="name">{said(trait) ? trait : 'Unknown'}</span></li>
              {/each}
            </ul>
          </div>
        {/if}

        {#if words.length && !brief}
          <div class="part">
            <div class="cap">Words of power</div>
            <ol class="words">
              {#each words as word}
                <li class="word" class:locked={!word.open}>
                  <Art name={word.open ? 'word-of-power' : 'locked'} size={46} glow={word.open} dim={!word.open} />
                  <span class="dragon">{word.dragon}</span>
                  <span class="meaning">{word.meaning}</span>
                  {#if said(word.wait)}<span class="wait">Recharge {word.wait.trim()} s</span>{/if}
                </li>
              {/each}
            </ol>
          </div>
        {/if}

        {#if description.length && !brief}{@render prose(description, effects.length > 0)}{/if}

        {#if lore.length && !brief}
          <div class="part lore">
            <div class="lore-head">
              <span class="lore-ico"><Art name="cat-books" size={18} /></span>
              <span class="lore-cap">Lore</span>
            </div>
            <div class="lore-body" use:clipped={{ lore, card }}>
              {#each lore as para, idx (idx)}
                <p class="lore-para">{para}</p>
              {/each}
            </div>
          </div>
        {/if}

        {#if counted(c.pickpocketChance) && !brief}
          <div class="part">
            <Meter
              slim
              art="pocket"
              tone={c.pickpocketChance >= 67 ? 'stamina' : c.pickpocketChance >= 34 ? 'warm' : 'loss'}
              label="Chance to take it unseen"
              text="{figure(c.pickpocketChance)}%"
              value={c.pickpocketChance}
              max={100}
            />
          </div>
        {/if}
      {/if}
    </div>
  </Panel>
</div>

<style>
  /* The card keeps under the height of the sheet it stands on (about 920 units) by itself: the limit its box
     has there does not reach inside. Past it the plate stops growing and the texts give way. The limit is the
     sheet's, a frame's, in full units (--uf). */
  /* The item's name in its tint (Row.svelte), as in the list. */
  .enchanted :global(h2) {
    color: var(--ls-enchanted);
  }

  .consumable :global(h2) {
    color: var(--ls-consumable);
  }

  .stolen :global(h2) {
    color: var(--ls-stolen);
  }

  .loss :global(h2) {
    color: var(--ls-loss);
  }

  .itemcard {
    display: flex;
    flex-direction: column;
    width: 100%;
    max-height: calc(var(--uf) * 900);
  }

  /* A name of one long word breaks; Panel ends a name of more than two lines in an ellipsis. */
  .itemcard :global(h2) {
    overflow-wrap: break-word;
  }

  /* What the card tells under its heading. A card with nothing to tell keeps a foot under its heading's
     rule. */
  .told {
    display: flex;
    flex-direction: column;
    min-height: calc(var(--u) * 14);
    overflow: hidden;
  }

  /* Each thing the card tells, with the plate's margin round them all. */
  .part {
    flex: none;
    margin: calc(var(--u) * 20) var(--ls-s5) 0;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .part:first-child {
    margin-top: var(--ls-s5);
  }

  .part:last-child {
    margin-bottom: calc(var(--u) * 28);
  }

  /* The figures: the one that matters most at the left, the rest at the right. Too many for one line go on
     to a second. A line under them parts them from what the card says in words. */
  .figures {
    display: flex;
    flex-wrap: wrap;
    align-items: flex-end;
    justify-content: flex-end;
    gap: calc(var(--u) * 14) calc(var(--u) * 26);
    padding-bottom: calc(var(--u) * 20);
    background: linear-gradient(90deg, rgba(var(--stone), .5), rgba(255, 255, 255, .16) 30%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .figures:last-child {
    padding-bottom: 0;
    background: none;
  }

  .figures.plain {
    justify-content: flex-start;
  }

  .lead,
  .fact {
    display: flex;
    align-items: center;
    min-width: 0;
    max-width: 100%;
  }

  .lead {
    margin-right: auto;
  }

  .lead :global(.art) {
    margin-right: calc(var(--u) * 14);
  }

  .fact :global(.art) {
    margin-right: calc(var(--u) * 8);
  }

  .figure {
    min-width: 0;
  }

  .amount {
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    line-height: 1.2;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: var(--ls-ink);
  }

  .lead .amount {
    font-size: var(--ls-text-title);
    line-height: 1.05;
  }

  /* What a swap changes of a figure, after it: small, in green when better and red when worse. */
  .gain {
    display: inline-block;
    margin-left: calc(var(--u) * 8);
    padding: 0 calc(var(--u) * 7);
    border-radius: calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    font-weight: 600;
    line-height: 1.5;
    letter-spacing: .02em;
    vertical-align: calc(var(--u) * 2);
  }

  .lead .gain {
    font-size: var(--ls-text-body);
    vertical-align: calc(var(--u) * 6);
  }

  .gain.better {
    color: var(--ls-gain);
    background: rgba(var(--ls-gain-rgb), .12);
    border: 1px solid rgba(var(--ls-gain-rgb), .28);
  }

  .gain.worse {
    color: var(--ls-loss);
    background: rgba(var(--ls-loss-rgb), .12);
    border: 1px solid rgba(var(--ls-loss-rgb), .28);
  }

  /* The Currently Equipped card stands over the selected item's and gives way to it: a long text of its own is
     cut shorter. */
  .brief {
    max-height: calc(var(--uf) * 420);
  }

  /* A lead in words (an effect's time left) is not a number to be read at a glance. */
  .lead.spoken .amount {
    font-size: var(--ls-text-heading);
    line-height: 1.25;
  }

  .cap {
    overflow: hidden;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-overflow: ellipsis;
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
  }

  /* A soul gem's soul: its size in a word, and as many of five stones lit. */
  .said {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 8);
  }

  .size {
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .sizes {
    display: flex;
  }

  .size-step {
    flex: 1;
    height: calc(var(--u) * 7);
    border-radius: calc(var(--u) * 4);
    background: rgba(255, 255, 255, .1);
  }

  .size-step + .size-step {
    margin-left: calc(var(--u) * 6);
  }

  .size-step.lit {
    background: linear-gradient(180deg, rgba(255, 255, 255, .6), rgba(255, 255, 255, .1) 42%, rgba(0, 0, 0, .3)), rgb(var(--stone));
    box-shadow: 0 0 calc(var(--u) * 12) calc(var(--u) * -2) rgba(var(--stone), .9);
  }

  .marks {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 8);
  }

  /* What it does, in words. A text gives way when the card is at its limit, and is never more than eight
     lines: what does not fit fades out. */
  .prose {
    position: relative;
    flex: 0 1 auto;
    min-height: 0;
    max-height: calc(var(--u) * 232);
    overflow: hidden;
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    white-space: pre-line;
    overflow-wrap: break-word;
    color: var(--ls-ink-2);
  }

  .marks + .prose {
    margin-top: calc(var(--u) * 12);
  }

  .prose strong {
    font-weight: 600;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 10) rgba(var(--stone), .45);
  }

  /* What the game says of it beside what it does: a book's subject, a note. */
  .prose.quiet {
    max-height: calc(var(--u) * 100);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .prose:global(.cut)::after {
    content: '';
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: 60%;
    max-height: calc(var(--u) * 52);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), 0), rgba(var(--ls-canvas-rgb), .96));
  }

  /* An ingredient's effects: one to a line, each with a stone before it. One not yet learned has an empty
     setting. */
  .traits,
  .words {
    margin: calc(var(--u) * 6) 0 0;
    padding: 0;
    list-style: none;
  }

  .trait {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 38);
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
    background: linear-gradient(90deg, rgba(255, 255, 255, .09), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .trait:last-child {
    background: none;
  }

  .pip {
    flex: none;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin: 0 calc(var(--u) * 16) 0 calc(var(--u) * 5);
    border: 1px solid rgb(var(--stone));
    box-sizing: border-box;
    background: rgb(var(--stone));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--stone), .9);
    transform: rotate(45deg);
  }

  .name {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .unknown {
    color: var(--ls-faint);
  }

  .unknown .pip {
    border-color: var(--ls-faint);
    background: none;
    box-shadow: none;
  }

  /* A shout's words: three steps side by side, joined by a line that is lit as far as the words are
     unlocked. */
  .words {
    display: flex;
    margin-top: calc(var(--u) * 14);
  }

  .word {
    position: relative;
    display: flex;
    flex: 1 1 0;
    flex-direction: column;
    align-items: center;
    min-width: 0;
    text-align: center;
  }

  .word + .word::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * 23);
    right: calc(50% + var(--u) * 34);
    width: calc(100% - var(--u) * 68);
    height: 1px;
    background: linear-gradient(90deg, rgba(var(--stone), .35), rgba(var(--stone), .9));
  }

  .word.locked::before {
    background: var(--ls-hairline);
  }

  .dragon,
  .meaning,
  .wait {
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .dragon {
    margin-top: calc(var(--u) * 8);
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    letter-spacing: .12em;
    text-transform: uppercase;
    color: var(--ls-ink);
  }

  .meaning {
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .wait {
    margin-top: calc(var(--u) * 4);
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .locked .dragon,
  .locked .meaning,
  .locked .wait {
    color: var(--ls-faint);
  }

  /* LoreBox callout: theme-aware hairline wash, warm/ivory kicker, literary EB Garamond italic prose. */
  .lore {
    padding: calc(var(--u) * 12) calc(var(--u) * 14) calc(var(--u) * 13) calc(var(--u) * 16);
    border-left: 2px solid rgba(var(--ls-warm-rgb), .52);
    background: var(--ls-wash-soft);
  }

  .lore-head {
    display: flex;
    align-items: center;
    margin-bottom: calc(var(--u) * 6);
  }

  .lore-ico {
    flex: none;
    display: flex;
    align-items: center;
    margin-right: calc(var(--u) * 7);
    opacity: .88;
  }

  .lore-cap {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-warm);
  }

  .lore-body {
    position: relative;
    max-height: calc(var(--uf) * 210);
    overflow: hidden;
  }

  .lore-body:global(.cut)::after {
    content: '';
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: calc(var(--u) * 34);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), 0), var(--ls-plate-deep));
    pointer-events: none;
  }

  .lore-para {
    margin: 0;
    font-family: var(--ls-font-book);
    font-style: italic;
    font-size: calc(var(--u) * 19);
    line-height: 1.42;
    color: var(--ls-ink-2);
  }

  .lore-para + .lore-para {
    margin-top: calc(var(--u) * 8);
  }
</style>
