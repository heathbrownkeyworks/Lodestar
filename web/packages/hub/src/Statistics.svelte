<script>
  // The Character Sheet's first tab: who the character is, what they can take and what they can deal, and
  // their eighteen skills. Three plates side by side: the character (a medallion of their race, ringed by the
  // way to the next level, with their body under it), the fight (armor, the six resistances, the weapons in
  // hand), and the skills in the game's three groups.
  //   sheet   the plugin's character (docs/contracts/hub.md, update { character }), or a follower's (update
  //           { followers }). The medallion holds their portrait (the player's race icon until theirs is
  //           taken). A follower has nothing of what only the player has (the way to the next level, perk points,
  //           dragon souls, trainings, a skill's progress and legendary marks): under each of their skills is its
  //           level out of 100 instead, and their three best skills are lit in gold.
  import { portraitUrl } from '@lodestar/ui/paths';
  import Portrait from '@lodestar/ui/Portrait.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Dial from './Dial.svelte';
  import { whole, one, two, percent, part, raceArt, groups, resistances, vitals, weaponArt, hands, beasts } from './sheet.js';

  let { sheet } = $props();

  // The medallion's ring: 48 marks, a longer one at every fourth, as the compass rose's.
  const ring = 92;
  const round = (n) => Math.round(n * 100) / 100;
  const ticks = Array.from({ length: 48 }, (_, i) => {
    const turn = (i * Math.PI) / 24;
    const from = ring + (i % 4 ? 3 : 0);
    const to = ring + (i % 4 ? 7 : 11);
    return { x1: round(Math.cos(turn) * from), y1: round(Math.sin(turn) * from), x2: round(Math.cos(turn) * to), y2: round(Math.sin(turn) * to), long: i % 4 === 0 };
  });
  const arcRadius = 82;
  const arcWhole = 2 * Math.PI * arcRadius;

  const follower = $derived(!!sheet.follower);
  const toNext = $derived(follower ? 0 : part(sheet.xp, sheet.xpNeeded));
  const ready = $derived(!follower && sheet.xpNeeded > 0 && sheet.xp >= sheet.xpNeeded && !sheet.sleepToLevelUp);
  const sleepReady = $derived(!follower && !!sheet.sleepToLevelUp);
  const beast = $derived(beasts[sheet.beast]);
  const over = $derived(sheet.burden.carried > sheet.burden.capacity);
  const armorShown = $derived(Math.min(sheet.defence.damageResist.value, sheet.defence.damageResist.cap));
  const armorOver = $derived(sheet.defence.damageResist.value > sheet.defence.damageResist.cap);
  const skillsOf = (group) => sheet.skills.filter((skill) => skill.group === group);
  // A follower's three best skills, by level: what they are good at.
  const best = $derived(follower ? new Set([...sheet.skills].sort((a, b) => b.level - a.level).slice(0, 3).map((skill) => skill.id)) : new Set());

  const tallies = $derived(follower ? [] : [
    { id: 'perks', art: 'perk', value: whole(sheet.perks), label: sheet.perks === 1 ? 'Perk point' : 'Perk points', lit: sheet.perks > 0 },
    { id: 'souls', art: 'dragon-soul', value: whole(sheet.dragonSouls), label: sheet.dragonSouls === 1 ? 'Dragon soul' : 'Dragon souls', lit: sheet.dragonSouls > 0 },
    { id: 'trainings', art: 'train', value: `${whole(sheet.trainings.used)} of ${whole(sheet.trainings.max)}`, label: 'Trained this level', lit: false },
  ]);
</script>

<div class="stats">
  <!-- The character -->
  <div class="col hero-col">
    <Panel tone="deep">
      <div class="hero">
        <div class="medallion" class:ready>
          <svg viewBox="-110 -110 220 220" aria-hidden="true">
            <circle class="glow" r="70" />
            <circle class="rim" r={ring} />
            {#each ticks as tick}<line class="tick" class:long={tick.long} x1={tick.x1} y1={tick.y1} x2={tick.x2} y2={tick.y2} />{/each}
            <circle class="groove" r={arcRadius} />
            <g transform="rotate(-90)">
              <circle class="band" r={arcRadius} stroke-dasharray={arcWhole} stroke-dashoffset={arcWhole * (1 - toNext)} />
              <circle class="arc" r={arcRadius} stroke-dasharray={arcWhole} stroke-dashoffset={arcWhole * (1 - toNext)} />
            </g>
            <circle class="face" r="70" />
          </svg>
          {#if follower || sheet.file}
            <span class="likeness"><Portrait src={portraitUrl(sheet.file ?? '')} /></span>
          {:else}
            <span class="race"><Art name={raceArt(sheet.raceId)} size={112} glow lit /></span>
          {/if}
          <span class="plaque">
            <span class="word">Level</span>
            <b>{whole(sheet.level)}</b>
          </span>
        </div>

        <h2 class="name" title={sheet.name}>{sheet.name}</h2>
        <div class="kin">
          <span class="race-name">{sheet.race}</span>
          {#if beast}<Tag label={beast.label} art={beast.art} tone="loss" />{/if}
        </div>
        {#if !follower}
        <div class="next" class:ready>
          {#if ready}
            <Art name="level-up" size={26} glow />Ready to level up
          {:else if sleepReady}
            <Art name="sleep" size={26} />Sleep in a bed to level up
          {:else if sheet.xpNeeded > 0}
            {whole(sheet.xp)} of {whole(sheet.xpNeeded)} to level {whole(sheet.level + 1)}
          {/if}
        </div>

        <div class="tallies">
          {#each tallies as tally (tally.id)}
            <div class="tally" class:lit={tally.lit}>
              <Art name={tally.art} size={40} glow={tally.lit} dim={!tally.lit} />
              <b>{tally.value}</b>
              <span>{tally.label}</span>
            </div>
          {/each}
        </div>
        {/if}
      </div>

      <div class="sub"><span>Body</span></div>
      <div class="vitals">
        {#each sheet.vitals as vital (vital.id)}
          {@const words = vitals[vital.id]}
          <div class="vital">
            <Meter value={vital.value} max={vital.max} tone={vital.id} art={words.art} label={words.label} text="{whole(vital.value)} / {whole(vital.max)}" />
            <div class="under">
              <span>{percent(vital.rate)} a second</span>
              {#if vital.max > vital.base}<span class="up">+{whole(vital.max - vital.base)} fortified</span>
              {:else if vital.max < vital.base}<span class="loss">−{whole(vital.base - vital.max)} reduced</span>{/if}
            </div>
          </div>
        {/each}
        <div class="vital">
          <Meter value={sheet.burden.carried} max={sheet.burden.capacity} tone={over ? 'loss' : 'warm'} art="carry" label="Carried" text="{whole(sheet.burden.carried)} / {whole(sheet.burden.capacity)}" />
          <div class="under">
            {#if over}<span class="loss">Over-encumbered by {whole(sheet.burden.carried - sheet.burden.capacity)}</span>
            {:else}<span>{whole(sheet.burden.capacity - sheet.burden.carried)} to spare</span>{/if}
          </div>
        </div>
      </div>

      <div class="moves">
        <div class="move"><Art name="follow" size={32} /><b>{percent(sheet.movement.speed)}</b><span>Speed</span></div>
        <div class="move"><Art name="skill-sneak" size={32} /><b>{percent(sheet.movement.noise)}</b><span>Noise</span></div>
        <div class="move"><Art name="word-of-power" size={32} /><b>{percent(sheet.movement.shoutRecovery)}</b><span>Shout cooldown</span></div>
      </div>

      {#if sheet.effects?.length}
        <div class="sub"><span>Active effects</span></div>
        <div class="effects">
          {#each sheet.effects as eff, i (`${eff.name}|${i}`)}
            <Tag label={eff.name} art={eff.art || (eff.harm ? 'debuff' : 'buff')} tone={eff.harm ? 'loss' : 'gain'} />
          {/each}
        </div>
      {/if}
    </Panel>
  </div>

  <!-- The fight -->
  <div class="col fight-col">
    <Panel art="armor-rating" kicker="Defence and attack" title="Combat">
      <div class="armor">
        <div class="rating">
          <b>{whole(sheet.defence.armor)}</b>
          <span>Armor rating</span>
        </div>
        <div class="taken">
          <Meter value={armorShown} max={sheet.defence.damageResist.cap} tone="ice" label="Damage blocked" text={percent(armorShown)} />
          <div class="under">
            {#if armorOver}<span class="up">At the {percent(sheet.defence.damageResist.cap)} cap, {percent(sheet.defence.damageResist.value)} before it</span>
            {:else}<span>The cap is {percent(sheet.defence.damageResist.cap)}</span>{/if}
          </div>
        </div>
      </div>

      <div class="dials">
        {#each sheet.defence.resists as resist (resist.id)}
          {@const words = resistances[resist.id]}
          {#if words}<Dial value={resist.value} cap={resist.cap} label={words.label} art={words.art} tone={words.tone} />{/if}
        {/each}
      </div>

      <div class="sub"><span>In hand</span>{#if sheet.offence.critChance > 0}<em>{percent(sheet.offence.critChance)} critical chance</em>{/if}</div>
      <div class="weapons">
        {#each sheet.offence.hands as weapon (weapon.hand)}
          <div class="weapon">
            <span class="icon"><Art name={weaponArt(weapon.kind)} size={58} glow /></span>
            <div class="what">
              <span class="hand">{weapon.kind === 'unarmed' ? 'Bare hands' : (hands[weapon.hand] ?? '')}</span>
              <span class="weapon-name" title={weapon.name}>{weapon.name}</span>
              {#if weapon.kind !== 'unarmed'}
                <span class="traits">Speed {two(weapon.speed)} · Reach {two(weapon.reach)} · Stagger {two(weapon.stagger)}</span>
              {/if}
            </div>
            <div class="damage"><b>{whole(weapon.damage)}</b><span>Damage</span></div>
          </div>
        {/each}
        {#if sheet.offence.arrow}
          <div class="weapon arrow">
            <span class="icon"><Art name="arrow" size={58} glow /></span>
            <div class="what">
              <span class="hand">Ammunition</span>
              <span class="weapon-name" title={sheet.offence.arrow.name}>{sheet.offence.arrow.name}</span>
            </div>
            <div class="damage"><b>{whole(sheet.offence.arrow.damage)}</b><span>Damage</span></div>
          </div>
        {/if}
      </div>
    </Panel>
  </div>

  <!-- The skills -->
  <div class="col skills-col">
    <Panel art="perk" kicker="Eighteen skills" title="Skills">
      <div class="groups">
        {#each groups as group (group.id)}
          <div class="group">
            <div class="group-head"><Art name={group.art} size={44} glow /><span>{group.label}</span></div>
            {#each skillsOf(group.id) as skill (skill.id)}
              {@const master = skill.level >= 100}
              <div class="skill" class:master class:best={best.has(skill.id)}>
                <span class="skill-art"><Art name="skill-{skill.id}" size={52} glow={master} /></span>
                <div class="skill-body">
                  <div class="skill-top">
                    <span class="skill-name" title={skill.name}>{skill.name}</span>
                    <b class="level" class:raised={skill.level > skill.base} class:loss={skill.level < skill.base}>{whole(skill.level)}</b>
                  </div>
                  <div class="skill-bar"><span class="fill" style:transform="scaleX({follower ? part(skill.level, 100) : part(skill.progress, 1)})"></span></div>
                  <div class="skill-foot">
                    {#if skill.mod}<span class="mod" class:loss={skill.mod < 0}>{skill.mod > 0 ? '+' : ''}{percent(skill.mod)}</span>{/if}
                    {#if skill.legendary > 0}<span class="legend" title="Made legendary">{#each Array.from({ length: Math.min(skill.legendary, 5) }) as _}<i></i>{/each}{#if skill.legendary > 5}<em>{whole(skill.legendary)}</em>{/if}</span>{/if}
                  </div>
                </div>
              </div>
            {/each}
          </div>
        {/each}
      </div>
    </Panel>
  </div>
</div>

<style>
  /* Lengths are the page's --u: units of a 1080-line screen at the UI scale. */
  .stats {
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

  .hero-col {
    flex: 0 0 calc(var(--u) * 470);
  }

  .fight-col {
    flex: 0 0 calc(var(--u) * 560);
  }

  /* Grows from nothing, so a long skill name cannot widen it (WebKit sizes a plain flex: 1 by its words). */
  .skills-col {
    flex: 1 1 0;
  }

  b {
    font-weight: 500;
  }

  /* A heading inside a plate: small capitals over a rule that fades out. */
  .sub {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin: calc(var(--u) * 20) 0 calc(var(--u) * 12);
    padding-bottom: calc(var(--u) * 6);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .sub em {
    font-style: normal;
    font-weight: 500;
    letter-spacing: normal;
    text-transform: none;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .under {
    display: flex;
    justify-content: space-between;
    margin-top: calc(var(--u) * 4);
    padding-left: calc(var(--u) * 58);
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .up {
    color: var(--ls-gold-lit);
  }

  .loss {
    color: var(--ls-loss);
  }

  /* ---- The character ---- */

  .hero {
    display: flex;
    flex-direction: column;
    align-items: center;
    text-align: center;
  }

  /* The medallion: the race's painted icon on a dark face, in a gold ring of marks, and inside the ring the
     way to the next level drawn in light. It is the one thing on the sheet that stands out. */
  .medallion {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 236);
    height: calc(var(--u) * 236);
    margin-top: calc(var(--u) * -4);
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) both;
  }

  .medallion svg {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: visible;
  }

  .medallion circle {
    fill: none;
  }

  .medallion .glow {
    fill: rgba(var(--ls-ice-rgb), .08);
    stroke: rgba(var(--ls-ice-rgb), .18);
    stroke-width: 26;
  }

  .rim {
    stroke: rgba(var(--ls-gold-rgb), .7);
    stroke-width: 1.2;
  }

  .tick {
    stroke: rgba(var(--ls-gold-rgb), .4);
    stroke-width: 1;
  }

  .tick.long {
    stroke: rgba(var(--ls-gold-rgb), .85);
  }

  .groove {
    stroke: rgba(255, 255, 255, .07);
    stroke-width: 6;
  }

  .band {
    stroke: rgba(var(--ls-ice-rgb), .22);
    stroke-width: 12;
  }

  .arc {
    stroke: rgb(var(--ls-ice-rgb));
    stroke-width: 4;
    stroke-linecap: round;
  }

  .ready .band {
    stroke: rgba(var(--ls-gold-rgb), .3);
  }

  .ready .arc {
    stroke: var(--ls-gold-lit);
  }

  .medallion .face {
    fill: rgba(var(--ls-shadow-rgb), .55);
    stroke: rgba(var(--ls-gold-rgb), .35);
    stroke-width: 1;
  }

  .race {
    position: relative;
    display: flex;
  }

  /* A follower's portrait fills the medallion's face. */
  .likeness {
    position: relative;
    display: flex;
    width: calc(var(--u) * 150);
    height: calc(var(--u) * 150);
  }

  /* The level on a plaque over the foot of the ring. */
  .plaque {
    position: absolute;
    bottom: calc(var(--u) * 2);
    left: 50%;
    display: flex;
    align-items: baseline;
    padding: calc(var(--u) * 4) calc(var(--u) * 16);
    transform: translateX(-50%);
    border: 1px solid rgba(var(--ls-gold-rgb), .8);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), .96), rgba(var(--ls-shadow-rgb), .96));
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-gold-rgb), .25);
    white-space: nowrap;
  }

  .plaque .word {
    margin-right: calc(var(--u) * 8);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .plaque b {
    font-size: calc(var(--u) * 26);
    line-height: 1;
    color: var(--ls-ink);
  }

  .name {
    max-width: 100%;
    margin: calc(var(--u) * 14) 0 0;
    overflow: hidden;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 40);
    font-weight: 300;
    letter-spacing: .05em;
    line-height: 1.1;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 30) rgba(var(--ls-ice-rgb), .45);
  }

  .kin {
    display: flex;
    align-items: center;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 6);
    gap: calc(var(--u) * 10);
  }

  .race-name {
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink-2);
  }

  .next {
    display: flex;
    align-items: center;
    min-height: calc(var(--u) * 26);
    margin-top: calc(var(--u) * 6);
    gap: calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .next.ready {
    font-weight: 600;
    color: var(--ls-gold-lit);
  }

  .tallies {
    display: flex;
    width: 100%;
    margin-top: calc(var(--u) * 14);
  }

  .tally {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    min-width: 0;
  }

  .tally + .tally {
    background: linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .12), rgba(255, 255, 255, 0)) left top / 1px 100% no-repeat;
  }

  .tally b {
    margin-top: calc(var(--u) * 4);
    font-size: calc(var(--u) * 22);
    line-height: 1.1;
    color: var(--ls-ink-2);
  }

  .tally.lit b {
    color: var(--ls-ink);
  }

  .tally span {
    max-width: 100%;
    overflow: hidden;
    font-size: var(--ls-text-caption);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-mute);
  }

  .vitals {
    display: flex;
    flex-direction: column;
    gap: calc(var(--u) * 12);
  }

  .moves {
    display: flex;
    margin-top: calc(var(--u) * 20);
    padding-top: calc(var(--u) * 14);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .12) 20%, rgba(255, 255, 255, .12) 80%, rgba(255, 255, 255, 0)) left top / 100% 1px no-repeat;
  }

  .move {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    min-width: 0;
  }

  .move b {
    margin-top: calc(var(--u) * 4);
    font-size: calc(var(--u) * 20);
    line-height: 1.1;
  }

  .move span {
    font-size: var(--ls-text-caption);
    white-space: nowrap;
    color: var(--ls-mute);
  }

  /* ---- The fight ---- */

  .armor {
    display: flex;
    align-items: center;
  }

  .rating {
    display: flex;
    flex: none;
    flex-direction: column;
    align-items: flex-start;
    min-width: calc(var(--u) * 150);
    margin-right: calc(var(--u) * 22);
  }

  .rating b {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 52);
    font-weight: 300;
    line-height: 1;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 26) rgba(var(--ls-ice-rgb), .4);
  }

  .rating span {
    margin-top: calc(var(--u) * 6);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .taken {
    flex: 1;
    min-width: 0;
  }

  .taken .under {
    padding-left: 0;
  }

  .dials {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    grid-template-rows: auto auto;
    row-gap: calc(var(--u) * 16);
    margin: calc(var(--u) * 26) 0 auto;
  }

  .weapons {
    display: flex;
    flex-direction: column;
    gap: calc(var(--u) * 10);
  }

  .weapon {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 8) calc(var(--u) * 14) calc(var(--u) * 8) calc(var(--u) * 6);
    border: 1px solid rgba(255, 255, 255, .08);
    background: linear-gradient(90deg, rgba(var(--ls-stone-ruby-rgb), .1), rgba(255, 255, 255, .02));
  }

  .weapon.arrow {
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .08), rgba(255, 255, 255, .02));
  }

  .icon {
    flex: none;
    display: flex;
    margin-right: calc(var(--u) * 12);
  }

  .what {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  .hand {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .weapon-name {
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .traits {
    font-size: var(--ls-text-caption);
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .damage {
    display: flex;
    flex: none;
    flex-direction: column;
    align-items: flex-end;
    margin-left: calc(var(--u) * 12);
  }

  .damage b {
    font-size: calc(var(--u) * 30);
    line-height: 1;
    color: var(--ls-ink);
  }

  .damage span {
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  /* ---- The skills ---- */

  .groups {
    display: flex;
    flex: 1;
    min-width: 0;
    gap: calc(var(--u) * 26);
  }

  .group {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  .group-head {
    display: flex;
    align-items: center;
    margin-bottom: calc(var(--u) * 10);
    padding-bottom: calc(var(--u) * 6);
    gap: calc(var(--u) * 8);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  /* The six rows share the plate's height. */
  .skill {
    display: flex;
    flex: 1;
    align-items: center;
    min-width: 0;
    max-height: calc(var(--u) * 116);
    padding: calc(var(--u) * 6) 0;
  }

  .skill-art {
    flex: none;
    display: flex;
    margin-right: calc(var(--u) * 12);
  }

  .skill-body {
    flex: 1;
    min-width: 0;
  }

  .skill-top {
    display: flex;
    align-items: baseline;
  }

  .skill-name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink-2);
  }

  .master .skill-name {
    color: var(--ls-ink);
  }

  .level {
    flex: none;
    margin-left: calc(var(--u) * 8);
    font-size: calc(var(--u) * 30);
    line-height: 1;
    color: var(--ls-ink);
  }

  /* Raised or lowered by an effect relative to what the skill has been trained to. */
  .level.raised {
    color: var(--ls-gold-lit);
  }

  .level.loss {
    color: var(--ls-loss);
  }

  .effects {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 6);
  }

  /* How far the next level of the skill is: a thin groove filled with light, gold once the skill is mastered. */
  .skill-bar {
    position: relative;
    height: calc(var(--u) * 5);
    margin-top: calc(var(--u) * 8);
    overflow: hidden;
    background: rgba(255, 255, 255, .08);
  }

  .skill-bar .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: left;
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .35), rgb(var(--ls-ice-rgb)));
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .master .skill-bar .fill,
  .best .skill-bar .fill {
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .4), var(--ls-gold-lit));
  }

  /* A follower's three best skills. */
  .best .skill-name {
    color: var(--ls-ink);
  }

  .best .level {
    color: var(--ls-gold-lit);
  }

  .skill-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    min-height: calc(var(--u) * 18);
    margin-top: calc(var(--u) * 4);
  }

  .mod {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    color: var(--ls-gain);
  }

  .mod.loss {
    color: var(--ls-loss);
  }

  /* A gold diamond for each time the skill was made legendary. */
  .legend {
    display: flex;
    align-items: center;
    margin-left: auto;
    gap: calc(var(--u) * 5);
  }

  .legend i {
    display: block;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    background: var(--ls-gold-lit);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 6) rgba(var(--ls-gold-rgb), .7);
  }

  .legend em {
    font-style: normal;
    font-size: var(--ls-text-caption);
    color: var(--ls-gold-lit);
  }
</style>
