<script>
  // Training with a trainer: a plate in the middle of the screen under the skill's own medal, with the skill
  // and its level, how far it is to the next, the trainer, the lessons taken this level, and what the next
  // costs against the player's gold. docs/contracts/training.md has every message.
  //
  // The state, which also comes as an update after each lesson, is what the game wrote for its own menu, all
  // of it text: the 'skill' ("Smithing 42"), the 'trainer''s rank, how many times the player has 'trained'
  // this level and may ("0/5"), the 'cost' and the player's 'gold'; and 'progress', the percent of the way to
  // the skill's next level, when the game gives one. The page reads what it can out of the texts (a level, a
  // count of lessons, two sums) and draws a text as written when it cannot: it never guesses.
  // It would also read, if told: 'id' (the skill's actor value, for its icon in any language), 'trainerName'
  // and 'limit' (the level the trainer teaches up to).
  // The page sends 'train', and the game answers with the new figures, or says in a message box of its own
  // why not. The page sends it whatever it thinks of the player's gold: the game is the judge.
  // Everything else is the menu shell's.
  import { onDestroy, onMount } from 'svelte';
  import { connectMenu, figure } from '@lodestar/ui';
  import { stones } from '@lodestar/ui/art';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';

  // The eighteen skills: the actor value's name, the name the game prints in English, and the painted icon.
  // A skill is known by its id when the page is told it, and otherwise by its English name at the start of
  // the text, with or without the hyphen.
  const skills = [
    ['OneHanded', 'One-Handed'],
    ['TwoHanded', 'Two-Handed'],
    ['Marksman', 'Archery'],
    ['Block', 'Block'],
    ['Smithing', 'Smithing'],
    ['HeavyArmor', 'Heavy Armor'],
    ['LightArmor', 'Light Armor'],
    ['Sneak', 'Sneak'],
    ['Lockpicking', 'Lockpicking'],
    ['Pickpocket', 'Pickpocket'],
    ['Speechcraft', 'Speech'],
    ['Alchemy', 'Alchemy'],
    ['Alteration', 'Alteration'],
    ['Conjuration', 'Conjuration'],
    ['Destruction', 'Destruction'],
    ['Illusion', 'Illusion'],
    ['Restoration', 'Restoration'],
    ['Enchanting', 'Enchanting'],
  ].map(([id, name]) => ({
    id,
    art: `skill-${name.toLowerCase().replace(' ', '-')}`,
    starts: new RegExp(`^${name.replace(/[\s-]/, '[\\s-]?')}(?![a-z])`, 'i'),
  }));

  // How long the meter takes to run to its end when a lesson lands, before the new level's count is drawn.
  const FILL = 460;
  // Pips are drawn for up to this many lessons a level: more are written.
  const PIPS = 10;

  let shown = $state(null); // { skill, trainer, trained, cost, gold, progress } as the game sent it
  let keys = $state({});
  let felt = $state(null); // the lesson that just landed: { at, gain, paid }
  let filling = $state(''); // while the meter runs to its end: what it was counting to
  let fresh = $state(0); // a new meter for each new level, so that it starts where the game says and does not run back
  let menu;
  let timer;

  const text = (value) => (value === undefined || value === null ? '' : String(value).trim());
  const counted = (value) => typeof value === 'number' && isFinite(value);
  // A sum as the game prints it: digits, with or without commas between the thousands. Anything else is not
  // a number to the page.
  function whole(value) {
    const digits = text(value).replace(/,/g, '');
    return /^\d{1,15}$/.test(digits) ? Number(digits) : null;
  }

  // What the page makes of what it was told. Every `null` is something it could not read.
  const told = $derived.by(() => {
    if (!shown) return null;
    const skill = text(shown.skill);
    const split = /^(.*\S)\s+(\d{1,9})$/.exec(skill); // "Smithing 42": the name, and the level at the end
    const name = split ? split[1] : skill;
    const level = split ? Number(split[2]) : null;
    const known = skills.find((each) => each.id === shown.id) ?? skills.find((each) => each.starts.test(name));
    const art = known ? known.art : 'train';

    const trained = text(shown.trained);
    const parts = /^(\d{1,6})\s*\/\s*(\d{1,6})$/.exec(trained); // "2/5"
    const taken = parts ? Number(parts[1]) : null;
    const allowed = parts ? Number(parts[2]) : null;
    const pips = parts && allowed >= 1 && allowed <= PIPS ? Array.from({ length: allowed }, (_, at) => at < taken) : null;

    const cost = whole(shown.cost);
    const gold = whole(shown.gold);
    const limit = counted(shown.limit) ? shown.limit : null;
    const progress = counted(shown.progress) ? Math.min(100, Math.max(0, shown.progress)) : null;

    // Why a lesson would be refused, as far as the page can tell. The game says so itself when asked.
    let notice = null;
    if (limit !== null && level !== null && level >= limit) notice = { tone: 'warm', tag: 'Fully taught', why: 'This trainer has no more to teach you.' };
    else if (parts && allowed > 0 && taken >= allowed) notice = { tone: 'ice', tag: 'No lessons left', why: 'You have trained all you may at this level.' };
    else if (cost !== null && gold !== null && gold < cost) notice = { tone: 'loss', tag: 'Cannot afford', why: `You are ${figure(cost - gold)} gold short.`, short: true };

    return {
      name,
      level,
      art,
      stone: stones[art] ?? 'turquoise',
      trainer: text(shown.trainer),
      trainerName: text(shown.trainerName),
      limit,
      trained,
      taken,
      allowed,
      pips,
      cost,
      gold,
      costText: cost !== null ? figure(cost) : text(shown.cost),
      goldText: gold !== null ? figure(gold) : text(shown.gold),
      progress,
      toward: level !== null ? `To level ${figure(level + 1)}` : 'To the next level',
      notice,
      after: !notice && cost !== null && gold !== null ? `${figure(gold - cost)} gold left after a lesson` : '',
    };
  });

  // Names and figures longer than these are set smaller, so that they stay on the plate.
  const headline = $derived(!told ? '' : told.name.length <= 14 ? 'grand' : told.name.length <= 26 ? 'wide' : told.name.length <= 60 ? 'long' : 'longest');

  function settle() {
    clearTimeout(timer);
    filling = '';
  }

  function onShow(state, bound) {
    keys = bound;
    settle();
    felt = null;
    shown = state.skill === undefined ? null : state;
  }

  // The game's answer to 'train'. A lesson has landed when the level or the count of lessons went up: the
  // medal flashes, the level and the gold say what changed, and the meter runs to its end before it starts
  // the new level.
  function onUpdate(message) {
    if (message.skill === undefined) return;
    const was = told;
    shown = message;
    const now = told;
    if (!was) return;
    const gain = was.level !== null && now.level !== null && was.name === now.name ? now.level - was.level : 0;
    const more = was.taken !== null && now.taken !== null ? now.taken - was.taken : 0;
    if (gain <= 0 && more <= 0) return;
    const paid = was.gold !== null && now.gold !== null ? was.gold - now.gold : 0;
    felt = { at: (felt?.at ?? 0) + 1, gain: Math.max(0, gain), paid: Math.max(0, paid) };
    if (gain > 0 && was.progress !== null && now.progress !== null) {
      clearTimeout(timer);
      filling = was.toward;
      timer = setTimeout(() => {
        filling = '';
        fresh += 1;
      }, FILL);
    }
  }

  const train = () => menu.send('train');

  function onAction(action, event) {
    if (!shown || event.repeat) return;
    if (action === 'accept') train();
    else if (action === 'cancel') menu.close();
  }

  const hints = $derived([
    { action: 'accept', label: 'Train', onpick: train },
    { action: 'cancel', label: 'Exit', onpick: () => menu.close() },
  ]);

  onMount(() => {
    menu = connectMenu({ onShow, onAction, onUpdate });
  });

  onDestroy(() => clearTimeout(timer));
</script>

{#if told}
  <Screen ambient>
    <div class="menu">
      <div class="middle">
        <div class="plate {told.stone}">
          <Panel flush>
            <div class="lesson">
              <div class="top"></div>

              <!-- The skill's medal, half above the plate's top edge. -->
              <div class="medal">
                <span class="halo"></span>
                <span class="seat"></span>
                {#if felt}
                  {#key felt.at}<span class="burst"></span>{/key}
                {/if}
                {#key told.art}<Art name={told.art} size={112} glow lit />{/key}
              </div>

              {#if told.name}
                <div class="kicker">{told.trainerName ? `Training with ${told.trainerName}` : 'Training'}</div>
                <h1 class={headline}>{told.name}</h1>
              {:else}
                {#if told.trainerName}<div class="kicker">With {told.trainerName}</div>{/if}
                <h1 class="grand">Training</h1>
              {/if}

              {#if told.level !== null}
                <div class="level">
                  <span class="word">Level</span>
                  <span class="grade">
                    {#key told.level}<span class="number">{figure(told.level)}</span>{/key}
                    {#if felt?.gain}
                      {#key felt.at}<span class="gone up" aria-hidden="true">+{figure(felt.gain)}</span>{/key}
                    {/if}
                  </span>
                </div>
              {/if}

              <div class="rule"><Rule mark /></div>

              {#if told.progress !== null}
                <div class="progress">
                  {#key fresh}
                    {#if filling}
                      <Meter value={100} max={100} label={filling} text="100%" />
                    {:else}
                      <Meter value={told.progress} max={100} label={told.toward} text="{Math.floor(told.progress)}%" />
                    {/if}
                  {/key}
                </div>
              {/if}

              <div class="cells">
                <div class="cell trainer">
                  <Art name="trainer" size={52} glow />
                  <div class="said">
                    <div class="cap">Trainer</div>
                    {#if told.trainer}
                      <div class="rank" class:long={told.trainer.length > 16}>{told.trainer}</div>
                    {:else}
                      <div class="rank none">—</div>
                    {/if}
                    {#if told.limit !== null}<div class="more">Teaches to level {figure(told.limit)}</div>{/if}
                  </div>
                </div>

                <div class="cell lessons">
                  <Art name="skill-up" size={52} glow />
                  <div class="said">
                    <div class="cap">Lessons this level</div>
                    {#if told.pips}
                      <div class="taken">
                        <span class="pips" role="img" aria-label="{told.taken} of {told.allowed} lessons taken">
                          {#each told.pips as on}<span class="pip" class:on><span class="gem"></span></span>{/each}
                        </span>
                        <span class="count">{told.trained}</span>
                      </div>
                    {:else if told.trained}
                      <div class="rank" class:long={told.trained.length > 16}>{told.trained}</div>
                    {:else}
                      <div class="rank none">—</div>
                    {/if}
                  </div>
                </div>
              </div>

              <div class="cell purse" class:short={told.notice?.short}>
                <Art name="gold" size={56} glow />
                <div class="sum cost">
                  <div class="cap">Cost of a lesson</div>
                  {#if told.costText}
                    <div class="figure" class:long={told.costText.length > 9}>{told.costText}</div>
                  {:else}
                    <div class="figure none">—</div>
                  {/if}
                </div>
                <span class="bar"></span>
                <div class="sum gold">
                  <div class="cap">Your gold</div>
                  {#if told.goldText}
                    <div class="figure" class:long={told.goldText.length > 9}>
                      <span class="held">
                        <span class="amount">{told.goldText}</span>
                        {#if felt?.paid}
                          {#key felt.at}<span class="gone paid" aria-hidden="true">-{figure(felt.paid)}</span>{/key}
                        {/if}
                      </span>
                    </div>
                  {:else}
                    <div class="figure none">—</div>
                  {/if}
                </div>
              </div>

              <!-- Why there would be no lesson, or what one leaves. The line keeps its height when it is empty. -->
              <div class="says">
                {#if told.notice}
                  <span class="notice"><Tag label={told.notice.tag} tone={told.notice.tone} /><span class="why">{told.notice.why}</span></span>
                {:else if told.after}
                  <span class="after">{told.after}</span>
                {/if}
              </div>

              <!-- Train is what accept does, so it has the ring; without it when the page expects a refusal. -->
              <div class="act"><Button label="Train" art="train" kind={told.notice ? 'ghost' : 'action'} selected={!told.notice} onpick={train} /></div>
            </div>
          </Panel>
        </div>
      </div>

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  </Screen>
{/if}

<style>
  /* The plate, and the bar of hints at the foot. Where these stand and how wide the plate is are the frame's
     (--uf): they keep their places at any UI scale, and what is in them follows it (--u). */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 40) calc(var(--uf) * 96) calc(var(--uf) * 18);
  }

  /* The plate stands in the middle of what is over the bar. Its medal reaches above it: the room at the top
     is the medal's, so the two together are what is centred. */
  .middle {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    min-height: 0;
    margin-bottom: calc(var(--uf) * 22);
    padding-top: calc(var(--u) * 84);
  }

  /* --tone is the colour of the stone the skill's icon is set with: the plate is lit in it. */
  .plate {
    --tone: var(--ls-stone-turquoise-rgb);
    flex: 0 1 calc(var(--uf) * 860);
    min-width: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .ruby { --tone: var(--ls-stone-ruby-rgb); }
  .sapphire { --tone: var(--ls-stone-sapphire-rgb); }
  .emerald { --tone: var(--ls-stone-emerald-rgb); }
  .amethyst { --tone: var(--ls-stone-amethyst-rgb); }
  .amber { --tone: var(--ls-stone-amber-rgb); }
  .moonstone { --tone: var(--ls-stone-moonstone-rgb); }
  .onyx { --tone: var(--ls-stone-onyx-rgb); }

  .lesson {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: 0 calc(var(--u) * 48) calc(var(--u) * 36);
    text-align: center;
    background: radial-gradient(ellipse 64% 46% at 50% 0%, rgba(var(--tone), .2), rgba(var(--tone), 0));
  }

  /* A line of light along the plate's top, brightest under the medal. */
  .top {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), #ffffff, rgba(255, 255, 255, 0));
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--tone), .8);
  }

  /* ---- The medal: the skill's icon on a disc of dark stone in a gold ring ---- */

  .medal {
    position: relative;
    flex: none;
    width: calc(var(--u) * 168);
    height: calc(var(--u) * 168);
    margin-top: calc(var(--u) * -84);
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) .1s both;
  }

  .medal :global(.art) {
    position: absolute;
    top: calc(var(--u) * 28);
    left: calc(var(--u) * 28);
  }

  /* A wide, slow light behind the medal. */
  .halo {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 560);
    height: calc(var(--u) * 560);
    margin: calc(var(--u) * -280) 0 0 calc(var(--u) * -280);
    background: radial-gradient(circle closest-side, rgba(var(--tone), .32), rgba(var(--tone), .08) 52%, rgba(var(--tone), 0));
    pointer-events: none;
    animation: ls-breathe 5s ease-in-out infinite;
  }

  .seat {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border: calc(var(--u) * 2) solid transparent;
    border-radius: 50%;
    background:
      radial-gradient(circle at 50% 22%, rgba(var(--tone), .42), rgba(var(--tone), 0) 72%) padding-box,
      linear-gradient(180deg, #1d222b, #0a0c0f) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 46) calc(var(--u) * -6) rgba(var(--tone), .85);
  }

  /* A lesson landed: a ring of the stone's light leaves the medal. */
  .burst {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border: calc(var(--u) * 3) solid rgba(255, 255, 255, .9);
    border-radius: 50%;
    box-shadow: 0 0 calc(var(--u) * 30) calc(var(--u) * 4) rgba(var(--tone), .9);
    pointer-events: none;
    animation: burst .9s var(--ls-ease-out) both;
  }

  @keyframes burst {
    from { opacity: 1; transform: scale(.82); }
    to { opacity: 0; transform: scale(2.1); }
  }

  /* ---- The skill and its level ---- */

  .kicker {
    position: relative;
    max-width: 100%;
    margin-top: calc(var(--u) * 16);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    line-height: var(--ls-leading-heading);
    text-transform: uppercase;
    overflow-wrap: break-word;
    color: rgb(var(--tone));
  }

  /* The skill's name is never cut: a long one is set smaller and goes on to the next line. */
  h1 {
    position: relative;
    max-width: 100%;
    margin: 0;
    font-size: var(--ls-text-display);
    font-weight: 300;
    letter-spacing: .06em;
    line-height: var(--ls-leading-tight);
    overflow-wrap: break-word;
    color: var(--ls-gold-ink);
  }

  h1.wide {
    font-size: var(--ls-text-title);
    line-height: var(--ls-leading-heading);
  }

  h1.long {
    margin-top: calc(var(--u) * 4);
    font-size: var(--ls-text-heading);
    font-weight: 400;
    letter-spacing: .03em;
    line-height: var(--ls-leading-heading);
  }

  h1.longest {
    margin-top: calc(var(--u) * 4);
    font-size: var(--ls-text-subhead);
    font-weight: 400;
    letter-spacing: .03em;
    line-height: var(--ls-leading-heading);
  }

  .level {
    position: relative;
    display: flex;
    align-items: baseline;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 2);
    line-height: 1.2;
  }

  .word {
    margin-right: calc(var(--u) * 12);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .grade {
    position: relative;
    display: block;
  }

  /* The level arrives anew each time it changes. */
  .number {
    display: block;
    font-size: var(--ls-text-title);
    font-weight: 500;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 22) rgba(var(--tone), .75);
    animation: ls-pop var(--ls-t4) var(--ls-ease-spring) both;
  }

  /* What a lesson changed, said once beside the figure: it rises and is gone. */
  .gone {
    position: absolute;
    left: 100%;
    bottom: calc(var(--u) * 6);
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    white-space: nowrap;
    pointer-events: none;
    animation: gone 1.5s ease-out both;
  }

  .up {
    color: var(--ls-gain);
  }

  .paid {
    color: var(--ls-warm);
  }

  @keyframes gone {
    0% { opacity: 0; transform: translateY(calc(100vh / 1080 * 8)); }
    18% { opacity: 1; transform: none; }
    64% { opacity: 1; transform: translateY(calc(100vh / 1080 * -6)); }
    100% { opacity: 0; transform: translateY(calc(100vh / 1080 * -18)); }
  }

  .rule {
    position: relative;
    width: calc(var(--u) * 460);
    max-width: 100%;
    margin-top: calc(var(--u) * 12);
  }

  .progress {
    position: relative;
    width: 100%;
    margin-top: calc(var(--u) * 20);
  }

  /* ---- What the game says of the lesson: plaques of dark stone in a silver rim ---- */

  .cells {
    position: relative;
    display: flex;
    width: 100%;
    margin-top: calc(var(--u) * 24);
  }

  .cell {
    --light: var(--tone);
    position: relative;
    display: flex;
    align-items: center;
    flex: 1 1 0;
    min-width: 0;
    min-height: calc(var(--u) * 92);
    padding: calc(var(--u) * 14) calc(var(--u) * 22);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    box-sizing: border-box;
    text-align: left;
    background:
      radial-gradient(ellipse 90% 120% at 0% 0%, rgba(var(--light), .15), rgba(var(--light), 0)) padding-box,
      linear-gradient(180deg, #171b22, #0b0d10) padding-box,
      linear-gradient(180deg, rgba(255, 255, 255, .3), rgba(255, 255, 255, .09)) border-box;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .16s both;
  }

  .cell + .cell {
    margin-left: calc(var(--u) * 16);
    animation-delay: .23s;
  }

  .cell :global(.art) {
    margin-right: calc(var(--u) * 18);
  }

  .said {
    flex: 1;
    min-width: 0;
  }

  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    line-height: var(--ls-leading-heading);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .rank {
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    overflow-wrap: break-word;
    color: var(--ls-ink);
  }

  .rank.long {
    font-size: var(--ls-text-small);
    font-weight: 400;
    line-height: var(--ls-leading);
  }

  /* What the game did not say. */
  .none {
    color: var(--ls-faint);
  }

  .more {
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading-heading);
    overflow-wrap: break-word;
    color: var(--ls-mute);
  }

  /* The lessons of this level: a diamond for each, gold once taken, and the count as the game wrote it. */
  .taken {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    margin-top: calc(var(--u) * 6);
  }

  .pips {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    margin-right: calc(var(--u) * 12);
  }

  .pip {
    position: relative;
    flex: none;
    width: calc(var(--u) * 16);
    height: calc(var(--u) * 16);
    margin: calc(var(--u) * 6) calc(var(--u) * 12) calc(var(--u) * 6) calc(var(--u) * 4);
    border: 1px solid rgba(255, 255, 255, .5);
    box-sizing: border-box;
    background: rgba(255, 255, 255, .06);
    transform: rotate(45deg);
  }

  .gem {
    position: absolute;
    top: -1px;
    right: -1px;
    bottom: -1px;
    left: -1px;
    background: linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563);
    box-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-gold-rgb), .8);
    opacity: 0;
    transform: scale(.2);
    transition: transform var(--ls-t4) var(--ls-ease-spring), opacity var(--ls-t2) ease;
  }

  .on .gem {
    opacity: 1;
    transform: none;
  }

  .count {
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    color: var(--ls-ink-2);
  }

  /* The purse: what the next lesson costs, and the gold there is to pay for it. */
  .purse {
    --light: var(--ls-stone-amber-rgb);
    flex: none;
    width: 100%;
    margin-top: calc(var(--u) * 16);
    animation-delay: .3s;
  }

  .purse.short {
    --light: var(--ls-stone-ruby-rgb);
  }

  /* The two sums hang from one line, whatever size their figures are set at. */
  .sum {
    flex: 1 1 0;
    align-self: flex-start;
    min-width: 0;
  }

  .bar {
    flex: none;
    align-self: stretch;
    width: 1px;
    margin: 0 calc(var(--u) * 24);
    background: linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .26), rgba(255, 255, 255, 0));
  }

  .figure {
    position: relative;
    font-size: var(--ls-text-title);
    font-weight: 500;
    line-height: 1.15;
    overflow-wrap: break-word;
    color: var(--ls-ink);
  }

  .figure.long {
    font-size: var(--ls-text-heading);
    line-height: var(--ls-leading-heading);
  }

  .cost .figure {
    color: var(--ls-gold-ink);
  }

  .figure.none {
    color: var(--ls-faint);
  }

  .held {
    position: relative;
    display: inline-block;
    max-width: 100%;
  }

  .figure .gone {
    bottom: calc(var(--u) * 4);
  }

  /* Short of gold: the cost is in the colour of a loss, and the word beside it says so too. */
  .short .cost .figure {
    color: #f5aaa6;
  }

  /* ---- Why not, or what is left; and the lesson itself ---- */

  .says {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: 100%;
    min-height: calc(var(--u) * 28);
    margin-top: calc(var(--u) * 16);
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading-heading);
  }

  .notice {
    display: flex;
    align-items: center;
    justify-content: center;
    max-width: 100%;
    animation: ls-fade var(--ls-t3) ease both;
  }

  .why {
    min-width: 0;
    margin-left: calc(var(--u) * 12);
    overflow-wrap: break-word;
    color: var(--ls-ink-2);
  }

  .after {
    max-width: 100%;
    overflow-wrap: break-word;
    color: var(--ls-mute);
  }

  .act {
    position: relative;
    margin-top: calc(var(--u) * 16);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .38s both;
  }

  .act :global(.button) {
    min-width: calc(var(--u) * 280);
    height: calc(var(--u) * 52);
    font-size: var(--ls-text-subhead);
  }

  .foot {
    flex: none;
  }
</style>
