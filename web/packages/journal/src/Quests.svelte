<script>
  // The Journal's quests tab: the quests on the left, the selected one's objectives and journal on the right.
  // What the frame gives a part and what a part may export is in App.svelte. The part sends 'open' when its
  // tab comes up, and the plugin answers with the quests; then 'select|<quest>' whenever the selection moves,
  // answered with that quest's text and objectives; 'toggle|<quest>' for accept on a quest,
  // 'objective|<quest>|<objective>' for accept on an objective under Miscellaneous, and
  // 'map|<quest>|<objective, or -1>' for show on map, which closes the Journal. A quest and an objective are
  // named by the 'index' the plugin gave them.
  //
  // The list shows the quests under way or the completed ones (V, or the pad's triggers), in the game's order
  // or grouped under the kind of quest they are (Z, or the pad's Y). A group's heading is a row of the list
  // that the keys step over. Both choices are kept until the game quits, as the part is always mounted.
  // On the right, the objectives still to do come first, then the done ones folded under a row that opens
  // them (kept open or shut from quest to quest), then the quest's journal text.
  //
  // Typing narrows the quests to those whose name holds what was typed (filter.svelte.js); what was typed stays
  // while the player is in another tab. The list's scroll is remembered until the game quits (memory.js), for
  // each of its four ways of showing.
  import { keyLabel, listWindow, padLabel, pageRows, pointerMoved, showRow, wheelList, Filter } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  let { active, send, keys, pad } = $props();

  // The key for show on map, the game's own Journal's. The pad's is 'secondary' (X).
  const mapKey = 'KeyM';
  // The keys for the list's two choices. The pad's are the triggers and 'tertiary' (Y).
  const viewKey = 'KeyV';
  const groupKey = 'KeyZ';

  // What the game's numbers for the kind of quest say.
  const kinds = [
    '',
    'Main Quest',
    'College of Winterhold',
    'Thieves Guild',
    'Dark Brotherhood',
    'Companions',
    'Miscellaneous',
    'Daedric',
    'Side Quest',
    'Civil War',
    'Dawnguard',
    'Dragonborn',
  ];
  // And the painted icon for each.
  const arts = ['quest-side', 'quest-main', 'quest-college', 'quest-thieves', 'quest-brotherhood', 'quest-companions', 'quest-misc', 'quest-daedric', 'quest-side', 'quest-civil-war', 'quest-dawnguard', 'quest-dragonborn'];
  const artOf = (quest) => (quest.misc ? 'quest-misc' : (arts[quest.type] ?? 'quest-side'));

  // The groups of the list grouped by kind, in the order they stand: the main quest and the two great
  // stories first, the guilds, the war, the Daedra, then the rest. A kind the game has no name for goes with
  // the side quests; the Miscellaneous entry and quests of the miscellaneous kind stand last.
  const groups = [
    { kind: 1, label: 'Main Quest' },
    { kind: 10, label: 'Dawnguard' },
    { kind: 11, label: 'Dragonborn' },
    { kind: 5, label: 'Companions' },
    { kind: 2, label: 'College of Winterhold' },
    { kind: 3, label: 'Thieves Guild' },
    { kind: 4, label: 'Dark Brotherhood' },
    { kind: 9, label: 'Civil War' },
    { kind: 7, label: 'Daedric Quests' },
    { kind: 8, label: 'Side Quests' },
    { kind: 6, label: 'Miscellaneous' },
  ];
  const groupOf = (quest) => (quest.misc || quest.type === 6 ? 6 : groups.some((g) => g.kind === quest.type) ? quest.type : 8);

  let quests = $state(null); // in the game's order; null until the plugin has answered
  let showOnMap = $state(false); // the game allows it
  let view = $state('progress'); // the quests shown: 'progress' (under way) or 'completed'
  let grouped = $state(false); // the list is grouped by kind
  let at = $state(0); // the selected row, of those shown
  let detail = $state(null); // { of, description, objectives }: what the plugin said of a quest
  let side = $state('quests'); // the list the keys move in: 'quests' or 'objectives'
  let objectiveAt = $state(-1); // the selected row of the objectives, or -1 while the keys are in the quests
  let unfolded = $state(false); // the done objectives are shown
  let padMap = $state('X');
  let padGroup = $state('Y');
  let list = $state(); // the quests: List.svelte, which keeps the chosen row in view and takes the wheel
  let objectiveList = $state();
  let objectiveScroll = $state(null); // { top, size }: the window as parts of the list; null when all of it shows

  // As the game's own page lists them: the quests under way with the Miscellaneous entry after them, and the
  // completed ones.
  const underWay = $derived(quests ? quests.filter((q) => !q.completed) : []);
  const completed = $derived(quests ? quests.filter((q) => q.completed) : []);
  const ofView = $derived(view === 'completed' ? completed : underWay);
  const tracked = $derived(underWay.filter((q) => q.active).length);

  // Those whose name holds what was typed, in the game's order or under their groups' headings. A heading is
  // { head, kind, label, count }.
  const filter = new Filter({ armed: () => active && !!quests, onchange: refilter });
  const found = $derived(filter.text.trim() ? ofView.filter((q) => filter.test(q.text)) : ofView);
  const shown = $derived.by(() => {
    if (!grouped) return found;
    const rows = [];
    for (const group of groups) {
      const members = found.filter((q) => groupOf(q) === group.kind);
      if (members.length) rows.push({ head: true, kind: group.kind, label: group.label, count: members.length }, ...members);
    }
    return rows;
  });
  const isHead = (row) => !!row?.head;

  // What a row is, for finding it again in a list sent since.
  const idOf = (row) => (row.head ? `head|${row.kind}` : `${row.formID}|${row.instance}|${row.misc ? 'misc' : row.text}`);
  const selected = $derived(isHead(shown[at]) ? null : shown[at]);
  const mine = $derived(detail && selected && detail.of === selected.index ? detail : null);
  const objectives = $derived(mine?.objectives ?? []);

  // The objectives as the right side lists them: the ones still to do, then a row that folds the done ones
  // away ({ fold, count }), and the done ones while it is open. With nothing left to do, the done ones show
  // with no fold.
  const todo = $derived(objectives.filter((o) => !o.completed && !o.failed));
  const done = $derived(objectives.filter((o) => o.completed || o.failed));
  const folds = $derived(todo.length > 0 && done.length > 0);
  const objectiveRows = $derived(folds ? [...todo, { fold: true, count: done.length }, ...(unfolded ? done : [])] : [...todo, ...done]);
  const objectiveOn = $derived(objectiveRows[objectiveAt]);
  const onObjective = $derived(objectiveOn && !objectiveOn.fold ? objectiveOn : null);

  // The game shows the selected objective's target, or else the first objective's.
  const canMap = $derived(showOnMap && !!(onObjective?.target || objectives[0]?.target));
  // Accept does something: a quest under way is tracked or not, as is an objective under Miscellaneous; the
  // fold opens or shuts.
  const canToggle = $derived(side === 'quests' ? !!selected && !selected.completed : !!objectiveOn?.fold || (!!selected?.misc && !!onObjective));

  const clamp = (n, count) => Math.max(0, Math.min(count - 1, n));

  // The row nearest `to` that is a quest, looking `by` first: -1 when there is none.
  function questRow(to, by = 1) {
    if (!shown.length) return -1;
    to = clamp(to, shown.length);
    for (let i = to; i >= 0 && i < shown.length; i += by) if (!isHead(shown[i])) return i;
    for (let i = to; i >= 0 && i < shown.length; i -= by) if (!isHead(shown[i])) return i;
    return -1;
  }

  export function open() {
    quests = null;
    detail = null;
    padMap = padLabel('secondary');
    padGroup = padLabel('tertiary');
    send('open');
  }

  export function update(message) {
    if (message.quests) {
      quests = message.quests;
      showOnMap = !!message.showOnMap;
      detail = null;
      side = 'quests';
      objectiveAt = -1;
      // The quest the game kept selected, in whichever of the two lists it is.
      const kept = quests.find((q) => q.index === message.at);
      if (kept) view = kept.completed ? 'completed' : 'progress';
      at = Math.max(0, questRow(shown.findIndex((q) => !q.head && q.index === message.at)));
      if (selected) send(`select|${selected.index}`);
    } else if (message.objectives) {
      detail = message;
      if (side === 'objectives') objectiveAt = clamp(objectiveAt, objectiveRows.length);
    } else if (message.quest) {
      const quest = quests?.find((q) => q.index === message.quest.index);
      if (quest) quest.active = message.quest.active;
    }
  }

  // The selection goes to a quest, and the keys with it.
  function select(to, by = 1) {
    to = questRow(to, by);
    if (to < 0) return;
    side = 'quests';
    objectiveAt = -1;
    if (to === at && selected) return;
    at = to;
    send(`select|${shown[at].index}`);
  }

  // The list was changed under the selection (what was typed, or another view or grouping): the keys go to the
  // quests, and the selected quest stays selected while it is still shown; when it is not, the first that is.
  let pointed = null; // the quest the plugin was last told is selected
  function refilter() {
    side = 'quests';
    objectiveAt = -1;
    at = Math.max(0, questRow(shown.findIndex((q) => !q.head && q.index === pointed)));
    if (selected && selected.index !== pointed) send(`select|${selected.index}`);
  }
  $effect(() => {
    pointed = selected?.index ?? pointed;
  });

  function toView(to) {
    if (to === view) return;
    view = to;
    refilter();
  }

  function toggleGroup() {
    grouped = !grouped;
    refilter();
  }

  // The list moved the selection itself: the mouse, the wheel, a page of rows, or its place remembered.
  function chosen(to) {
    side = 'quests';
    objectiveAt = -1;
    if (isHead(shown[to])) return select(to);
    send(`select|${shown[to].index}`);
  }

  function toObjective(to) {
    if (!objectiveRows.length) return;
    side = 'objectives';
    objectiveAt = clamp(to, objectiveRows.length);
  }

  function fold() {
    unfolded = !unfolded;
    const at = objectiveRows.findIndex((row) => row.fold);
    if (side === 'objectives' && objectiveAt > at) objectiveAt = at;
  }

  function accept() {
    if (!canToggle) return;
    if (side === 'quests') send(`toggle|${selected.index}`);
    else if (objectiveOn.fold) fold();
    else send(`objective|${selected.index}|${onObjective.index}`);
  }

  function map() {
    if (canMap) send(`map|${selected.index}|${onObjective?.index ?? -1}`);
  }

  // Cancel and back are left to the frame, which closes the Journal: the tab has no state of its own to leave.
  export function action(name, event) {
    if (!quests) return false;
    if (name === 'pageUp' || name === 'pageDown') {
      toView(name === 'pageUp' ? 'progress' : 'completed');
      return true;
    }
    if (name === 'tertiary') {
      if (!event.repeat) toggleGroup();
      return true;
    }
    if (!shown.length) return false;
    if (name === 'up' || name === 'down') {
      const by = name === 'up' ? -1 : 1;
      if (side === 'quests') select(at + by, by);
      else toObjective(objectiveAt + by);
    } else if (name === 'left') {
      select(at);
    } else if (name === 'right') {
      toObjective(Math.max(0, objectiveAt));
    } else if (name === 'accept') {
      if (!event.repeat) accept();
    } else if (name === 'secondary') {
      if (!event.repeat) map();
    } else {
      return false;
    }
    return true;
  }

  // Whether a key is one of the menu's, which the part leaves to it.
  const bound = (code) => Object.values(keys ?? {}).some((codes) => codes?.includes(code));

  // PageUp and PageDown, a window of rows at a time in the list the keys are in; the key for show on map; and
  // the keys for the list's view and grouping.
  export function key(event) {
    if (!quests) return false;
    if ((event.code === viewKey || event.code === groupKey) && !bound(event.code)) {
      if (!event.repeat) event.code === viewKey ? toView(view === 'completed' ? 'progress' : 'completed') : toggleGroup();
      return true;
    }
    if (side === 'quests' && (event.code === 'PageUp' || event.code === 'PageDown')) {
      return !!list?.act(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    }
    const page = pageRows(objectiveList, event);
    if (page) {
      toObjective(objectiveAt + page);
      return true;
    }
    if (event.code !== mapKey || !shown.length) return false;
    if (!event.repeat) map();
    return true;
  }

  // Keeps the selected objective inside its list's window, with every new list too.
  $effect(() => {
    if (objectiveRows.length && objectiveAt >= 0) showRow(objectiveList, objectiveAt);
    objectiveScroll = listWindow(objectiveList);
  });

  // The wheel moves the window, and the selection goes to the row that comes under the pointer.
  function objectiveWheel(event) {
    const to = wheelList(objectiveList, event);
    if (to >= 0) toObjective(to);
    objectiveScroll = listWindow(objectiveList);
  }

  // A click is accept on the row under it, as in the game's own page.
  function press(to) {
    select(to);
    accept();
  }

  function seekObjectives(top) {
    objectiveList.scrollTop = top * objectiveList.scrollHeight;
    objectiveScroll = listWindow(objectiveList);
  }

  function pressObjective(to) {
    toObjective(to);
    accept();
  }

  const objectiveArt = (o) => (o.completed ? 'objective-done' : o.failed ? 'objective-failed' : 'quest-marker');

  // What the keys do here now, for the bar at the frame's foot.
  export function hints() {
    if (filter.typing) return filter.hints();
    if (!quests) return [];
    const lists = [
      { keys: [keyLabel(viewKey)], pad: ['LT', 'RT'], label: view === 'completed' ? 'In progress' : 'Completed', onpick: () => toView(view === 'completed' ? 'progress' : 'completed') },
      { keys: [keyLabel(groupKey)], pad: [padGroup], label: grouped ? 'In order' : 'By kind', onpick: toggleGroup },
    ];
    if (!shown.length) return [...lists, filter.active && filter.clearHint()].filter(Boolean);
    const on = side === 'quests' ? selected?.active : onObjective?.active;
    return [
      canToggle && { action: 'accept', label: objectiveOn?.fold && side === 'objectives' ? (unfolded ? 'Fold away' : 'Unfold') : on ? 'Stop tracking' : 'Track', onpick: accept },
      canMap && { keys: [keyLabel(mapKey)], pad: [padMap], label: 'Show on map', onpick: map },
      side === 'objectives' && { action: 'left', label: 'To the quests', onpick: () => select(at) },
      side === 'quests' && objectiveRows.length && { action: 'right', label: 'To the objectives', onpick: () => toObjective(Math.max(0, objectiveAt)) },
      ...lists,
      filter.active && filter.clearHint(),
    ].filter(Boolean);
  }
</script>

{#snippet objectiveRow(objective, i)}
  <button
    class="objective"
    class:done={objective.completed || objective.failed}
    class:failed={objective.failed}
    class:tracked={objective.active && !objective.completed && !objective.failed}
    class:selected={side === 'objectives' && objectiveAt === i}
    onmousemove={(event) => pointerMoved(event) && toObjective(i)}
    onclick={() => pressObjective(i)}
  >
    <span class="mark"><Art name={objectiveArt(objective)} size={30} glow={objective.active} dim={objective.completed || objective.failed} /></span>
    <span class="name">{objective.text}</span>
    {#if objective.failed}
      <span class="state">Failed</span>
    {:else if objective.target && !objective.completed}
      <span class="pin" title="Can be shown on the map"><Icon name="map" size={20} /></span>
    {/if}
  </button>
{/snippet}

{#if active && quests}
  <div class="quests">
    {#if quests.length}
      <div class="titles">
        <Panel art="quests" kicker={grouped ? 'By kind' : 'In the game’s order'} title="Quests" flush>
          {#snippet aside()}{#if tracked}<Tag label="{tracked} tracked" icon="marker" tone="ice" />{/if}{/snippet}
          <div class="views">
            <button class="view" class:on={view === 'progress'} onclick={() => toView('progress')}>
              <span class="word">In progress</span><span class="count">{underWay.length}</span>
            </button>
            <button class="view" class:on={view === 'completed'} onclick={() => toView('completed')}>
              <span class="word">Completed</span><span class="count">{completed.length}</span>
            </button>
            <button class="grouping" onclick={toggleGroup}>
              <span class="word">Group</span><span class="how">{grouped ? 'Kind' : 'Order'}</span>
            </button>
          </div>
          <FilterField {filter} count={found.length} total={ofView.length} />
          <List
            items={shown}
            bind:selected={at}
            bind:this={list}
            key={idOf}
            same={idOf}
            skip={isHead}
            place="journal/quests/{view}/{grouped ? 'kind' : 'order'}"
            label="Quests"
            quiet={side !== 'quests'}
            onselect={(row, to) => chosen(to)}
            onpick={(row, to) => press(to)}
          >
            {#snippet row(item, here)}
              {#if item.head}
                <div class="group">
                  <span class="label">{item.label}</span>
                  <span class="count">{item.count}</span>
                  <span class="line"></span>
                </div>
              {:else}
                <Row
                  art={artOf(item)}
                  label={item.text}
                  find={filter.text}
                  mark={item.active && !item.completed ? 'marker' : ''}
                  value={item.active && !item.completed ? 'Tracked' : ''}
                  dim={item.completed}
                  selected={here.selected}
                />
              {/if}
            {/snippet}
            {#snippet empty()}
              {#if filter.text.trim() && ofView.length}
                <Empty icon="search" title="No quest is called that." note="Esc clears the filter." />
              {:else if view === 'completed'}
                <Empty art="quest-completed" title="No quest completed yet." note="A quest you see through to its end is kept here." />
              {:else}
                <Empty art="empty-quests" title="No quest under way." note="A quest you take up is written here, with what it asks of you." />
              {/if}
            {/snippet}
          </List>
        </Panel>
      </div>

      <div class="detail">
        {#if selected}
          <Panel art={artOf(selected)} kicker={selected.misc ? 'Miscellaneous' : (kinds[selected.type] ?? '')} title={selected.text}>
            {#snippet aside()}
              {#if selected.completed}
                <Tag label="Completed" art="objective-done" tone="gain" />
              {:else if selected.active}
                <Tag label="Tracked" icon="marker" tone="ice" />
              {/if}
            {/snippet}
            <div class="read">
              {#if objectiveRows.length}
                <section class="part objectives">
                  <div class="cap"><span class="word">Objectives</span>{#if todo.length}<span class="count">{todo.length}</span>{/if}<span class="line"></span></div>
                  <div class="window">
                    <div class="list" bind:this={objectiveList} onwheel={objectiveWheel}>
                      {#each objectiveRows as row, i (row.fold ? 'fold' : row.index)}
                        {#if row.fold}
                          <button
                            class="fold"
                            class:unfolded
                            class:selected={side === 'objectives' && objectiveAt === i}
                            onmousemove={(event) => pointerMoved(event) && toObjective(i)}
                            onclick={() => pressObjective(i)}
                          >
                            <span class="chevron"><Icon name="right" size={16} /></span>
                            <span class="word">{done.some((o) => o.failed) ? 'Done and failed' : 'Completed objectives'}</span>
                            <span class="count">{row.count}</span>
                            <span class="line"></span>
                          </button>
                        {:else}
                          {@render objectiveRow(row, i)}
                        {/if}
                      {/each}
                    </div>
                    {#if objectiveScroll}<Scrollbar top={objectiveScroll.top} size={objectiveScroll.size} onseek={seekObjectives} />{/if}
                  </div>
                </section>
              {/if}

              {#if mine?.description}
                <section class="part journal">
                  <div class="cap"><span class="word">Journal</span><span class="line"></span></div>
                  <div class="story"><ScrollArea><p>{mine.description}</p></ScrollArea></div>
                </section>
              {/if}
            </div>
          </Panel>
        {:else}
          <div class="none">
            <Panel>
              <Empty art="quests" title="No quest chosen." note="Choose a quest on the left to read what it asks of you." />
            </Panel>
          </div>
        {/if}
      </div>
    {:else}
      <div class="none">
        <Panel>
          <Empty art="empty-quests" title="No active quests." note="A quest you take up is written here, with what it asks of you." />
        </Panel>
      </div>
    {/if}
  </div>
{/if}

<style>
  /* Fills the frame's sheet: the quests in a plate at the left, the chosen one in a plate beside it. */
  .quests {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
  }

  .titles {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 640);
  }

  .detail,
  .none {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .detail {
    margin-left: calc(var(--uf) * 28);
  }

  .quests :global(.panel) {
    flex: 1;
  }

  /* Nothing to list: said in the middle of the plate. */
  .none :global(.body) {
    align-items: center;
    justify-content: center;
  }

  /* The two lists the quests can be, as small tabs, and how they are grouped at the right. */
  .views {
    display: flex;
    align-items: stretch;
    flex: none;
    height: calc(var(--u) * 52);
    padding: 0 var(--ls-s5);
    background: linear-gradient(90deg, rgba(255, 255, 255, .07), rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .views button {
    position: relative;
    display: flex;
    align-items: center;
    margin: 0;
    padding: 0;
    border: 0;
    font: inherit;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    background: none;
    cursor: pointer;
    transition: color var(--ls-t2) ease;
  }

  .view {
    margin-right: var(--ls-s6) !important;
  }

  .view:hover,
  .grouping:hover {
    color: var(--ls-ink-2);
  }

  .view .count {
    margin-left: var(--ls-s2);
    font-variant-numeric: tabular-nums;
    color: var(--ls-mute);
    opacity: .8;
  }

  /* The list shown: lit, with a line of light under it that sits on the strip's own line. */
  .view.on {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .45);
  }

  .view.on .count {
    color: var(--ls-ice);
    opacity: 1;
  }

  .view.on::after {
    content: '';
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: calc(var(--u) * 2);
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .2), var(--ls-ink) 30%, var(--ls-ink) 70%, rgba(var(--ls-ice-rgb), .2));
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-near);
  }

  .grouping {
    margin-left: auto !important;
  }

  .grouping .how {
    margin-left: var(--ls-s2);
    color: var(--ls-ink-2);
  }

  /* A group's heading in the list: its name and how many under it in small capitals, and a line that runs on
     to the list's edge. It stands at the foot of its row, close over its first quest. */
  .group {
    display: flex;
    align-items: flex-end;
    width: 100%;
    height: 100%;
    box-sizing: border-box;
    padding: 0 var(--ls-s5) calc(var(--u) * 8) calc(var(--u) * 20);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    white-space: nowrap;
  }

  .group .label {
    color: var(--ls-ink-2);
  }

  .group .count {
    margin-left: var(--ls-s2);
    color: var(--ls-ice);
  }

  .group .line,
  .cap .line,
  .fold .line {
    flex: 1;
    height: 1px;
    margin: 0 0 calc(var(--u) * 6) var(--ls-s3);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0));
  }

  /* The quest's side: its objectives, then its journal. */
  .read {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .part {
    display: flex;
    flex-direction: column;
    min-height: 0;
  }

  /* The objectives take what they need, to most of the plate; the journal takes the rest. */
  .objectives {
    flex: 0 1 auto;
    max-height: 64%;
  }

  .journal {
    flex: 1 1 0;
    min-height: calc(var(--u) * 140);
    margin-top: var(--ls-s5);
  }

  .objectives:only-child,
  .journal:only-child {
    max-height: none;
    margin-top: 0;
  }

  /* A part's heading: small capitals, spaced wide, with a line that runs on to the plate's edge. */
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

  .cap .count {
    margin-left: var(--ls-s2);
    color: var(--ls-ice);
  }

  .story {
    display: flex;
    flex: 1;
    min-height: 0;
    padding-left: calc(var(--u) * 14);
  }

  .story p {
    max-width: calc(var(--u) * 1040);
    margin: 0;
    white-space: pre-wrap;
    font-size: var(--ls-text-body);
    line-height: 1.6;
    color: var(--ls-ink-2);
  }

  /* The objectives' window. The page scrolls it: to keep the chosen one in view, and by the wheel. */
  .window {
    display: flex;
    flex: 0 1 auto;
    min-height: 0;
  }

  .list {
    flex: 1;
    min-width: 0;
    overflow: hidden;
  }

  /* An objective can run to several lines. */
  .objective,
  .fold {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    min-height: calc(var(--u) * 50);
    margin: 0;
    padding: calc(var(--u) * 9) var(--ls-s4) calc(var(--u) * 9) calc(var(--u) * 14);
    border: 0;
    box-sizing: border-box;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    color: var(--ls-ink);
    background: linear-gradient(90deg, rgba(255, 255, 255, .07), rgba(255, 255, 255, .07) 70%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    cursor: pointer;
  }

  .objective.tracked .name {
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .35);
  }

  .objective.done {
    color: var(--ls-mute);
  }

  /* The fold over the done objectives: a chevron that turns down as it opens, small capitals, and a line. */
  .fold {
    min-height: calc(var(--u) * 48);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
    background: none;
  }

  .fold .chevron {
    display: flex;
    flex: none;
    justify-content: center;
    width: calc(var(--u) * 30);
    margin-right: var(--ls-s3);
    color: var(--ls-mute);
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .fold.unfolded .chevron {
    transform: rotate(90deg);
  }

  .fold .count {
    margin-left: var(--ls-s2);
    color: var(--ls-mute);
  }

  .fold .line {
    margin-bottom: 0;
    align-self: center;
  }

  /* The chosen objective is lit as the chosen row of a list is. */
  .objective.selected,
  .fold.selected {
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
  }

  .objective.selected::before,
  .fold.selected::before {
    content: '';
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .fold.selected {
    color: var(--ls-ink);
  }

  .mark {
    flex: none;
    margin-right: var(--ls-s3);
  }

  .name {
    flex: 1;
    min-width: 0;
  }

  /* The objective has a place the map can show: a small pin at the right. */
  .pin {
    display: flex;
    flex: none;
    margin-left: var(--ls-s5);
    color: var(--ls-ice);
    opacity: .85;
  }

  .state {
    flex: none;
    margin-left: var(--ls-s5);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .failed .state {
    color: var(--ls-loss);
  }
</style>
