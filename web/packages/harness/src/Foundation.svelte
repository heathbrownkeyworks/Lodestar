<script>
  // The design foundation on one sheet, in the Skyrim theme: first everything together as a menu would use it,
  // then each part by itself. All of it is live: the mouse, the wheel and the arrow keys work. The words and
  // numbers are invented.
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Hint from '@lodestar/ui/Hint.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Field from '@lodestar/ui/Field.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import Choice from '@lodestar/ui/Choice.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Tooltip from '@lodestar/ui/Tooltip.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Title from '@lodestar/ui/Title.svelte';
  import Clock from '@lodestar/ui/Clock.svelte';
  import Compass from '@lodestar/ui/Compass.svelte';
  import Target from '@lodestar/ui/Target.svelte';
  import Crosshair from '@lodestar/ui/Crosshair.svelte';
  import Prompt from '@lodestar/ui/Prompt.svelte';
  import Readout from '@lodestar/ui/Readout.svelte';
  import Notice from '@lodestar/ui/Notice.svelte';
  import Effect from '@lodestar/ui/Effect.svelte';
  import Subtitle from '@lodestar/ui/Subtitle.svelte';
  import Banner from '@lodestar/ui/Banner.svelte';
  import Nameplate from '@lodestar/ui/Nameplate.svelte';
  import { icons } from '@lodestar/ui/icons';
  import { art } from '@lodestar/ui/art';

  const bound = { up: ['KeyW'], down: ['KeyS'], left: ['KeyA'], right: ['KeyD'], accept: ['KeyE'], cancel: ['Tab'], secondary: ['KeyM'], tertiary: ['KeyF'] };

  // ---- Together ----

  const sections = [
    { id: 'quests', label: 'Quests', art: 'quests' },
    { id: 'stats', label: 'Stats', art: 'stats' },
    { id: 'system', label: 'System', art: 'system' },
  ];
  let section = $state('quests');

  const quests = [
    { title: 'The Ledger of Jarl Hrolfgar', kind: 'Main quest', hold: 'Whiterun', art: 'quest-main', tracked: true },
    { title: 'Smoke over Shor’s Stone', kind: 'Main quest', hold: 'The Rift', art: 'quest-main' },
    { title: 'A Blade for the Companions', kind: 'Faction', hold: 'Whiterun', art: 'quest-companions', tracked: true },
    { title: 'What the Draugr Guard', kind: 'Side quest', hold: 'Hjaalmarch', art: 'quest-side' },
    { title: 'The Alchemist’s Missing Shipment of Nightshade and Deathbell from the Southern Marshes', kind: 'Side quest', hold: 'Eastmarch', art: 'quest-side' },
    { title: 'Lessons at the College', kind: 'Faction', hold: 'Winterhold', art: 'quest-college' },
    { title: 'Bounty: the Giant at Broken Fang', kind: 'Bounty', hold: 'The Pale', art: 'bounty' },
    { title: 'A Night to Forget', kind: 'Side quest', hold: 'Haafingar', art: 'quest-side' },
    { title: 'Stones of Barenziah', kind: 'Side quest', hold: 'Everywhere', art: 'quest-side' },
    { title: 'Rare Books for Urag', kind: 'Faction', hold: 'Winterhold', art: 'quest-college' },
    { title: 'The Smith’s Apprentice', kind: 'Side quest', hold: 'Falkreath', art: 'quest-side' },
    { title: 'Wolves on the North Road', kind: 'Bounty', hold: 'The Reach', art: 'bounty' },
    { title: 'A Gift for the Steward', kind: 'Favour', hold: 'Whiterun', art: 'quest-misc' },
    { title: 'The Barrow under the Lake', kind: 'Side quest', hold: 'Hjaalmarch', art: 'quest-side' },
    { title: 'Word of Power: Shriekwind Bastion', kind: 'Other', hold: 'The Reach', art: 'quest-marker' },
    { title: 'Deliver the Frost Salts', kind: 'Favour', hold: 'Whiterun', art: 'quest-misc' },
    { title: 'The Hagraven’s Debt', kind: 'Side quest', hold: 'The Reach', art: 'quest-side' },
    { title: 'Ore for the Skyforge', kind: 'Favour', hold: 'Whiterun', art: 'quest-misc' },
    { title: 'A Letter from Solitude', kind: 'Other', hold: 'Haafingar', art: 'quest-marker' },
    { title: 'Bounty: Bandits at Redoran’s Retreat', kind: 'Bounty', hold: 'Whiterun', art: 'bounty' },
    { title: 'The Thalmor Dossier', kind: 'Main quest', hold: 'Haafingar', art: 'quest-main' },
    { title: 'Mead for the Bannered Mare', kind: 'Favour', hold: 'Whiterun', art: 'quest-misc' },
    { title: 'Find the Lost Apprentices', kind: 'Faction', hold: 'Winterhold', art: 'quest-college' },
    { title: 'Shards of the Night', kind: 'Side quest', hold: 'Eastmarch', art: 'quest-side' },
    { title: 'A Lock without a Key', kind: 'Side quest', hold: 'The Rift', art: 'quest-side' },
    { title: 'Tribute to the Greybeards', kind: 'Other', hold: 'Whiterun', art: 'quest-marker' },
    { title: 'Cure for the Ataxia', kind: 'Favour', hold: 'The Pale', art: 'quest-misc' },
    { title: 'The Last Quest in the List', kind: 'Other', hold: 'The Pale', art: 'quest-marker' },
  ];
  let quest = $state(2);
  let questList;

  const objectives = [
    { text: 'Speak to Vilkas in the training yard', done: true },
    { text: 'Take Skyforge steel to Eorlund Gray-Mane', done: true },
    { text: 'Find the fragment of Wuuthrad in Dustman’s Cairn' },
    { text: 'Return to Jorrvaskr', later: true },
  ];

  // ---- Apart ----

  const surfaces = [
    { name: 'Canvas', token: '--ls-canvas', note: '#07080a' },
    { name: 'Surface', token: '--ls-surface', note: '#0e1013' },
    { name: 'Raised', token: '--ls-raised', note: '#15181d' },
    { name: 'Plate', token: '--ls-plate', note: 'over the world, 82%', over: true },
    { name: 'Plate, deep', token: '--ls-plate-deep', note: 'over the world, 93%', over: true },
    { name: 'Scrim', token: '--ls-scrim', note: 'behind a menu, 60%', over: true },
  ];
  const inks = [
    { name: 'Ink', token: '--ls-ink', note: '#ffffff · 19.1 : 1' },
    { name: 'Ink 2', token: '--ls-ink-2', note: '#cfcfcf · 12.2 : 1' },
    { name: 'Mute', token: '--ls-mute', note: '#aeaeae · 8.6 : 1' },
    { name: 'Faint', token: '--ls-faint', note: '#7c8087 · 4.8 : 1' },
  ];
  const lights = [
    { name: 'Ice', token: '--ls-ice', note: '#a9d4f5' },
    { name: 'Ice, deep', token: '--ls-ice-deep', note: '#6fa8d6' },
    { name: 'Aurora A', token: '--ls-aurora-a', note: '#3fd6b0' },
    { name: 'Aurora B', token: '--ls-aurora-b', note: '#6a7dff' },
    { name: 'Silver into ice', token: '--ls-gradient', note: 'bars, underlines' },
  ];
  const golds = [
    { name: 'Gold', token: '--ls-gold', note: 'a rim, light to deep' },
    { name: 'Gold, lit', token: '--ls-gold-lit', note: '#eef3f9' },
    { name: 'Gold ink', token: '--ls-gold-ink', note: 'words on dark stone' },
    { name: 'Gold, foot', token: '--ls-gold-foot', note: 'what a key stands on' },
  ];
  const gems = [
    ['turquoise', 'Lodestar itself'],
    ['ruby', 'health, the warrior, harm'],
    ['sapphire', 'magicka, the mage'],
    ['emerald', 'stamina, the thief'],
    ['amethyst', 'conjuration, souls'],
    ['amber', 'coin, the sun, dragons'],
    ['moonstone', 'frost, the moons'],
    ['onyx', 'the Daedra, crime'],
  ].map(([stone, note]) => ({ name: stone[0].toUpperCase() + stone.slice(1), paint: `rgb(var(--ls-stone-${stone}-rgb))`, note }));
  const meanings = [
    { name: 'Warm', token: '--ls-warm', note: 'gold, stolen, warning' },
    { name: 'Loss', token: '--ls-loss', note: 'worse, cannot undo' },
    { name: 'Gain', token: '--ls-gain', note: 'better, new' },
    { name: 'Health', token: '--ls-health', note: '#c9584c' },
    { name: 'Magicka', token: '--ls-magicka', note: '#5b8fdc' },
    { name: 'Stamina', token: '--ls-stamina', note: '#6bb574' },
  ];

  const type = [
    { name: 'Display', spec: '60 · Light 300 · tracked', sample: 'Journal', style: 'font-size: var(--ls-text-display); font-weight: 300; letter-spacing: .06em; line-height: var(--ls-leading-tight)' },
    { name: 'Title', spec: '40 · Regular 400', sample: 'The Rift, by lantern light', style: 'font-size: var(--ls-text-title); font-weight: 400; line-height: var(--ls-leading-tight)' },
    { name: 'Heading', spec: '28 · Medium 500', sample: 'A Blade for the Companions', style: 'font-size: var(--ls-text-heading); font-weight: 500; line-height: var(--ls-leading-heading)' },
    { name: 'Subhead', spec: '23 · Medium 500', sample: 'Skyforge Steel Greatsword', style: 'font-size: var(--ls-text-subhead); font-weight: 500' },
    { name: 'Body', spec: '20 · Regular 400 · 1.45', sample: 'Eorlund says the fragment lies deep in the cairn, past the hall of the dead.', style: 'font-size: var(--ls-text-body)' },
    { name: 'Small', spec: '17 · Regular 400', sample: 'Weight 14 · Value 320 · Damage 23', style: 'font-size: var(--ls-text-small); color: var(--ls-ink-2)' },
    { name: 'Caption', spec: '15 · Medium 500 · capitals', sample: 'Objectives', style: 'font-size: var(--ls-text-caption); font-weight: 500; letter-spacing: var(--ls-track-caps); text-transform: uppercase; color: var(--ls-mute)' },
  ];

  const spaces = [4, 8, 12, 16, 24, 32, 48, 64];

  // The columns of an item's row: what it does, what it weighs, what it is worth. A row with nothing to say in
  // a column leaves it empty, so the numbers stay in line.
  const worth = (does, weight, gold) => [does ?? {}, { art: 'weight', value: weight }, { art: 'gold', value: gold }];
  const goods = [
    { label: 'Skyforge Steel Greatsword', art: 'greatsword', sub: 'Greatsword · Worn', mark: 'check', stats: worth({ art: 'damage', value: 23 }, 17, 395) },
    { label: 'Ancient Nord Bow of Winnowing and of the Long Dark Besides, Supple', art: 'bow', sub: 'Bow', badges: ['enchanted'], stats: worth({ art: 'damage', value: 14, tone: 'gain' }, 12, 420) },
    { label: 'Elven Shield', art: 'shield', sub: 'Light armour', badges: ['favorite'], stats: worth({ art: 'armor-rating', value: 21 }, 4, 115) },
    { label: 'Potion of Vigorous Healing', art: 'potion-health', sub: 'Restores 75 points of Health', note: '(4)', stats: worth(null, '0.5', 79) },
    { label: 'Silver Emerald Necklace', art: 'amulet', sub: 'Amulet', tone: 'warm', badges: ['stolen'], stats: worth(null, '0.5', 830) },
    { label: 'The Lusty Argonian Maid, v1', art: 'cat-books', sub: 'Book', badges: ['new'], stats: worth(null, 1, 25) },
    { label: 'Daedra Heart', art: 'cat-ingredients', sub: 'Ingredient', stats: worth(null, '0.5', 250) },
    { label: 'Iron Arrow', art: 'arrow', sub: 'Arrow', note: '(212)', stats: worth({ art: 'damage', value: 8 }, 0, 1) },
    { label: 'Key to Dustman’s Cairn', art: 'cat-keys', sub: 'Key', stats: worth(null, 0, 0) },
    { label: 'Leather Strips', art: 'hide', sub: 'Smithing', note: '(18)', stats: worth(null, '0.1', 3) },
    { label: 'Glass Dagger', art: 'dagger', sub: 'Dagger · Needs Glass Smithing', dim: true, stats: worth({ art: 'damage', value: 9, tone: 'loss' }, '4.5', 165) },
    { label: 'Sweetroll', art: 'cat-food', sub: 'Food', badges: ['stolen', 'new'], tone: 'warm', stats: worth(null, '0.1', 2) },
    { label: 'Petty Soul Gem', art: 'soul-gem', sub: 'Soul gem · Empty', note: '(2)', stats: worth(null, '0.1', 10) },
    { label: 'Lockpick', art: 'lockpick', sub: 'Tool', note: '(31)', stats: worth(null, 0, 2) },
  ];
  let good = $state(1);

  const parts = [
    { id: 'all', label: 'All', count: 86, art: 'cat-all' },
    { id: 'weapons', label: 'Weapons', art: 'cat-weapons' },
    { id: 'apparel', label: 'Apparel', art: 'cat-apparel' },
    { id: 'potions', label: 'Potions', art: 'cat-potions' },
    { id: 'books', label: 'Books', art: 'cat-books' },
  ];
  let part = $state('weapons');
  const kinds = [
    { id: 'all', label: 'All', art: 'cat-all', count: 86 },
    { id: 'favorites', label: 'Favourites', art: 'cat-favorites' },
    { id: 'weapons', label: 'Weapons', art: 'cat-weapons' },
    { id: 'apparel', label: 'Apparel', art: 'cat-apparel' },
    { id: 'potions', label: 'Potions', art: 'cat-potions' },
    { id: 'scrolls', label: 'Scrolls', art: 'cat-scrolls' },
    { id: 'food', label: 'Food', art: 'cat-food' },
    { id: 'ingredients', label: 'Ingredients', art: 'cat-ingredients' },
    { id: 'books', label: 'Books', art: 'cat-books' },
    { id: 'keys', label: 'Keys', art: 'cat-keys' },
    { id: 'misc', label: 'Misc', art: 'cat-misc' },
  ];
  let kind = $state('potions');
  const plain = [
    { id: 'gameplay', label: 'Gameplay' },
    { id: 'display', label: 'Display' },
    { id: 'audio', label: 'Audio' },
    { id: 'controls', label: 'Controls' },
  ];
  let plainTab = $state('display');
  let section2 = $state('stats');

  const hints = [
    { action: ['up', 'down'], label: 'Choose' },
    { action: 'accept', label: 'Equip', onpick: () => {} },
    { action: 'secondary', label: 'Drop', onpick: () => {} },
    { action: 'tertiary', label: 'Favourite', onpick: () => {} },
    { action: 'cancel', label: 'Close', onpick: () => {} },
  ];

  let setting = $state(1);
  let volume = $state(65);
  let brightness = $state(3);
  let subtitles = $state(true);
  let invert = $state(false);
  let difficulty = $state('Adept');
  let answer = $state(0);

  const motion = [
    { name: 'Quick', time: '0.12 s', ease: 'ease', use: 'a press, a colour under the pointer' },
    { name: 'Move', time: '0.14 s', ease: 'cubic-bezier(.2, .8, .2, 1)', use: 'the light sliding to the next row, a list gliding' },
    { name: 'Change', time: '0.20 s', ease: 'ease', use: 'a switch, a value, a tooltip arriving' },
    { name: 'Arrive', time: '0.34 s', ease: 'cubic-bezier(.16, 1, .3, 1)', use: 'a dialog rising, the line under a tab, a bar filling' },
    { name: 'Open', time: '0.62 s', ease: 'cubic-bezier(.16, 1, .3, 1)', use: 'a menu coming up, an empty state settling' },
    { name: 'Spring', time: '0.20 to 0.34 s', ease: 'cubic-bezier(.3, 1.6, .5, 1)', use: 'a knob landing, a thumb taken hold of' },
    { name: 'Snow', time: '34 s, for ever', ease: 'linear', use: 'the flakes behind a whole-screen menu' },
  ];

  // The HUD: what the compass shows on the road and in a fight, and what the crosshair can be on.
  const road = [
    { bearing: 320, art: 'map-fort' },
    { bearing: 350, art: 'map-cave' },
    { bearing: 40, art: 'quest-marker', kind: 'quest' },
    { bearing: 72, art: 'map-town' },
    { bearing: 104, art: 'map-dragon-lair' },
  ];
  const fight = [
    { bearing: 150, art: 'quest-marker', kind: 'quest' },
    { bearing: 192, kind: 'foe' },
    { bearing: 207, kind: 'foe' },
    { bearing: 231, kind: 'foe' },
    { bearing: 255, art: 'map-camp' },
  ];
  // Who stands in the hall, for the bars over heads: where, how near (size), and what their bar says.
  const people = [
    { left: 31, foot: 300, size: 0.62, plate: { name: 'Bandit Outlaw', level: 9, value: 100 } },
    { left: 66, foot: 380, size: 0.4, plate: { far: true, value: 55 } },
    { left: 73, foot: 360, size: 0.44, plate: { far: true, value: 100 } },
    { left: 50, foot: 120, size: 1.5, plate: { name: 'Bandit Chief', level: 24, value: 48, was: 71, aimed: true, effects: ['fire', 'poisoned'] } },
    { left: 84, foot: 60, size: 1.7, plate: { name: 'Lydia', level: 18, value: 150, max: 200, tone: 'friend' } },
  ];
  const plates = [
    { note: 'Under the crosshair, just struck', plate: { name: 'Bandit Chief', level: 24, value: 48, was: 71, aimed: true, effects: ['fire', 'poisoned'] } },
    { note: 'Not under the crosshair', plate: { name: 'Bandit Outlaw', level: 9, value: 100 } },
    { note: 'Far off', plate: { far: true, value: 55 } },
    { note: 'A friend', plate: { name: 'Lydia', level: 18, value: 150, max: 200, tone: 'friend', aimed: true } },
    { note: 'Someone with no quarrel', plate: { name: 'Whiterun Guard', level: 20, value: 100, tone: 'calm', aimed: true } },
    { note: 'A long name', plate: { name: 'Ancient Dragon Priest of the Forgotten Vale', level: 60, value: 82, aimed: true, effects: ['frost', 'ward', 'debuff'] } },
  ];
  const prompts = [
    { note: 'A thing to take', verb: 'Take', name: 'Skyforge Steel Sword', art: 'sword', stats: [{ art: 'damage', text: '11' }, { art: 'weight', text: '9' }, { art: 'value', text: '70' }] },
    { note: 'Someone else’s', verb: 'Steal', name: 'Silver Ingot', art: 'ingot', crime: true, stats: [{ art: 'weight', text: '1' }, { art: 'value', text: '50' }, { art: 'stolen', text: 'Belongs to Belethor' }] },
    { note: 'Locked', verb: 'Pick the lock', name: 'Strongbox', art: 'chest', stats: [{ art: 'locked', text: 'Adept' }, { art: 'lockpick', text: '12 picks' }] },
    { note: 'Nothing in it', verb: 'Search', name: 'Bandit Marauder', art: 'corpse', remark: 'Empty' },
    { note: 'A pocket, on the pad', verb: 'Pickpocket', name: 'Nazeem', art: 'pocket', crime: true, pad: true, stats: [{ art: 'skill-pickpocket', text: 'Hidden' }, { art: 'gold', text: '212' }] },
    { note: 'A door', verb: 'Open', name: 'The Bannered Mare', art: 'map-door', stats: [{ art: 'map-inn', text: 'Inn' }] },
  ];

  // ?world=snow or tundra puts another stand-in for the game's world behind the menu.
  const world = new URLSearchParams(location.search).get('world') ?? 'hall';

  function onKey(event) {
    const action = { ArrowUp: 'up', ArrowDown: 'down', PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (action && questList?.act(action, event)) event.preventDefault();
  }
</script>

<svelte:window onkeydown={onKey} />

{#snippet swatches(title, list)}
  <div class="group">
    <div class="cap">{title}</div>
    <div class="swatches">
      {#each list as swatch}
        <div class="swatch">
          <div class="chip" class:over={swatch.over}><div class="paint" style:background={swatch.paint ?? `var(${swatch.token})`}></div></div>
          <div class="name">{swatch.name}</div>
          <div class="note">{swatch.note}</div>
        </div>
      {/each}
    </div>
  </div>
{/snippet}

{#snippet heading(number, title, note)}
  <header class="head">
    <div class="number">{number}</div>
    <div>
      <h2>{title}</h2>
      <p>{note}</p>
    </div>
  </header>
{/snippet}

<main class="sheet">
  <!-- Everything together, as a whole-screen menu over the game's world. -->
  <section class="together">
    <div class="world {world}"></div>
    <Screen inline ambient>
      <div class="menu">
        <div class="top">
          <div class="where"><Title name="Journal" art="journal" /></div>
          <TabBar tabs={sections} bind:selected={section} keys={['Q', 'E']} />
          <div class="when"><Clock day="Morndas, 9:42 in the evening" date="17th of Last Seed, 4E 201" art="moons" /></div>
        </div>

        <div class="middle">
          <div class="quests">
            <Panel art="quest-marker" kicker="{quests.length} under way" title="Quests" flush>
              {#snippet aside()}<Tag label="2 tracked" icon="marker" tone="ice" />{/snippet}
              <List items={quests} bind:selected={quest} bind:this={questList} label="Quests">
                {#snippet row(item, at)}
                  <Row art={item.art} label={item.title} sub={item.kind} value={item.hold} mark={item.tracked ? 'marker' : ''} selected={at.selected} />
                {/snippet}
              </List>
            </Panel>
          </div>

          <div class="detail">
            <Panel art={quests[quest].art} kicker={quests[quest].kind} title={quests[quest].title}>
              {#snippet aside()}
                <span class="place"><Icon name="map" size={18} />{quests[quest].hold}</span>
              {/snippet}
              <ScrollArea>
                <p class="story">
                  Eorlund Gray-Mane has asked for a fragment of Wuuthrad, the axe of Ysgramor, said to lie in Dustman’s
                  Cairn. Vilkas will not speak of what the Circle found there last winter, only that I should not go alone,
                  and that I should carry silver.
                </p>
                <p class="story">
                  Farkas waits at the door of the cairn. The Silver Hand have been seen on the road north of it.
                </p>
                <div class="cap objectives">Objectives</div>
                {#each objectives as objective}
                  <div class="objective" class:done={objective.done} class:later={objective.later}>
                    <Art name={objective.done ? 'objective-done' : 'quest-marker'} size={28} glow={!objective.done && !objective.later} dim={objective.later} />
                    <span>{objective.text}</span>
                  </div>
                {/each}
              </ScrollArea>
              <div class="reward">
                <Meter label="Companions" text="Shield-Sibling · 3 of 5" value={3} max={5} />
              </div>
            </Panel>
          </div>
        </div>

        <HintBar
          {bound}
          stats={[
            { art: 'level', text: 'Level 24' },
            { art: 'gold', text: '3,482' },
            { art: 'weight', text: '212 / 345' },
          ]}
          hints={[
            { action: ['up', 'down'], label: 'Choose' },
            { action: 'accept', label: 'Track', onpick: () => {} },
            { action: 'secondary', label: 'Show on map', onpick: () => {} },
            { action: 'cancel', label: 'Close', onpick: () => {} },
          ]}
        />
      </div>
    </Screen>
  </section>

  <div class="apart">
    <div class="masthead">
      <Icon name="lodestar" size={34} />
      <div>
        <h1>Lodestar foundation</h1>
        <p>Theme one: Skyrim. Forged steel set with stones, on near-black plates lit with ice, set in Jost.</p>
      </div>
    </div>

    <section>
      {@render heading('01', 'Colour', 'Near-black plates, worn gold for what is made, silver for lines, ice for what is lit. Each stone’s colour means something.')}
      <div class="body colours">
        {@render swatches('Surfaces', surfaces)}
        {@render swatches('Ink, with its contrast on Surface', inks)}
        {@render swatches('Light', lights)}
        {@render swatches('Gold', golds)}
        {@render swatches('Stones', gems)}
        {@render swatches('Meaning', meanings)}
      </div>
    </section>

    <section>
      {@render heading('02', 'Type', 'Jost throughout. Light and widely spaced for a menu’s name, medium for headings, small capitals for labels. Reading text is never under 17; only labels in capitals go to 15.')}
      <div class="body">
        {#each type as line}
          <div class="specimen">
            <div class="role">
              <div class="name">{line.name}</div>
              <div class="note">{line.spec}</div>
            </div>
            <div class="sample" style={line.style}>{line.sample}</div>
          </div>
        {/each}
      </div>
    </section>

    <section>
      {@render heading('03', 'Line, light and space', 'Every edge is a one-pixel line of silver. Light falls from above; what is chosen is lit from the left and glows ice.')}
      <div class="body">
        <div class="treatments">
          <div class="treat"><div class="demo frame"></div><div class="name">Frame</div><div class="note">lit top, hairline foot</div></div>
          <div class="treat"><div class="demo plate"><span class="knot"><Art name="corner" size={48} /></span><span class="knot far"><Art name="corner" size={48} /></span></div><div class="name">Plate</div><div class="note">gold knots, frame, sides, toplight</div></div>
          <div class="treat"><div class="demo chosen"><span></span></div><div class="name">Chosen</div><div class="note">lit bar, wash, fading line</div></div>
          <div class="treat"><div class="demo ring"></div><div class="name">Ring</div><div class="note">the control the keys are on</div></div>
          <div class="treat"><div class="demo halo"></div><div class="name">Halo</div><div class="note">silver near, ice far</div></div>
          <div class="treat"><div class="demo raised"></div><div class="name">Raised</div><div class="note">shadow under a dialog</div></div>
        </div>
        <div class="rules">
          <div class="treat wide"><Rule /><div class="name">Rule</div></div>
          <div class="treat wide"><Rule mark /><div class="name">Rule with the lodestar’s mark</div></div>
          <div class="treat wide"><Rule soft /><div class="name">Soft rule</div></div>
        </div>
        <div class="cap">Space, in units of a 1080-line screen</div>
        <div class="spaces">
          {#each spaces as space}
            <div class="space"><div class="block" style:width="calc(var(--u) * {space})"></div><div class="note">{space}</div></div>
          {/each}
          <div class="space"><div class="block rowtall"></div><div class="note">a row, 56</div></div>
        </div>
      </div>
    </section>

    <section>
      {@render heading('04', 'Icons', 'Painted for Lodestar in forged steel, each set with the stone of what it stands for: ruby for the warrior and for harm, sapphire for the mage, emerald for the thief, amber for coin and the sun. Line marks stay for the smallest signs.')}
      <div class="body">
        {#each Object.entries(art) as [group, names]}
          <div class="group">{group} <span>{names.length}</span></div>
          <div class="icons painted">
            {#each names as name}
              <div class="glyph"><Art {name} size={64} /><div class="small"><Art {name} size={28} /></div><div class="note">{name}</div></div>
            {/each}
          </div>
        {/each}
        <div class="group">Line marks</div>
        <div class="icons">
          {#each Object.keys(icons) as name}
            <div class="glyph"><Icon {name} size={28} /><div class="note">{name}</div></div>
          {/each}
        </div>
      </div>
    </section>

    <section>
      {@render heading('05', 'Lists', 'The heart of every menu. Any length, one row tall or a thousand; the light slides to the chosen row, long names end in an ellipsis, and the list draws its own bar.')}
      <div class="body columns">
        <div class="col list">
          <Panel art="hub-items" kicker="Carried" title="Items" flush>
            {#snippet aside()}<span class="place"><Icon name="weight" size={18} />212 / 345</span>{/snippet}
            <List items={goods} bind:selected={good} label="Items">
              {#snippet row(item, at)}
                <Row art={item.art} label={item.label} sub={item.sub} note={item.note} badges={item.badges} stats={item.stats} mark={item.mark} tone={item.tone} dim={item.dim} selected={at.selected} />
              {/snippet}
            </List>
          </Panel>
        </div>
        <div class="col list">
          <Panel art="cat-scrolls" kicker="Carried" title="Scrolls" flush>
            <List items={[]} label="Scrolls">
              {#snippet empty()}
                <Empty art="empty-magic" title="No scrolls" note="Scrolls you find or buy are kept here, ready to read once." />
              {/snippet}
            </List>
          </Panel>
        </div>
        <div class="col list">
          <Panel kicker="Saved games" title="Load" flush>
            <div class="centre"><Spinner label="Reading saves" /></div>
          </Panel>
        </div>
      </div>
    </section>

    <section>
      {@render heading('06', 'Tabs and hints', 'Tabs name a menu’s sections; the lit line slides to the chosen one. The bar at the foot says what each key does, in the keyboard’s keys or the pad’s buttons, whichever was used last.')}
      <div class="body">
        <div class="strip"><TabBar tabs={sections} bind:selected={section2} keys={['Q', 'E']} device="keys" /></div>
        <div class="strip"><TabBar tabs={kinds} bind:selected={kind} size="small" stacked device="pad" /></div>
        <div class="strip"><TabBar tabs={parts} bind:selected={part} size="small" device="pad" /></div>
        <div class="strip"><TabBar tabs={plain} bind:selected={plainTab} size="small" keys={['Q', 'E']} device="keys" /></div>
        <div class="strip bar"><HintBar {hints} {bound} device="keys" /></div>
        <div class="strip bar">
          <HintBar {hints} {bound} device="pad" stats={[{ art: 'gold', text: '3,482' }, { art: 'weight', text: '212 / 345' }]} />
        </div>
        <div class="caps">
          {#each ['W', 'A', 'S', 'D', 'E', 'Tab', 'Enter', 'Shift', 'F5', 'Up'] as key}<KeyCap label={key} />{/each}
          <span class="gap"></span>
          {#each ['A', 'B', 'X', 'Y', 'LB', 'RB', 'LT', 'RT', 'dpad', 'stick'] as control}<KeyCap label={control} pad />{/each}
          <span class="gap"></span>
          {#each ['Cross', 'Circle', 'Square', 'Triangle'] as control}<KeyCap label={control} pad />{/each}
        </div>
      </div>
    </section>

    <section>
      {@render heading('07', 'Controls', 'A button at rest, pointed at, chosen, pressed and unavailable. Settings are rows: the name at the left, the control at the right, and the chosen row lit like a row of a list.')}
      <div class="body">
        <div class="states">
          <div class="state"><Button label="Continue" /><div class="note">At rest</div></div>
          <div class="state"><Button label="Continue" show="hover" /><div class="note">Pointed at</div></div>
          <div class="state"><Button label="Continue" selected /><div class="note">Chosen</div></div>
          <div class="state"><Button label="Continue" show="press" /><div class="note">Pressed</div></div>
          <div class="state"><Button label="Continue" disabled /><div class="note">Unavailable</div></div>
          <div class="state"><Button label="Save" art="save" /><div class="note">With a painted icon</div></div>
          <div class="state"><Button label="Back" kind="ghost" /><div class="note">Ghost</div></div>
          <div class="state"><Button label="Delete save" kind="danger" icon="warning" selected /><div class="note">Cannot be undone</div></div>
        </div>
        <div class="columns">
          <div class="col settings">
            <Panel art="gameplay" kicker="Settings" title="Gameplay" flush>
              <Field art="damage" label="Difficulty" note="How hard enemies hit, and how hard you do" selected={setting === 0} onenter={() => (setting = 0)}>
                <Choice options={['Novice', 'Apprentice', 'Adept', 'Expert', 'Master', 'Legendary']} bind:value={difficulty} selected={setting === 0} label="Difficulty" />
              </Field>
              <Field art="audio" label="Master volume" selected={setting === 1} onenter={() => (setting = 1)}>
                <span class="amount">{volume}%</span>
                <Slider bind:value={volume} ticks={4} selected={setting === 1} label="Master volume" />
              </Field>
              <Field art="sun" label="Brightness" selected={setting === 2} onenter={() => (setting = 2)}>
                <span class="amount">{brightness}</span>
                <Slider bind:value={brightness} min={0} max={10} ticks={10} selected={setting === 2} label="Brightness" />
              </Field>
              <Field art="rumor" label="Dialogue subtitles" selected={setting === 3} onenter={() => (setting = 3)}>
                <Toggle bind:checked={subtitles} selected={setting === 3} label="Dialogue subtitles" />
              </Field>
              <Field art="mouse" label="Invert Y axis" selected={setting === 4} onenter={() => (setting = 4)}>
                <Toggle bind:checked={invert} selected={setting === 4} label="Invert Y axis" />
              </Field>
              <Field art="cooking-pot" label="Survival mode" note="Needs the Survival Mode creation" disabled>
                <Toggle checked={false} disabled label="Survival mode" />
              </Field>
            </Panel>
          </div>
          <div class="col meters">
            <Panel art="character" kicker="Character" title="Attributes">
              <div class="meter"><Meter art="health" label="Health" text="182 / 260" value={182} max={260} tone="health" centered /></div>
              <div class="meter"><Meter art="magicka" label="Magicka" text="140 / 140" value={140} max={140} tone="magicka" centered /></div>
              <div class="meter"><Meter art="stamina" label="Stamina" text="64 / 210" value={64} max={210} tone="stamina" centered /></div>
              <Rule soft />
              <div class="meter"><Meter art="skill-two-handed" label="Two-handed 47" text="to 48" value={62} max={100} /></div>
              <div class="meter"><Meter art="carry" label="Carried" text="212 / 345" value={212} max={345} tone="warm" /></div>
              <div class="tags">
                <Tag label="Equipped" art="equipped" />
                <Tag label="New" art="new" tone="ice" />
                <Tag label="Stolen" art="stolen" tone="warm" />
                <Tag label="Better" icon="better" tone="gain" />
                <Tag label="Worse" icon="worse" tone="loss" />
              </div>
            </Panel>
          </div>
        </div>
      </div>
    </section>

    <section>
      {@render heading('08', 'Dialog and tooltip', 'A dialog stands above the dimmed menu, with the gold knot at all four corners and its icon astride the top edge, and rises into place. A tooltip is a small plate in a gold rim that points at what it is about.')}
      <div class="body columns">
        <div class="col dialog">
          <Dialog inline art="load" kicker="Autosave 3 · Dustman’s Cairn" title="Load this save?" bind:selected={answer} buttons={[{ label: 'Load' }, { label: 'Cancel' }]}>
            Anything you have done since your last save will be lost.
          </Dialog>
        </div>
        <div class="col tips">
          <div class="tipline">
            <Tooltip show art="ingot" title="Skyforge Steel" text="Forged by Eorlund Gray-Mane. Better than steel, lighter than it looks.">
              <Button label="Point at me" icon="info" kind="ghost" />
            </Tooltip>
          </div>
          <div class="tipline">
            <Tooltip show place="right" text="Stolen. Guards will take it if they search you.">
              <Tag label="Stolen" tone="warm" />
            </Tooltip>
          </div>
          <div class="tipline">
            <Tooltip show place="bottom" text="212 of the 345 you can carry">
              <span class="carried"><Icon name="weight" size={18} />212 / 345</span>
            </Tooltip>
          </div>
        </div>
      </div>
    </section>

    <section>
      {@render heading('09', 'Motion', 'Short, and only where something changed. Everything moves by sliding, scaling or fading, never by being laid out again, which is also all the game’s browser animates well.')}
      <div class="body">
        <div class="motion">
          {#each motion as line}
            <div class="move">
              <div class="name">{line.name}</div>
              <div class="time">{line.time}</div>
              <div class="ease">{line.ease}</div>
              <div class="use">{line.use}</div>
            </div>
          {/each}
        </div>
      </div>
    </section>

    <section class="wide">
      {@render heading('10', 'HUD', 'What is on screen while playing: the compass and who is fought under it, the crosshair and what it is on, the three attributes, and what the game says at the corners and the middle. None of it has a plate: each piece carries its own shade, so it reads over snow as well as in a dark hall. Health over heads is drawn both ways: one bar under the compass, or a bar over each head. These are drawn here only, on invented values.')}
      <div class="cap scene">On the road, speaking to a follower</div>
      <div class="hud">
        <div class="world tundra"></div>
        <div class="north"><Compass heading={24} marks={road} shout={0.62} /></div>
        <div class="notices">
          <Notice art="item-added" text="Skyforge Steel Sword added" />
          <Notice art="skill-up" text="Speech increased to 41" />
          <Notice art="quest-marker" text="Speak to the Jarl of Whiterun about the dragon that was seen over Helgen" />
        </div>
        <div class="effects">
          <Effect art="well-rested" name="Well Rested" time="6:48:00" part={0.85} />
          <Effect art="blessing" name="Blessing of Talos" time="3:12:40" part={0.4} />
          <Effect art="disease" name="Rockjoint" time="Until cured" part={1} harm />
        </div>
        <div class="aim"><Crosshair on /></div>
        <div class="say"><Prompt verb="Talk" name="Lydia" art="follower" stats={[{ text: 'Housecarl' }, { art: 'follow', text: 'Following you' }]} /></div>
        <div class="speech"><Subtitle speaker="Lydia" text="I am sworn to carry your burdens. Though I would ask that we stop collecting every cabbage between here and Riften." /></div>
        <div class="vital left">
          <Meter value={96} max={140} tone="magicka" />
          <div class="charge"><Meter value={70} max={100} tone="ice" slim /></div>
        </div>
        <div class="vital mid"><Meter value={260} max={260} tone="health" centered /></div>
        <div class="vital right">
          <div class="ammo"><Readout art="arrow" text="Steel Arrow" count="34" /></div>
          <Meter value={150} max={210} tone="stamina" end />
        </div>
      </div>

      <div class="cap scene">In a fight, in snow</div>
      <div class="hud">
        <div class="world snow"></div>
        <div class="north"><Compass heading={200} marks={fight} /></div>
        <div class="foe"><Target name="Bandit Chief" art="person" value={62} max={100} level={24} /></div>
        <div class="notices">
          <Notice art="quest-marker" text="Clear the bandits out of Halted Stream Camp" />
        </div>
        <div class="effects">
          <Effect art="frost" name="Frostbite" time="0:08" part={0.3} harm />
          <Effect art="ward" name="Oakflesh" time="0:41" part={0.68} />
        </div>
        <div class="aim"><Crosshair /></div>
        <div class="vital left">
          <Meter value={38} max={140} tone="magicka" />
          <div class="charge"><Meter value={22} max={100} tone="ice" slim /></div>
        </div>
        <div class="vital mid"><Meter value={74} max={260} tone="health" centered /></div>
        <div class="vital right">
          <Meter value={52} max={210} tone="stamina" end />
          <div class="charge"><Meter value={88} max={100} tone="ice" slim end /></div>
        </div>
      </div>

      <div class="cap scene">With a bar over every head, in place of the one under the compass</div>
      <div class="hud">
        <div class="world hall"></div>
        {#each people as person}
          <div class="who" style:left="{person.left}%" style:bottom="calc(var(--u) * {person.foot})" style:--size={person.size}>
            <Nameplate {...person.plate} />
            <div class="figure"><span class="skull"></span><span class="torso"></span></div>
          </div>
        {/each}
        <div class="north"><Compass heading={200} marks={fight} /></div>
        <div class="aim"><Crosshair on /></div>
        <div class="vital left"><Meter value={38} max={140} tone="magicka" /></div>
        <div class="vital mid"><Meter value={148} max={260} was={190} tone="health" centered /></div>
        <div class="vital right"><Meter value={52} max={210} tone="stamina" end /></div>
      </div>

      <div class="cap scene">A bar over a head, by itself</div>
      <div class="tiles">
        {#each plates as tile}
          <div class="tile"><div class="world hall"></div><div class="held"><Nameplate {...tile.plate} /></div><div class="under">{tile.note}</div></div>
        {/each}
      </div>

      <div class="cap scene">What the crosshair can be on</div>
      <div class="tiles">
        {#each prompts as prompt}
          <div class="tile">
            <div class="world hall"></div>
            <div class="held"><Prompt device={prompt.pad ? 'pad' : 'keys'} verb={prompt.verb} name={prompt.name} art={prompt.art} note={prompt.remark ?? ''} stats={prompt.stats ?? []} crime={prompt.crime ?? false} /></div>
            <div class="under">{prompt.note}</div>
          </div>
        {/each}
      </div>

      <div class="cap scene">The crosshair, the eye, and who it is on</div>
      <div class="tiles">
        <div class="tile small"><div class="world hall"></div><div class="held"><Crosshair /></div><div class="under">At rest</div></div>
        <div class="tile small"><div class="world hall"></div><div class="held"><Crosshair on /></div><div class="under">On something</div></div>
        <div class="tile small"><div class="world hall"></div><div class="held"><Crosshair sneak seen={0} word="Hidden" /></div><div class="under">Sneaking, unseen</div></div>
        <div class="tile small"><div class="world hall"></div><div class="held"><Crosshair sneak seen={0.55} /></div><div class="under">Someone is looking</div></div>
        <div class="tile small"><div class="world hall"></div><div class="held"><Crosshair sneak seen={1} word="Detected" /></div><div class="under">Found</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Target name="Frost Troll" value={31} max={100} level={22} /></div><div class="under">A foe</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Target name="Lydia" art="follower" tone="friend" value={188} max={200} /></div><div class="under">A friend</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Target name="Whiterun Guard" art="guard" tone="calm" /></div><div class="under">Someone with no quarrel</div></div>
      </div>

      <div class="cap scene">What the game announces</div>
      <div class="tiles">
        <div class="tile"><div class="world hall"></div><div class="held"><Banner art="quest-completed" status="Completed" title="The Golden Claw" /></div><div class="under">A quest done</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Banner art="location-discovered" status="Discovered" title="Bleak Falls Barrow" /></div><div class="under">A place found</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Banner art="skill-up" status="Skill increased" title="One-handed 48" note="Progress to level 19" /></div><div class="under">A skill gained</div></div>
        <div class="tile"><div class="world hall"></div><div class="held"><Banner title="Riverwood" /></div><div class="under">The name of a place come to</div></div>
      </div>
    </section>
  </div>
</main>

<style>
  /* The sheet is a long page, where a menu is one fixed screen. */
  :global(html.sheet),
  :global(html.sheet body) {
    height: auto;
    overflow: visible;
    background: var(--ls-canvas);
  }

  :global(html.sheet) {
    overflow-y: auto;
  }

  .sheet {
    font-family: var(--ls-font);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    -webkit-font-smoothing: antialiased;
  }

  /* ---- Together ---- */

  .together {
    position: relative;
    height: 100vh;
  }

  /* A stand-in for the game's world: a dark hall with a fire in it. */
  .world {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      radial-gradient(46% 40% at 72% 38%, rgba(240, 160, 70, .75), rgba(214, 138, 60, 0) 70%),
      radial-gradient(20% 26% at 71% 40%, rgba(255, 220, 150, .7), rgba(255, 220, 150, 0) 70%),
      radial-gradient(44% 60% at 12% 78%, rgba(70, 100, 140, .6), rgba(60, 80, 110, 0) 70%),
      linear-gradient(180deg, #2a2018, #14100c 60%, #080706);
  }

  .world.snow {
    background:
      radial-gradient(70% 50% at 50% 100%, #ffffff, rgba(255, 255, 255, 0) 70%),
      linear-gradient(180deg, #9fb6cf, #dbe6f0 45%, #f4f7fa 60%, #e6edf3);
  }

  .world.tundra {
    background:
      radial-gradient(50% 40% at 30% 30%, rgba(255, 226, 170, .5), rgba(255, 226, 170, 0) 70%),
      linear-gradient(180deg, #5f7791, #8d9aa0 48%, #5b5a48 52%, #3c3a2c);
  }

  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--u) * 40) calc(var(--u) * 96) calc(var(--u) * 18);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .top {
    display: flex;
    align-items: flex-end;
    flex: none;
  }

  .where,
  .when {
    flex: 1 1 0;
  }

  .when {
    display: flex;
    justify-content: flex-end;
    padding-bottom: calc(var(--u) * 6);
  }

  .middle {
    display: flex;
    flex: 1;
    min-height: 0;
    margin: calc(var(--u) * 30) 0 calc(var(--u) * 22);
  }

  .quests {
    display: flex;
    flex: none;
    width: calc(var(--u) * 640);
  }

  .detail {
    display: flex;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--u) * 28);
  }

  .quests :global(.panel),
  .detail :global(.panel),
  .col :global(.panel) {
    flex: 1;
  }

  .place,
  .carried {
    display: inline-flex;
    align-items: center;
    color: var(--ls-ink-2);
  }

  .place :global(.icon),
  .carried :global(.icon) {
    margin-right: calc(var(--u) * 8);
    color: var(--ls-mute);
  }

  .carried + .carried {
    margin-left: var(--ls-s5);
  }

  .story {
    max-width: calc(var(--u) * 760);
    margin: 0 0 var(--ls-s3);
    color: var(--ls-ink-2);
  }

  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .objectives {
    flex: none;
    margin: var(--ls-s5) 0 var(--ls-s2);
  }

  .objective {
    display: flex;
    align-items: center;
    flex: none;
    min-height: calc(var(--u) * 42);
    color: var(--ls-ink);
  }

  .objective :global(.art) {
    margin-right: var(--ls-s3);
  }

  .objective.done {
    color: var(--ls-mute);
  }

  .objective.later {
    color: var(--ls-faint);
  }

  .reward {
    flex: none;
    max-width: calc(var(--u) * 420);
    margin-top: var(--ls-s5);
  }

  /* ---- Apart ---- */

  .apart {
    padding: calc(var(--u) * 72) calc(var(--u) * 96) calc(var(--u) * 96);
    background: var(--ls-aura), var(--ls-canvas);
  }

  .masthead {
    display: flex;
    align-items: center;
    margin-bottom: calc(var(--u) * 24);
  }

  .masthead :global(.icon) {
    margin-right: var(--ls-s5);
    color: var(--ls-ice);
  }

  h1 {
    margin: 0;
    font-size: var(--ls-text-display);
    font-weight: 300;
    letter-spacing: .06em;
    line-height: var(--ls-leading-tight);
  }

  .masthead p {
    margin: var(--ls-s2) 0 0;
    color: var(--ls-ink-2);
  }

  section {
    display: flex;
    padding: calc(var(--u) * 56) 0;
    background: var(--ls-rule-lead) left top / 100% 1px no-repeat;
  }

  .together {
    display: block;
    padding: 0;
    background: none;
  }

  .head {
    display: flex;
    flex: none;
    width: calc(var(--u) * 380);
    padding-right: calc(var(--u) * 48);
    box-sizing: border-box;
  }

  .number {
    width: calc(var(--u) * 52);
    flex: none;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    line-height: calc(var(--u) * 36);
    color: var(--ls-ice);
  }

  h2 {
    margin: 0;
    font-size: var(--ls-text-heading);
    font-weight: 500;
    line-height: var(--ls-leading-heading);
  }

  /* A part that needs the whole width: its heading lies above it. */
  section.wide {
    display: block;
  }

  .wide .head {
    width: calc(var(--u) * 900);
    margin-bottom: calc(var(--u) * 8);
  }

  .head p {
    margin: var(--ls-s3) 0 0;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .body {
    flex: 1;
    min-width: 0;
  }

  .name {
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
  }

  .note {
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  /* Colour */

  .colours {
    display: flex;
    flex-wrap: wrap;
  }

  .group {
    margin: 0 calc(var(--u) * 48) calc(var(--u) * 28) 0;
  }

  .swatches {
    display: flex;
    margin-top: var(--ls-s3);
  }

  .swatch {
    width: calc(var(--u) * 150);
    margin-right: var(--ls-s3);
  }

  .chip {
    height: calc(var(--u) * 72);
    margin-bottom: var(--ls-s2);
    background: var(--ls-outline-soft);
  }

  /* A plate is shown over a piece of the world, as it is used. */
  .chip.over {
    background:
      var(--ls-outline-soft),
      linear-gradient(120deg, #6b4a2a, #2c3a4c 60%, #d8c9a8);
  }

  .paint {
    width: 100%;
    height: 100%;
  }

  /* Type */

  .specimen {
    display: flex;
    align-items: baseline;
    padding: calc(var(--u) * 14) 0;
    background: linear-gradient(var(--ls-hairline), var(--ls-hairline)) left bottom / 100% 1px no-repeat;
  }

  .role {
    flex: none;
    width: calc(var(--u) * 280);
  }

  /* Line and light */

  .treatments,
  .rules,
  .states {
    display: flex;
    flex-wrap: wrap;
  }

  .treat {
    width: calc(var(--u) * 146);
    margin: 0 calc(var(--u) * 20) calc(var(--u) * 30) 0;
  }

  .treat.wide {
    width: calc(var(--u) * 400);
    margin-right: calc(var(--u) * 40);
  }

  .demo {
    position: relative;
    height: calc(var(--u) * 88);
    margin-bottom: var(--ls-s3);
  }

  .demo.frame {
    background: var(--ls-frame);
  }

  .demo.plate {
    background: var(--ls-frame), var(--ls-sides), var(--ls-toplight), var(--ls-mist), var(--ls-plate-fall);
  }

  .knot {
    position: absolute;
    top: calc(var(--u) * -6);
    left: calc(var(--u) * -6);
  }

  .knot.far {
    top: auto;
    left: auto;
    right: calc(var(--u) * -6);
    bottom: calc(var(--u) * -6);
    transform: rotate(180deg);
  }

  .demo.chosen {
    height: var(--ls-row);
    margin-top: calc(var(--u) * 21);
    margin-bottom: calc(var(--u) * 33);
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
  }

  .demo.chosen span {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .demo.ring,
  .demo.halo,
  .demo.raised {
    width: calc(var(--u) * 100);
    height: calc(var(--u) * 48);
    margin: calc(var(--u) * 20) calc(var(--u) * 23) calc(var(--u) * 32);
    background: var(--ls-raised);
  }

  .demo.ring {
    box-shadow: var(--ls-ring);
  }

  .demo.halo {
    box-shadow: var(--ls-halo);
  }

  .demo.raised {
    box-shadow: var(--ls-elevation-high);
  }

  .spaces {
    display: flex;
    align-items: flex-end;
    margin-top: var(--ls-s3);
  }

  .space {
    margin-right: calc(var(--u) * 26);
  }

  .block {
    height: var(--ls-row);
    margin-bottom: var(--ls-s2);
    background: var(--ls-ice);
    opacity: .8;
  }

  .block.rowtall {
    width: calc(var(--u) * 200);
    background: var(--ls-outline-soft), rgba(169, 212, 245, .12);
    opacity: 1;
  }

  /* Icons */

  .icons {
    display: flex;
    flex-wrap: wrap;
  }

  .glyph {
    display: flex;
    flex-direction: column;
    align-items: center;
    width: calc(var(--u) * 102);
    margin-bottom: calc(var(--u) * 26);
    color: var(--ls-ink);
  }

  .glyph .note {
    margin-top: var(--ls-s2);
  }

  .group {
    margin-bottom: var(--ls-s3);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .group span {
    margin-left: var(--ls-s2);
    color: var(--ls-faint);
  }

  .painted {
    margin-bottom: var(--ls-s4);
  }

  .painted .glyph {
    width: calc(var(--u) * 132);
  }

  .painted .small {
    margin-top: var(--ls-s2);
  }

  .painted .note {
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  /* Lists, controls */

  .columns {
    display: flex;
  }

  .col {
    display: flex;
    min-width: 0;
    margin-right: calc(var(--u) * 28);
  }

  .col.list {
    flex: 1;
    height: calc(var(--u) * 540);
  }

  .col.list:first-child {
    flex: none;
    width: calc(var(--u) * 700);
  }

  .centre {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  .strip {
    display: flex;
    justify-content: center;
    margin-bottom: calc(var(--u) * 30);
  }

  .strip.bar {
    overflow: hidden;
    background: var(--ls-surface);
  }

  .caps {
    display: flex;
    align-items: center;
    flex-wrap: wrap;
  }

  .caps :global(.cap) {
    margin: 0 calc(var(--u) * 8) calc(var(--u) * 8) 0;
  }

  .gap {
    width: calc(var(--u) * 40);
  }

  .state {
    margin: 0 calc(var(--u) * 28) calc(var(--u) * 40) 0;
  }

  .state .note {
    margin-top: var(--ls-s3);
  }

  .col.settings {
    width: calc(var(--u) * 760);
  }

  .col.meters {
    width: calc(var(--u) * 460);
  }

  .amount {
    min-width: calc(var(--u) * 52);
    margin-right: calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    text-align: right;
    color: var(--ls-ink-2);
  }

  .meter {
    margin-bottom: var(--ls-s4);
  }

  .meters :global(.rule) {
    margin: var(--ls-s2) 0 var(--ls-s4);
  }

  .tags {
    display: flex;
    flex-wrap: wrap;
    margin-top: var(--ls-s5);
  }

  .tags :global(.tag) {
    margin: 0 var(--ls-s2) var(--ls-s2) 0;
  }

  /* Dialog and tooltip */

  .col.dialog {
    width: calc(var(--u) * 720);
    justify-content: center;
    padding: calc(var(--u) * 96) 0 calc(var(--u) * 48);
    background: radial-gradient(ellipse at 50% 50%, rgba(4, 5, 7, .2), rgba(4, 5, 7, .82)), linear-gradient(120deg, #3a2a1a, #1a2430);
  }

  .col.tips {
    flex-direction: column;
    justify-content: space-between;
    flex: 1;
    padding: calc(var(--u) * 110) 0 calc(var(--u) * 70) calc(var(--u) * 150);
  }

  /* Motion */

  .move {
    display: flex;
    align-items: baseline;
    padding: calc(var(--u) * 12) 0;
    background: linear-gradient(var(--ls-hairline), var(--ls-hairline)) left bottom / 100% 1px no-repeat;
  }

  .move .name {
    width: calc(var(--u) * 150);
    flex: none;
    font-size: var(--ls-text-body);
  }

  .move .time {
    width: calc(var(--u) * 190);
    flex: none;
    color: var(--ls-ice);
  }

  .move .ease {
    width: calc(var(--u) * 330);
    flex: none;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .move .use {
    color: var(--ls-ink-2);
  }

  /* ---- HUD ---- */

  .cap.scene {
    margin: calc(var(--u) * 40) 0 calc(var(--u) * 14);
  }

  /* One screen of the game, at its true size: as wide and as tall as the window. */
  .hud {
    position: relative;
    height: 100vh;
    margin: 0 calc(var(--u) * -96);
    overflow: hidden;
  }

  .hud > :global(*) {
    position: absolute;
  }

  .north {
    top: calc(var(--u) * 46);
    left: 50%;
    margin-left: calc(var(--u) * -380);
  }

  .foe {
    top: calc(var(--u) * 112);
    left: 0;
    width: 100%;
    text-align: center;
  }

  .notices {
    top: calc(var(--u) * 56);
    left: calc(var(--u) * 56);
    width: calc(var(--u) * 470);
  }

  .notices :global(.notice) {
    margin-bottom: calc(var(--u) * 6);
  }

  .effects {
    top: calc(var(--u) * 56);
    right: calc(var(--u) * 56);
  }

  .effects :global(.effect) {
    margin-bottom: calc(var(--u) * 14);
  }

  .aim {
    top: 50%;
    left: 50%;
    margin: calc(var(--u) * -36) 0 0 calc(var(--u) * -36);
  }

  .say {
    top: 50%;
    left: 0;
    width: 100%;
    margin-top: calc(var(--u) * 48);
    text-align: center;
  }

  .speech {
    bottom: calc(var(--u) * 132);
    left: 0;
    display: flex;
    justify-content: center;
    width: 100%;
  }

  .vital {
    bottom: calc(var(--u) * 66);
    width: calc(var(--u) * 330);
  }

  .vital.left {
    left: calc(var(--u) * 64);
  }

  .vital.mid {
    left: 50%;
    width: calc(var(--u) * 420);
    margin-left: calc(var(--u) * -210);
  }

  .vital.right {
    right: calc(var(--u) * 64);
  }

  /* A weapon's charge, under the attribute on its hand's side. */
  .charge {
    position: absolute;
    top: 100%;
    left: 0;
    width: calc(var(--u) * 190);
    margin-top: calc(var(--u) * 9);
  }

  .vital.right .charge {
    right: 0;
    left: auto;
  }

  .ammo {
    position: absolute;
    right: 0;
    bottom: 100%;
    margin-bottom: calc(var(--u) * 12);
  }

  /* Someone standing in the world, with their bar over their head: a point on the floor that both are centred on. */
  .who {
    display: flex;
    flex-direction: column;
    align-items: center;
    width: 0;
  }

  .figure {
    display: flex;
    flex: none;
    flex-direction: column;
    align-items: center;
    margin-top: calc(var(--u) * 12);
  }

  .skull,
  .torso {
    flex: none;
    background: linear-gradient(262deg, rgba(240, 160, 70, .55), #14100c 42%, #0a0807);
  }

  .skull {
    width: calc(var(--u) * 62 * var(--size));
    height: calc(var(--u) * 70 * var(--size));
    border-radius: 50%;
  }

  .torso {
    width: calc(var(--u) * 150 * var(--size));
    height: calc(var(--u) * 240 * var(--size));
    margin-top: calc(var(--u) * -6 * var(--size));
    border-radius: calc(var(--u) * 62 * var(--size)) calc(var(--u) * 62 * var(--size)) 0 0;
  }

  /* A piece by itself, over a piece of the world. */
  .tiles {
    display: flex;
    flex-wrap: wrap;
  }

  .tile {
    position: relative;
    display: flex;
    flex: none;
    flex-direction: column;
    margin: 0 calc(var(--u) * 16) calc(var(--u) * 16) 0;
  }

  .held {
    position: relative;
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-width: calc(var(--u) * 360);
    min-height: calc(var(--u) * 200);
    padding: calc(var(--u) * 20);
    box-sizing: border-box;
  }

  .tile.small .held {
    min-width: calc(var(--u) * 200);
  }

  .tile .under {
    position: relative;
    padding: 0 calc(var(--u) * 14) calc(var(--u) * 10);
    font-size: var(--ls-text-caption);
    color: var(--ls-ink-2);
    text-shadow: var(--ls-text-shadow);
  }
</style>
