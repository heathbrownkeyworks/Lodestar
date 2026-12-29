<script>
  // The choice at a new level: magicka, health or stamina, as three cards on a plate in the middle of the
  // screen, under the level's own medal. docs/contracts/levelup.md has every message.
  //
  // The state the page is shown may be empty: the plugin tells nothing of the player today. What the page
  // reads when it is there: { level, health, magicka, stamina, gain, carry, perks }. `level` is the level
  // being taken and the three attributes are as they are now; `gain` is what a choice adds to its attribute,
  // `carry` what stamina also adds to the weight carried, `perks` the perk points the level brings. Each is
  // shown only when the page was told it: with none, a card is its icon and its name.
  // The page sends 'add|health', 'add|magicka' or 'add|stamina'; the game then asks in a message box whether
  // the player is sure, and the page comes back if the answer is no.
  // Escape and the pad's B are always the page's: the choice is made, not left.
  // Everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu, figure } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';

  // In the order the game's own menu has them. `what` is also the card's painted icon and its colour.
  const choices = [
    { what: 'magicka', label: 'Magicka' },
    { what: 'health', label: 'Health' },
    { what: 'stamina', label: 'Stamina' },
  ];

  // Figures of more than this many characters, now and after together, are set smaller.
  const LONG = 10;

  let up = $state(false);
  let at = $state(1);
  let keys = $state({});
  let told = $state({}); // what the game said of the player
  let menu;

  const counted = (value) => typeof value === 'number' && isFinite(value);

  const level = $derived(figure(told.level));

  // What each card says: the attribute now, what the choice makes it, what it adds, and for stamina what
  // else comes with it. Whatever the game did not say is an empty text.
  const cards = $derived(
    choices.map((choice) => {
      const now = told[choice.what];
      const gain = counted(told.gain);
      return {
        ...choice,
        now: figure(now),
        then: gain ? figure(now + told.gain) : '',
        gain: gain ? `+${figure(told.gain)}` : '',
        also: choice.what === 'stamina' && counted(told.carry) && told.carry > 0 ? `+${figure(told.carry)} carry weight` : '',
      };
    }),
  );

  const perks = $derived(
    told.perks === 1 ? 'A perk to spend comes with the level.' : counted(told.perks) && told.perks > 1 ? `${figure(told.perks)} perks to spend come with the level.` : '',
  );

  function onShow(state, bound) {
    keys = bound;
    told = state;
    up = true;
    menu.holdEscape(true);
  }

  function onHide() {
    up = false;
  }

  const choose = (i) => menu.send(`add|${choices[i].what}`);

  function onAction(action, event) {
    if (!up) return;
    if (action === 'left' || action === 'up') at = (at + choices.length - 1) % choices.length;
    else if (action === 'right' || action === 'down') at = (at + 1) % choices.length;
    else if (action === 'accept' && !event.repeat) choose(at);
  }

  const hints = $derived([
    { action: ['left', 'right'], label: 'Attribute' },
    { action: 'accept', label: 'Choose', onpick: () => choose(at) },
  ]);

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction });
  });
</script>

{#if up}
  <Screen ambient>
    <div class="menu">
      <div class="middle">
        <div class="plate">
          <Panel flush>
            <div class="reward">
              <div class="top"></div>
              <div class="medal">
                <span class="halo"></span>
                <Art name="level-up" size={208} glow lit />
              </div>
              {#if level}<div class="kicker">Level up</div>{/if}
              <h1>{level ? `Level ${level}` : 'Level up'}</h1>
              <p class="ask">Choose what grows stronger.</p>
              <div class="rule"><Rule mark /></div>

              <div class="choices" role="radiogroup" aria-label="Attribute">
                {#each cards as card, i (card.what)}
                  <!-- The slot arrives; the card in it is lifted when it is the chosen one. -->
                  <div class="slot">
                    <button class="choice {card.what}" class:selected={at === i} role="radio" aria-checked={at === i} onmouseenter={() => (at = i)} onclick={() => choose(i)}>
                      <span class="lit"></span>
                      <span class="pin"></span>
                      <span class="pin far"></span>
                      <span class="icon"><Art name={card.what} size={96} glow lit={at === i} /></span>
                      <span class="name">{card.label}</span>
                      {#if card.now || card.gain}
                        <span class="under"></span>
                        <span class="figures" class:long={(card.now + card.then).length > LONG}>
                          {#if card.now && card.then}
                            <span class="now">{card.now}</span>
                            <svg class="to" viewBox="0 0 24 24" aria-label="to"><path d="M3 12H21M14.5 5.5L21 12L14.5 18.5" /></svg>
                            <span class="then">{card.then}</span>
                          {:else if card.now}
                            <span class="then">{card.now}</span>
                          {/if}
                          {#if card.gain}<span class="gain">{card.gain}</span>{/if}
                        </span>
                      {/if}
                      {#if card.also}
                        <span class="also"><Art name="carry" size={28} /><span class="more">{card.also}</span></span>
                      {/if}
                    </button>
                  </div>
                {/each}
              </div>

              {#if perks}
                <div class="perk"><Art name="perk" size={34} glow /><span>{perks}</span></div>
              {/if}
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
    padding-top: calc(var(--u) * 96);
  }

  .plate {
    flex: 0 1 calc(var(--uf) * 1164);
    min-width: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  /* What the plate holds, lit from the top in the medal's amber. */
  .reward {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: 0 calc(var(--u) * 48) calc(var(--u) * 40);
    text-align: center;
    background: radial-gradient(ellipse 62% 50% at 50% 0%, rgba(var(--ls-stone-amber-rgb), .2), rgba(var(--ls-stone-amber-rgb), 0));
  }

  /* A line of light along the plate's top, brightest under the medal. */
  .top {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), #ffffff, rgba(255, 255, 255, 0));
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-stone-amber-rgb), .8);
  }

  /* The level's medal stands half above the plate's top edge. */
  .medal {
    position: relative;
    margin-top: calc(var(--u) * -112);
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) .1s both;
  }

  /* A wide, slow light behind the medal. */
  .halo {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 620);
    height: calc(var(--u) * 620);
    margin: calc(var(--u) * -310) 0 0 calc(var(--u) * -310);
    background: radial-gradient(circle closest-side, rgba(var(--ls-stone-amber-rgb), .3), rgba(var(--ls-stone-amber-rgb), .08) 52%, rgba(var(--ls-stone-amber-rgb), 0));
    pointer-events: none;
    animation: ls-breathe 5s ease-in-out infinite;
  }

  .kicker {
    position: relative;
    margin-top: calc(var(--u) * 16);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: rgb(var(--ls-stone-amber-rgb));
  }

  h1 {
    position: relative;
    max-width: 100%;
    margin: 0;
    overflow: hidden;
    font-size: var(--ls-text-display);
    font-weight: 300;
    letter-spacing: .06em;
    line-height: var(--ls-leading-tight);
    text-overflow: ellipsis;
    white-space: nowrap;
    color: var(--ls-gold-ink);
  }

  .ask {
    position: relative;
    margin: calc(var(--u) * 8) 0 calc(var(--u) * 14);
    color: var(--ls-ink-2);
  }

  .rule {
    position: relative;
    width: calc(var(--u) * 460);
    max-width: 100%;
  }

  /* ---- The three cards ---- */

  .choices {
    position: relative;
    display: flex;
    justify-content: center;
    width: 100%;
    margin-top: calc(var(--u) * 44);
  }

  /* They arrive one after another, and share the plate's width between them: the plate is the frame's, and
     at a smaller UI scale they keep filling it while what is on them is smaller. */
  .slot {
    display: flex;
    flex: 1 1 calc(var(--u) * 340);
    min-width: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .16s both;
  }

  .slot + .slot {
    margin-left: calc(var(--u) * 24);
  }

  .slot:nth-child(2) {
    animation-delay: .25s;
  }

  .slot:nth-child(3) {
    animation-delay: .34s;
  }

  /* A card: dark stone in a silver rim, with its attribute's colour falling on it from the top. */
  .choice {
    --tone: var(--ls-ice-rgb);
    --tint: var(--ls-ice);
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    flex: 1;
    min-width: 0;
    margin: 0;
    padding: calc(var(--u) * 30) calc(var(--u) * 22) calc(var(--u) * 26);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    font: inherit;
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink-2);
    background:
      radial-gradient(ellipse 96% 62% at 50% 0%, rgba(var(--tone), .17), rgba(var(--tone), 0)) padding-box,
      linear-gradient(180deg, #171b22, #0b0d10) padding-box,
      linear-gradient(180deg, rgba(255, 255, 255, .34), rgba(255, 255, 255, .1)) border-box;
    cursor: pointer;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .magicka {
    --tone: var(--ls-stone-sapphire-rgb);
    --tint: #a9c6f8;
  }

  .health {
    --tone: var(--ls-stone-ruby-rgb);
    --tint: #f5aaa6;
  }

  .stamina {
    --tone: var(--ls-stone-emerald-rgb);
    --tint: #a0dfb2;
  }

  /* The chosen card is lifted, rimmed in gold and lit in its colour: this face fades in over the stone. */
  .lit {
    position: absolute;
    top: -1px;
    right: -1px;
    bottom: -1px;
    left: -1px;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    background:
      radial-gradient(ellipse 110% 78% at 50% 0%, rgba(var(--tone), .46), rgba(var(--tone), 0)) padding-box,
      linear-gradient(180deg, rgba(255, 255, 255, .08), rgba(255, 255, 255, 0) 46%) padding-box,
      linear-gradient(180deg, #1d222b, #0d0f13) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-elevation-high), 0 0 calc(var(--u) * 64) calc(var(--u) * -14) rgba(var(--tone), .8);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .selected {
    color: var(--ls-ink);
    transform: translateY(calc(var(--u) * -12));
  }

  .selected .lit {
    opacity: 1;
  }

  .choice:active {
    transform: translateY(calc(var(--u) * -8));
  }

  /* The lodestar's mark on the chosen card's rim, at the top and at the foot. */
  .pin {
    position: absolute;
    top: calc(var(--u) * -4);
    left: 50%;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-left: calc(var(--u) * -3.5);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--tone), .9), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
    opacity: 0;
    transform: rotate(45deg) scale(.2);
    transition: transform var(--ls-t3) var(--ls-ease-spring), opacity var(--ls-t2) ease;
  }

  .pin.far {
    top: auto;
    bottom: calc(var(--u) * -4);
  }

  .selected .pin {
    opacity: 1;
    transform: rotate(45deg);
  }

  .icon,
  .name,
  .under,
  .figures,
  .also {
    position: relative;
  }

  .name {
    max-width: 100%;
    margin-top: calc(var(--u) * 16);
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    letter-spacing: .04em;
    transition: text-shadow var(--ls-t2) ease;
  }

  .selected .name {
    text-shadow: 0 0 calc(var(--u) * 18) rgba(var(--tone), .9);
  }

  /* A line in the card's colour between its name and its figures. */
  .under {
    width: 100%;
    height: 1px;
    margin: calc(var(--u) * 14) 0 calc(var(--u) * 12);
    background: linear-gradient(90deg, rgba(var(--tone), 0), rgba(var(--tone), .75), rgba(var(--tone), 0));
  }

  /* The attribute now, what it becomes, and quieter beside them what is added. */
  .figures {
    display: flex;
    flex-wrap: wrap;
    align-items: baseline;
    justify-content: center;
    max-width: 100%;
    line-height: 1.15;
  }

  .now,
  .then,
  .gain {
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .now {
    font-size: var(--ls-text-subhead);
    color: var(--ls-mute);
  }

  .to {
    align-self: center;
    flex: none;
    width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    margin: 0 calc(var(--u) * 10);
    fill: none;
    stroke: var(--ls-faint);
    stroke-width: 1.6;
    stroke-linecap: round;
    stroke-linejoin: round;
  }

  .selected .to {
    stroke: var(--tint);
  }

  .then {
    font-size: var(--ls-text-title);
    color: var(--ls-ink);
  }

  .gain {
    margin-left: calc(var(--u) * 14);
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--tint);
  }

  .gain:first-child {
    margin-left: 0;
    font-size: var(--ls-text-subhead);
  }

  /* Long figures are set smaller, with what is added on a line of its own; those too long even so go on to
     the next line. */
  .long .now {
    font-size: var(--ls-text-small);
  }

  .long .then {
    font-size: var(--ls-text-subhead);
  }

  .long .gain {
    flex: 0 0 100%;
    margin: calc(var(--u) * 3) 0 0;
  }

  /* What else stamina brings. */
  .also {
    display: flex;
    align-items: center;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    line-height: 1.25;
    color: var(--ls-ink-2);
  }

  .also :global(.art) {
    margin-right: calc(var(--u) * 8);
  }

  .more {
    min-width: 0;
    overflow-wrap: break-word;
  }

  /* The perk the level brings, quiet under the cards. */
  .perk {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 24);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
    animation: ls-fade var(--ls-t4) ease .5s both;
  }

  .perk :global(.art) {
    margin-right: calc(var(--u) * 10);
  }

  .foot {
    flex: none;
  }
</style>
