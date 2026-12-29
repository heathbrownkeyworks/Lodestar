<script>
  // The skills menu: the skills in a list at the left, the selected skill's perks as a constellation in the
  // middle, and at the right the player and a card of the skill, or of the chosen perk.
  // The keys are in the list, or in the tree: accept takes them into the tree and cancel brings them back.
  // In the tree, accept asks to take the chosen perk, and PageUp and PageDown go to the skill before or after
  // (the pad's shoulders do from either place). R makes a skill legendary and L asks for a level that is
  // waiting, from either place. The page asks before a perk is taken or a skill made legendary; the game does
  // both, and says how things stand afterwards.
  // The page covers the whole screen: the game's own skills menu is open behind it, and its sky is not the
  // page's. The messages are in docs/contracts/skills.md. Everything else is the menu shell's.
  // Typing narrows the list to the skills whose name holds what was typed (filter.svelte.js). Until the game
  // quits the page remembers the group it was left on (memory.js); the skill it comes back to is the game's,
  // which keeps it.
  import { onMount } from 'svelte';
  import { connectMenu, figure, keyLabel, Filter, recall, remember } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Hint from '@lodestar/ui/Hint.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { stones } from '@lodestar/ui/art';
  import Tree from './Tree.svelte';
  import Card from './Card.svelte';
  import { artOf, groupOf, groupsOf, nameOf, part } from './names.js';
  import { nodesOf, rootOf, stateOf } from './tree.js';

  const legendaryKey = 'KeyR';
  const levelKey = 'KeyL';
  const directions = ['up', 'down', 'left', 'right'];

  // The player's race as a painted icon, where there is one.
  const races = ['nord', 'imperial', 'breton', 'redguard', 'high-elf', 'wood-elf', 'dark-elf', 'orc', 'khajiit', 'argonian'];
  const raceArt = (race) => {
    const name = typeof race === 'string' ? race.trim().toLowerCase().replace(/\s+/g, '-') : '';
    return races.includes(name) ? `race-${name}` : 'character';
  };
  const needArts = {
    hunger: 'food-meat',
    cold: 'frost',
    water: 'frost',
    fatigue: 'sleep',
    thirst: 'drink',
    dirt: 'debuff',
    stress: 'warning',
    fear: 'warning',
    affliction: 'debuff',
    disease: 'disease',
  };
  const effectArt = (eff) => (eff?.need && needArts[eff.need]) || (eff?.harm ? 'debuff' : 'buff');

  let up = $state(false);
  let keys = $state({});
  let closeKeys = [];
  let player = $state(null);
  let all = $state(null); // the game's skills, or null until they are in
  let group = $state('all');
  let at = $state(0); // the selected skill's place in the list shown
  let tree = $state(null); // { of, nodes }: the game's tree, and the skill it is of
  let mode = $state('list'); // where the keys are: 'list' or 'tree'
  let perk = $state(null); // the chosen perk's node id
  let asking = $state(null); // { what: 'take' or 'legendary', skill, node, name }: what the player is asked
  let askAt = $state(0);
  let list = $state();
  let stars = $state();
  let menu;
  let asked = null; // the skill the game was last told is selected
  let wanted = null; // the skill to be on once the list is in
  const last = new Map(); // skill id: the perk the keys were on in its tree

  const filter = new Filter({ armed: () => up && mode === 'list' && !asking, onchange: refilter });

  const groups = $derived(groupsOf(all ?? []));
  const ofGroup = $derived(all && (group === 'all' ? all : all.filter((skill) => groupOf(skill).id === group)));
  const rows = $derived(ofGroup && (filter.text.trim() ? ofGroup.filter((skill) => filter.test(nameOf(skill))) : ofGroup));
  const selected = $derived(rows?.[at]);
  // The selected skill's perks: null until the game has sent them.
  const nodes = $derived(selected && tree?.of === selected.id ? nodesOf(tree.nodes) : null);
  const node = $derived(mode === 'tree' ? (nodes?.find((each) => each.id === perk) ?? null) : null);
  const points = $derived(player?.perkPoints > 0 ? player.perkPoints : 0);
  // The skill's level without effects, which is what a perk's level is held against.
  const base = $derived(typeof selected?.level === 'number' ? selected.level - (typeof selected.mod === 'number' ? selected.mod : 0) : undefined);
  const told = $derived(node ? stateOf(node, points, base) : null);
  const perkName = (each) => {
    const shown = stateOf(each, 0).shown;
    return (typeof shown?.name === 'string' && shown.name.trim()) || 'Unnamed';
  };
  const leads = $derived(node && nodes ? nodes.filter((each) => each !== node && Array.isArray(node.parents) && node.parents.includes(each.id)).map(perkName) : []);
  const stone = $derived(selected ? (stones[artOf(selected)] ?? 'turquoise') : 'turquoise');

  // Escape and the pad's B are the page's while they have something to step back from.
  const hold = () => menu.holdEscape(mode === 'tree' || !!asking);

  // Tells the game which skill is selected: it turns its sky there, and answers with the skill's tree.
  function point() {
    asked = selected?.id ?? null;
    perk = selected ? (last.get(selected.id) ?? null) : null;
    if (selected) menu.send(`select|${selected.id}`);
  }

  // What was typed changed: the selected skill stays selected while its name still matches, and the selection
  // goes to the first that does when it no longer does.
  function refilter() {
    if (!rows) return;
    at = Math.max(0, rows.findIndex((skill) => skill.id === asked));
    if (selected && selected.id !== asked) point();
  }

  // The group the page is on, to come back to.
  $effect(() => {
    if (all) remember('skills', { group });
  });

  function onShow(state, bound) {
    keys = bound;
    // A close key that is also cancel comes as cancel, and is not answered twice.
    closeKeys = (state.closeKeys ?? []).filter((code) => !(bound?.cancel ?? []).includes(code));
    player = state.player ?? null;
    asking = null;
    wanted = state.resumed ? (selected?.id ?? null) : (state.at ?? null);
    if (!state.resumed) {
      all = null;
      tree = null;
      group = recall('skills')?.group ?? 'all';
      at = 0;
      mode = 'list';
      perk = null;
      last.clear();
    }
    asked = null;
    up = true;
    hold();
    menu.send('skills');
  }

  function onUpdate(message) {
    if (Array.isArray(message.skills)) {
      const keep = wanted ?? selected?.id;
      const seen = new Set();
      all = message.skills.filter((skill) => skill && typeof skill === 'object' && typeof skill.id === 'string' && !seen.has(skill.id) && seen.add(skill.id));
      if (message.player && typeof message.player === 'object') player = message.player;
      // A group the last skill of which is gone gives way to the whole list, as does one the skill to be on
      // is not in.
      if (!groups.some((each) => each.id === group) || (all.some((skill) => skill.id === keep) && !rows.some((skill) => skill.id === keep))) group = 'all';
      const place = rows.findIndex((skill) => skill.id === keep);
      at = place >= 0 ? place : Math.min(at, Math.max(0, rows.length - 1));
      wanted = null;
      if (selected?.id !== asked) point();
      if (!selected) toList();
    }
    if (Array.isArray(message.tree) && message.of === selected?.id) {
      tree = { of: message.of, nodes: message.tree };
      const drawn = nodesOf(message.tree);
      if (!drawn.some((each) => each.id === perk)) perk = rootOf(drawn);
      if (!drawn.length) toList();
    }
  }

  function toGroup(id) {
    if (id === group) return;
    const before = selected?.id;
    group = id;
    at = Math.max(0, rows.findIndex((skill) => skill.id === before));
    if (selected?.id !== before) point();
  }

  // The group before or after the one shown, round and round.
  function stepGroup(by) {
    const now = groups.findIndex((each) => each.id === group);
    toGroup(groups[(now + by + groups.length) % groups.length].id);
  }

  // The skill before or after the selected one, round and round: the keys stay where they are.
  function stepSkill(by) {
    if (!rows?.length) return;
    at = (at + by + rows.length) % rows.length;
    point();
  }

  function toTree() {
    if (!selected || (nodes && !nodes.length)) return;
    mode = 'tree';
    hold();
  }

  function toList() {
    mode = 'list';
    hold();
  }

  function choose(id) {
    perk = id;
    if (selected) last.set(selected.id, id);
  }

  // A click on a star: the keys go to it, and a second click asks to take it.
  function pickStar(id) {
    if (mode === 'tree' && id === perk) return askTake();
    choose(id);
    toTree();
  }

  function ask(what) {
    asking = what;
    askAt = what.what === 'take' ? 0 : 1;
    hold();
  }

  const askTake = () => told?.can && ask({ what: 'take', skill: selected.id, node: node.id, name: perkName(node) });
  const askLegendary = () => selected?.canLegendary && ask({ what: 'legendary', skill: selected.id, name: nameOf(selected), perks: selected.perks?.taken ?? 0 });
  const levelUp = () => player?.levelUp && menu.send('levelup');

  function answer(yes) {
    const about = asking;
    asking = null;
    hold();
    if (!yes || !about) return;
    menu.send(about.what === 'take' ? `take|${about.skill}|${about.node}` : `legendary|${about.skill}`);
  }

  function onKey(event) {
    if (!up || asking) return;
    const page = event.code === 'PageUp' ? -1 : event.code === 'PageDown' ? 1 : 0;
    if (page && mode === 'list') return void list?.act(page < 0 ? 'pageUp' : 'pageDown', event);
    if (event.repeat) return;
    if (page) return stepSkill(page);
    if (mode === 'list' && closeKeys.includes(event.code)) return menu.close();
    if (event.code === legendaryKey) askLegendary();
    else if (event.code === levelKey) levelUp();
  }

  function onAction(action, event) {
    if (!up) return;
    if (asking) {
      if (event.repeat) return;
      if (action === 'left' || action === 'right') askAt = action === 'left' ? 0 : 1;
      else if (action === 'accept') answer(askAt === 0);
      else if (action === 'cancel' || action === 'back') answer(false);
    } else if (action === 'previousTab' || action === 'nextTab' || (mode === 'tree' && (action === 'pageUp' || action === 'pageDown'))) {
      if (!event.repeat) stepSkill(action === 'nextTab' || action === 'pageDown' ? 1 : -1);
    } else if (action === 'secondary') {
      if (!event.repeat) askLegendary();
    } else if (action === 'tertiary') {
      if (!event.repeat) levelUp();
    } else if (mode === 'tree') {
      if (directions.includes(action)) stars?.act(action);
      else if (event.repeat) return;
      else if (action === 'cancel' || action === 'back') toList();
      else if (action === 'accept') askTake();
    } else if (action === 'cancel') {
      if (!event.repeat) menu.close();
    } else if (list?.act(action, event)) {
      return;
    } else if (event.repeat) {
      return;
    } else if (action === 'left' || action === 'right') {
      if (groups.length > 1) stepGroup(action === 'left' ? -1 : 1);
    } else if (action === 'accept') {
      toTree();
    }
  }

  // What a row of the list shows of a skill.
  function shown(skill) {
    const perks = skill.perks?.taken > 0 ? `${figure(skill.perks.taken)} ${skill.perks.taken === 1 ? 'perk' : 'perks'}` : '';
    return {
      art: artOf(skill),
      label: nameOf(skill),
      find: filter.text,
      sub: [group === 'all' ? groupOf(skill).word : '', perks].filter(Boolean).join(' · '),
      badges: skill.legendary > 0 ? ['best'] : [],
      note: skill.legendary > 1 ? `×${figure(skill.legendary)}` : '',
    };
  }

  const hints = $derived(filter.typing ? filter.hints() : [
    ...(mode === 'list' && selected && !(nodes && !nodes.length) ? [{ action: 'accept', label: 'Perks', onpick: toTree }] : []),
    ...(mode === 'tree' && told?.can ? [{ action: 'accept', label: 'Take perk', onpick: askTake }] : []),
    ...(selected?.canLegendary ? [{ action: 'secondary', keys: [keyLabel(legendaryKey)], label: 'Legendary', onpick: askLegendary }] : []),
    ...(player?.levelUp ? [{ action: 'tertiary', keys: [keyLabel(levelKey)], label: 'Level up', onpick: levelUp }] : []),
    ...(mode === 'list' && groups.length > 1 ? [{ action: ['left', 'right'], label: 'Group' }] : []),
    ...(mode === 'tree' && rows?.length > 1 ? [{ keys: ['PgUp', 'PgDn'], pad: ['LB', 'RB'], label: 'Skill' }] : []),
    ...(mode === 'list' && filter.active ? [filter.clearHint()] : []),
    mode === 'tree' ? { action: 'cancel', label: 'Skills', onpick: toList } : { action: 'cancel', label: 'Close', onpick: () => menu.close() },
  ]);

  onMount(() => {
    menu = connectMenu({ onShow, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
  });
</script>

{#if up}
  <div class="night"></div>
  <Screen ambient>
    <div class="menu">
      <div class="sheet">
        <div class="list">
          <Panel art="hub-skills" kicker={player?.levelUp ? 'A level is waiting' : player?.sleepToLevelUp ? 'Rest to level up' : ''} title="Skills" flush>
            {#snippet aside()}
              {#if rows}<span class="count">{figure(rows.length)}</span>{/if}
            {/snippet}
            {#if groups.length > 1}
              <div class="groups">
                <TabBar tabs={groups.map((each) => ({ id: each.id, label: each.label, art: each.art }))} selected={group} onselect={toGroup} size="small" stacked align="start" keys={[]} pad={[]} />
              </div>
            {/if}
            {#if rows}
              <FilterField {filter} count={rows.length} total={ofGroup.length} />
              <div class="rows">
                <List bind:this={list} items={rows} bind:selected={at} key={(skill) => skill.id} onselect={point} onpick={toTree} quiet={mode === 'tree'} label="Skills">
                  {#snippet row(skill, where)}
                    <Row {...shown(skill)} selected={where.selected}>
                      {#snippet trail()}
                        <span class="grown" class:gain={skill.mod > 0} class:loss={skill.mod < 0}>
                          {#if typeof skill.progress === 'number'}<span class="bar"><span class="fill" style:transform="scaleX({part(skill.progress)})"></span></span>{/if}
                          <span class="level">{typeof skill.level === 'number' ? figure(skill.level) : ''}</span>
                        </span>
                      {/snippet}
                    </Row>
                  {/snippet}
                  {#snippet empty()}
                    {#if filter.text.trim() && ofGroup.length}
                      <Empty icon="search" title="No skill is called that." note="Esc clears the filter." />
                    {:else}
                      <Empty art="hub-skills" title="No skills." note="The game lists none." />
                    {/if}
                  {/snippet}
                </List>
              </div>
            {/if}
          </Panel>
        </div>

        <div class="sky" style:--stone="var(--ls-stone-{stone}-rgb)">
          {#if selected}
            {#key selected.id}
              <header class="of">
                <Art name={artOf(selected)} size={92} glow lit />
                <div class="named">
                  <div class="kicker">{groupOf(selected).word || 'Skill'}</div>
                  <h1>{nameOf(selected)}</h1>
                </div>
                {#if typeof selected.level === 'number'}
                  <div class="rank" class:gain={selected.mod > 0} class:loss={selected.mod < 0}>
                    <div class="number">{figure(selected.level)}</div>
                    <div class="cap">Level</div>
                  </div>
                {/if}
              </header>
              <div class="stars">
                {#if nodes?.length}
                  <Tree bind:this={stars} tree={nodes} selected={mode === 'tree' ? perk : null} active={mode === 'tree'} {points} level={base} label="Perks of {nameOf(selected)}" onselect={choose} onpick={pickStar} />
                {:else if nodes}
                  <div class="none"><Empty art="perk" title="No perks." note="This skill has none to take." /></div>
                {/if}
              </div>
            {/key}
          {/if}
        </div>

        <div class="side">
          {#if player}
            <div class="self">
              <Panel art={raceArt(player.race)} kicker={player.race || 'Character'} title={(typeof player.name === 'string' && player.name.trim()) || 'Unnamed'}>
                {#snippet aside()}
                  {#if typeof player.level === 'number'}
                    <span class="lv"><span class="cap">Level</span><span class="n">{figure(player.level)}</span></span>
                  {/if}
                {/snippet}
                {#if typeof player.progress === 'number'}
                  <Meter tone="ice" label={typeof player.level === 'number' ? `To level ${figure(player.level + 1)}` : 'To the next level'} text="{Math.round(part(player.progress) * 100)}%" value={part(player.progress)} max={1} />
                {/if}
                <div class="vitals">
                  {#each [['health', player.health, player.healthMod], ['magicka', player.magicka, player.magickaMod], ['stamina', player.stamina, player.staminaMod], ['dragon-soul', player.dragonSouls, 0]] as [art, value, mod] (art)}
                    {#if typeof value === 'number'}<span class="vital" class:gain={mod > 0} class:loss={mod < 0}><Art name={art} size={30} />{figure(value)}</span>{/if}
                  {/each}
                </div>
                {#if player.effects?.length}
                  <div class="status-tags">
                    {#each player.effects as eff, i (`${eff.name}|${i}`)}
                      <Tag label={eff.name} art={effectArt(eff)} tone={eff.harm ? 'loss' : 'gain'} />
                    {/each}
                  </div>
                {/if}
                {#if player.levelUp}
                  <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
                  <div class="rise" onclick={levelUp}>
                    <Art name="level-up" size={44} glow lit />
                    <span class="call">A new level is waiting</span>
                    <Hint keys={[keyLabel(levelKey)]} pad={['Y']} />
                  </div>
                {:else if player.sleepToLevelUp}
                  <div class="rise sleep">
                    <Art name="sleep" size={40} />
                    <span class="call">Sleep in a bed to level up</span>
                  </div>
                {/if}
                <div class="spend" class:some={points > 0}>
                  <Art name="perk" size={48} glow={points > 0} lit={points > 0} dim={!points} />
                  <span class="points">{figure(points)}</span>
                  <span class="cap">{points === 1 ? 'Perk to spend' : 'Perks to spend'}</span>
                </div>
              </Panel>
            </div>
          {/if}
          {#if selected}
            <div class="card">
              {#key `${selected.id}|${node?.id}`}
                <Card skill={selected} {node} {told} {leads} {points} />
              {/key}
            </div>
          {/if}
        </div>
      </div>

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>

    <Dialog
      open={asking?.what === 'take'}
      art="perk"
      title="Take this perk?"
      buttons={[{ label: 'Take perk' }, { label: 'Back', kind: 'ghost' }]}
      bind:selected={askAt}
      onpick={(to) => answer(to === 0)}
      width={720}
    >
      {#if asking?.what === 'take'}
        <div class="asked"><strong>{asking.name}</strong></div>
        <div class="cost">It takes one of your {figure(points)} {points === 1 ? 'perk' : 'perks'} to spend, and cannot be undone.</div>
      {/if}
    </Dialog>

    <Dialog
      open={asking?.what === 'legendary'}
      art="best"
      title="Make it legendary?"
      buttons={[{ label: 'Make legendary' }, { label: 'Back', kind: 'ghost' }]}
      bind:selected={askAt}
      onpick={(to) => answer(to === 0)}
      width={720}
    >
      {#if asking?.what === 'legendary'}
        <div class="asked"><strong>{asking.name}</strong> starts again from its lowest level.</div>
        <div class="cost">
          {#if asking.perks > 0}Its {figure(asking.perks)} {asking.perks === 1 ? 'perk comes' : 'perks come'} back to be spent anew.{:else}It has no perks to give back.{/if}
        </div>
      {/if}
    </Dialog>
  </Screen>
{/if}

<style>
  /* The page's own night, behind everything else of it. The game's menu stays open under the page with a sky
     of its own, on which the stars of another skill stand: nothing of it is to show through. */
  .night {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: var(--ls-canvas);
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* The skills at the left, the selected skill's stars in the middle, the player and the card at the right,
     and the bar of hints. Where they stand and how wide they are is the frame, in full units (--uf); what is
     in them is in --u, at the UI scale. */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 56) calc(var(--uf) * 64) calc(var(--uf) * 18);
  }

  .sheet {
    display: flex;
    flex: 1;
    min-height: 0;
    margin-bottom: calc(var(--uf) * 22);
  }

  .list {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 520);
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .list > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  /* The groups stand from the left, the first over the rows' icons. */
  .groups {
    flex: none;
    padding: calc(var(--u) * 6) var(--ls-s4) 0 calc(var(--u) * 22);
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  .count {
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  /* At the right of a skill's row: how far its next level is, and its level. */
  .grown {
    display: flex;
    align-items: center;
  }

  .bar {
    width: calc(var(--u) * 72);
    height: calc(var(--u) * 4);
    margin-right: calc(var(--u) * 14);
    overflow: hidden;
    border-radius: calc(var(--u) * 2);
    background: rgba(255, 255, 255, .12);
  }

  .fill {
    display: block;
    width: 100%;
    height: 100%;
    background: var(--ls-gold-lit);
    transform-origin: 0 50%;
  }

  .level {
    min-width: calc(var(--u) * 46);
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    text-align: right;
    color: var(--ls-ink);
  }

  .gain .level,
  .gain .number {
    color: var(--ls-gain);
  }

  .loss .level,
  .loss .number {
    color: var(--ls-loss);
  }

  /* The middle: the skill's name and level over its stars. On a wide screen it stays as wide as a tree
     reads well. */
  .sky {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    min-width: 0;
    min-height: 0;
    padding: 0 calc(var(--uf) * 28);
  }

  .of {
    display: flex;
    align-items: center;
    flex: none;
    width: 100%;
    max-width: calc(var(--uf) * 900);
    padding-bottom: calc(var(--u) * 14);
    background: linear-gradient(90deg, rgba(var(--stone), .8), rgba(255, 255, 255, .3) 40%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .named {
    flex: 1;
    min-width: 0;
    margin: 0 var(--ls-s4);
  }

  .kicker {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: rgb(var(--stone));
  }

  h1 {
    margin: 0;
    overflow: hidden;
    font-size: var(--ls-text-title);
    font-weight: var(--ls-heading-weight);
    line-height: 1.15;
    text-overflow: ellipsis;
    white-space: nowrap;
    text-shadow: var(--ls-text-shadow);
  }

  .rank {
    flex: none;
    text-align: right;
  }

  .number {
    font-size: var(--ls-text-display);
    line-height: 1;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 24) rgba(var(--stone), .6);
  }

  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
  }

  /* The stars' box, with room round it for a star at its edge and the name under it. */
  .stars {
    position: relative;
    flex: 1;
    width: 100%;
    max-width: calc(var(--uf) * 900);
    min-height: 0;
    padding: calc(var(--uf) * 56) calc(var(--uf) * 84) calc(var(--uf) * 78);
    box-sizing: border-box;
  }

  .none {
    display: flex;
    align-items: center;
    justify-content: center;
    height: 100%;
  }

  /* The right: the player at the top, the card at the foot. */
  .side {
    display: flex;
    flex: none;
    flex-direction: column;
    justify-content: space-between;
    width: calc(var(--uf) * 470);
    min-height: 0;
  }

  .self {
    flex: none;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .lv {
    display: flex;
    flex-direction: column;
    align-items: flex-end;
  }

  .n {
    font-size: var(--ls-text-heading);
    line-height: 1.1;
    color: var(--ls-ink);
  }

  .vitals {
    display: flex;
    flex-wrap: wrap;
    justify-content: space-between;
    margin-top: var(--ls-s4);
  }

  .vital {
    display: flex;
    align-items: center;
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
  }

  .vital :global(.art) {
    margin-right: calc(var(--u) * 6);
  }

  .vital.gain {
    color: var(--ls-gain);
  }

  .vital.loss {
    color: var(--ls-loss);
  }

  .status-tags {
    display: flex;
    flex-wrap: wrap;
    gap: calc(var(--u) * 6);
    margin-top: var(--ls-s3);
  }

  /* A level that is waiting: lit, and the mouse's way to it. */
  .rise {
    display: flex;
    align-items: center;
    margin-top: var(--ls-s4);
    padding: calc(var(--u) * 8) var(--ls-s3);
    border: 1px solid rgba(var(--ls-gold-rgb), .6);
    border-radius: var(--ls-radius);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .22), rgba(var(--ls-gold-rgb), .04));
    cursor: pointer;
  }

  .rise.sleep {
    border-color: rgba(var(--ls-ice-rgb), .42);
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .14), rgba(var(--ls-ice-rgb), .03));
    cursor: default;
  }

  .rise.sleep .call {
    color: var(--ls-ink-2);
  }

  .call {
    flex: 1;
    margin: 0 var(--ls-s3);
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-gold-ink);
  }

  /* The perks to spend: what this menu is for. */
  .spend {
    display: flex;
    align-items: center;
    margin-top: var(--ls-s4);
    padding-top: var(--ls-s3);
    background: var(--ls-rule-lead) left top / 100% 1px no-repeat;
  }

  .points {
    margin: 0 var(--ls-s3);
    font-size: var(--ls-text-title);
    line-height: 1;
    color: var(--ls-faint);
  }

  .some .points {
    color: var(--ls-gold-lit);
    text-shadow: 0 0 calc(var(--u) * 18) rgba(var(--ls-gold-rgb), .6);
  }

  .card {
    display: flex;
    flex: 0 1 auto;
    flex-direction: column;
    min-height: 0;
    margin-top: var(--ls-s5);
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* What the player is asked. */
  .asked {
    font-size: var(--ls-text-subhead);
    line-height: 1.4;
    text-align: center;
    color: var(--ls-ink-2);
    overflow-wrap: break-word;
  }

  .asked strong {
    font-weight: 500;
    color: var(--ls-ink);
  }

  .cost {
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-body);
    line-height: 1.4;
    text-align: center;
    color: var(--ls-mute);
  }
</style>
