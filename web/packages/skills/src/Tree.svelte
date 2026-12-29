<script>
  // A skill's perks as a constellation: a star for each perk where the game puts it, and a line from each
  // perk to those that lead to it. A star tells its perk's state: taken (lit, with a line of gold to it),
  // some ranks taken, can be taken now (a pale ring that breathes) or not yet (dim). The stars are fitted to the
  // box whatever the game's positions are; where they stand close, a star has its name only if there is room.
  //   tree       the game's nodes (docs/contracts/skills.md)
  //   selected   the chosen star's id, or null
  //   active     the keys are in the tree: the chosen star is ringed, and the pointer chooses
  //   points     the perks the player may take
  //   level      the skill's level without effects
  //   label      what the tree is of, for the accessibility tree
  //   onselect   (id): the pointer came over a star
  //   onpick     (id): a star was clicked
  // tree.act(direction) moves the chosen star: true when there was one that way.
  import { onMount } from 'svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import { pointerMoved } from '@lodestar/ui';
  import { frameUnit, onUnit, unit } from '@lodestar/ui/unit';
  import { layout, stateOf, toward } from './tree.js';

  let { tree = [], selected = null, active = false, points = 0, level, label = '', onselect, onpick } = $props();

  let box;
  // The box is part of the menu's frame, so the stars stand where they would at any UI scale; a star and its
  // name are what is in it, in --u (unit: the full unit, frameUnit, at the UI scale).
  let size = $state({ width: 0, height: 0, frame: 1, unit: 1 });

  function measure() {
    size = { width: box?.clientWidth ?? 0, height: box?.clientHeight ?? 0, frame: frameUnit(), unit: unit() };
  }

  const drawn = $derived(layout(tree, size.width, size.height));
  // A star is half the way to its nearest neighbour across (in full units), within what reads and what fits,
  // and is drawn at the UI scale.
  const star = $derived(Math.round(Math.min(64, Math.max(30, (drawn.near / size.frame) * 0.5))));
  // A line stops short of the stars it joins.
  const clear = $derived(star * size.unit * 0.72);
  const states = $derived(new Map(drawn.places.map(({ node }) => [node.id, stateOf(node, points, level)])));

  const nameOf = (rank) => (typeof rank?.name === 'string' && rank.name.trim()) || 'Unnamed';

  // The stars that have their names under them: each whose name has room, clear of every other star and of
  // the names already given room. Those the player can do something with are asked first. The chosen star
  // has its name whatever is under it.
  const first = { can: 0, part: 1, taken: 2, not: 3 };
  const named = $derived.by(() => {
    const unit = size.unit;
    const half = (star / 2) * unit;
    const boxes = drawn.places.map((place) => ({ left: place.x - half, right: place.x + half, top: place.y - half, bottom: place.y + half }));
    const shown = new Set();
    const order = drawn.places.map((place, index) => index).sort((a, b) => first[states.get(drawn.places[a].node.id).state] - first[states.get(drawn.places[b].node.id).state]);
    for (const index of order) {
      const place = drawn.places[index];
      const told = states.get(place.node.id);
      const long = nameOf(told.shown).length * 7.8 + 14;
      const width = Math.min(150, long) * unit;
      const height = ((told.ranks.length > 1 ? 16 : 0) + (long > 150 ? 36 : 18)) * unit;
      const top = place.y + half + 14 * unit;
      const box = { left: place.x - width / 2, right: place.x + width / 2, top, bottom: top + height };
      if (boxes.some((other, at) => at !== index && other.left < box.right && other.right > box.left && other.top < box.bottom && other.bottom > box.top)) continue;
      boxes.push(box);
      shown.add(place.node.id);
    }
    return shown;
  });
  const words = { taken: 'taken', part: 'some ranks taken', can: 'can be taken', not: 'not yet' };

  export function act(direction) {
    const to = toward(drawn.places, selected, direction);
    if (to === null) return false;
    onselect?.(to);
    return true;
  }

  onMount(() => {
    measure();
    return onUnit(measure);
  });
</script>

<div class="tree" class:active bind:this={box} role="group" aria-label={label}>
  {#each drawn.lines as line (`${line.from.id}-${line.to.id}`)}
    {@const from = states.get(line.from.id)}
    {@const to = states.get(line.to.id)}
    <span
      class="line"
      class:lit={from.taken > 0 && to.taken > 0}
      class:way={from.taken > 0 && !to.taken}
      style:left="{line.x + Math.cos(line.angle) * clear}px"
      style:top="{line.y + Math.sin(line.angle) * clear}px"
      style:width="{Math.max(0, line.length - clear * 2)}px"
      style:transform="rotate({line.angle}rad)"
    ></span>
  {/each}

  {#each drawn.places as place, order (place.node.id)}
    {@const told = states.get(place.node.id)}
    {@const chosen = place.node.id === selected}
    <!-- svelte-ignore a11y_click_events_have_key_events, a11y_interactive_supports_focus -->
    <div
      class="node {told.state}"
      class:chosen
      style:left="{place.x}px"
      style:top="{place.y}px"
      style:width="calc(var(--u) * {star})"
      style:height="calc(var(--u) * {star})"
      style:margin="calc(var(--u) * {-star / 2})"
      style:animation-delay="{Math.min(order, 24) * 18}ms"
      role="button"
      aria-label="{nameOf(told.shown)}, {words[told.state]}"
      aria-current={chosen ? 'true' : undefined}
      data-id={place.node.id}
      data-state={told.state}
      onmouseenter={(event) => active && pointerMoved(event) && onselect?.(place.node.id)}
      onclick={() => onpick?.(place.node.id)}
    >
      <span class="star">
        {#if told.state === 'can'}<span class="call"></span>{/if}
        {#if chosen}<span class="ring"></span>{/if}
        <Art name="perk" size={star} glow={told.taken > 0} lit={told.taken > 0 || chosen} dim={told.state === 'not'} />
      </span>
      <span class="under" class:shown={named.has(place.node.id) || chosen}>
        {#if told.ranks.length > 1}
          {#if told.ranks.length <= 6}
            <span class="pips">{#each told.ranks as rank}<span class="pip" class:lit={rank.taken}></span>{/each}</span>
          {:else}
            <span class="count">{told.taken}/{told.ranks.length}</span>
          {/if}
        {/if}
        <span class="name">{nameOf(told.shown)}</span>
      </span>
    </div>
  {/each}
</div>

<style>
  .tree {
    position: relative;
    width: 100%;
    height: 100%;
  }

  /* A line from a perk to the one it leads to: faint until the way is walked, then gold. */
  .line {
    position: absolute;
    height: 2px;
    margin-top: -1px;
    transform-origin: 0 50%;
    background: rgba(255, 255, 255, .14);
    pointer-events: none;
    animation: ls-fade var(--ls-t4) ease both;
  }

  .line.way {
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .7), rgba(255, 255, 255, .2));
  }

  .line.lit {
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .7);
  }

  .node {
    position: absolute;
    cursor: pointer;
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .node.chosen {
    z-index: 2;
  }

  /* The star itself steps forward when the keys are on it; its name stays where it is. */
  .star {
    position: relative;
    display: block;
    width: 100%;
    height: 100%;
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .active .node.chosen .star {
    transform: scale(1.16);
  }

  .node:hover {
    z-index: 3;
  }

  /* The light a taken perk gives off beyond its own glow. */
  .taken .star::before,
  .part .star::before {
    content: '';
    position: absolute;
    top: -30%;
    right: -30%;
    bottom: -30%;
    left: -30%;
    border-radius: 50%;
    background: radial-gradient(circle, rgba(var(--ls-gold-rgb), .34), rgba(var(--ls-gold-rgb), 0) 68%);
    pointer-events: none;
  }

  /* A perk that can be taken now calls for it. */
  .call {
    position: absolute;
    top: -12%;
    right: -12%;
    bottom: -12%;
    left: -12%;
    border: 1px solid rgba(var(--ls-ice-rgb), .9);
    border-radius: 50%;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .5);
    pointer-events: none;
    animation: ls-breathe 2.4s ease-in-out infinite;
  }

  /* The chosen star: quiet while the keys are in the list, a ring of gold when they are here. */
  .ring {
    position: absolute;
    top: -22%;
    right: -22%;
    bottom: -22%;
    left: -22%;
    border: 1px solid rgba(255, 255, 255, .3);
    border-radius: 50%;
    pointer-events: none;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .active .ring {
    border-color: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-gold-rgb), .6);
  }

  /* Under a star: its ranks as pips, and its name. */
  .under {
    position: absolute;
    top: 100%;
    left: 50%;
    display: none;
    flex-direction: column;
    align-items: center;
    width: calc(var(--u) * 150);
    margin: calc(var(--u) * 18) 0 0 calc(var(--u) * -75);
    pointer-events: none;
  }

  .under.shown,
  .node:hover .under {
    display: flex;
  }

  .pips {
    display: flex;
    margin-bottom: calc(var(--u) * 4);
  }

  .pip {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin: 0 calc(var(--u) * 2.5);
    background: rgba(255, 255, 255, .2);
    transform: rotate(45deg);
  }

  .pip.lit {
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 6) rgba(var(--ls-gold-rgb), .8);
  }

  .count {
    margin-bottom: calc(var(--u) * 2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    color: var(--ls-gold-lit);
  }

  /* Two lines at most. */
  .name {
    display: -webkit-box;
    max-width: 100%;
    padding: 0 calc(var(--u) * 6);
    overflow: hidden;
    border-radius: calc(var(--u) * 3);
    background: rgba(var(--ls-canvas-rgb), .6);
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    font-size: var(--ls-text-caption);
    line-height: 1.2;
    text-align: center;
    overflow-wrap: break-word;
    color: var(--ls-mute);
    text-shadow: var(--ls-text-shadow);
  }

  .taken .name,
  .part .name {
    color: var(--ls-gold-ink);
  }

  .can .name {
    color: var(--ls-ink-2);
  }

  .not .name {
    color: var(--ls-faint);
  }

  .node.chosen .name,
  .node:hover .name {
    color: var(--ls-ink);
  }
</style>
