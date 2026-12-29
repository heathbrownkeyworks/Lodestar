<script>
  // The Character Sheet, behind the star: Lodestar's own reading of the character, in two tabs. It is read,
  // not chosen from. The player's sheet (Statistics, Factions): left and right (the d-pad on the pad, which this
  // page has as keys), Q and E and a click on a tab go between the two. The followers' sheets (Follower Character
  // Sheets: Statistics, Spells): a row of the followers over the sheet, left and right (and a click on one) go from
  // follower to follower, and up and down, Q and E and a click on a tab go between the two tabs. Up to six
  // followers are cards with their name and level; more (a framework may give twenty) are their portraits alone,
  // in a row that keeps the one shown in sight, with which of how many it is.
  //   sheet   the plugin's character (docs/contracts/hub.md, update { character }), or null until it answers
  //   party   for the followers' sheets: the plugin's followers (update { followers }), or null until it
  //           answers. Left out for the player's sheet.
  //   hint    (hints): what the keys do now, for the bar at the foot
  // The page hands on the menu actions with action(), and the keys that are none with key().
  import { onMount } from 'svelte';
  import { portraitUrl } from '@lodestar/ui/paths';
  import Title from '@lodestar/ui/Title.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Portrait from '@lodestar/ui/Portrait.svelte';
  import Statistics from './Statistics.svelte';
  import Factions from './Factions.svelte';
  import Spells from './Spells.svelte';

  let { sheet = null, party = undefined, hint } = $props();

  const followers = $derived(party !== undefined);

  const tabs = $derived([
    { id: 'statistics', label: 'Statistics', art: 'stats' },
    followers ? { id: 'spells', label: 'Spells', art: 'hub-magic' } : { id: 'factions', label: 'Factions', art: 'quest-daedric' },
  ]);
  let tab = $state('statistics');
  let at = $state(0); // the follower shown
  const shown = $derived(followers ? (party?.[Math.min(at, party.length - 1)] ?? null) : sheet);

  // More followers than fit as cards: their portraits alone, the one shown kept in sight.
  const crowded = 6;
  const compact = $derived((party?.length ?? 0) > crowded);
  let strip = $state();
  $effect(() => {
    const index = Math.min(at, (party?.length ?? 1) - 1);
    if (!strip || !compact) return;
    const one = strip.children[index];
    if (!one) return;
    const left = one.offsetLeft - strip.offsetLeft;
    const right = left + one.offsetWidth;
    if (left < strip.scrollLeft) strip.scrollLeft = left;
    else if (right > strip.scrollLeft + strip.clientWidth) strip.scrollLeft = right - strip.clientWidth;
  });
  const waiting = $derived(followers ? party === null : sheet === null);

  function step(by) {
    const now = tabs.findIndex((each) => each.id === tab);
    tab = tabs[(now + by + tabs.length) % tabs.length].id;
  }

  function stepFollower(by) {
    if (!party || party.length < 2) return;
    at = (Math.min(at, party.length - 1) + by + party.length) % party.length;
  }

  export function action(what, event) {
    if (event?.repeat) return;
    if (followers) {
      if (what === 'left') stepFollower(-1);
      else if (what === 'right') stepFollower(1);
      else if (what === 'up' || what === 'previousTab') step(-1);
      else if (what === 'down' || what === 'nextTab') step(1);
      return;
    }
    if (what === 'left' || what === 'previousTab') step(-1);
    else if (what === 'right' || what === 'nextTab') step(1);
  }

  // The E that picked the sheet in the list is still being handed round when the sheet comes up: a key
  // pressed before the sheet was there is not its own. The sheet listens from the next task on, which comes
  // only after that key has gone round every listener (event.timeStamp is no help: WebKit's is not on
  // performance.now()'s clock).
  let armed = false;
  onMount(() => {
    const wait = setTimeout(() => (armed = true));
    return () => clearTimeout(wait);
  });

  export function key(event) {
    if (!armed) return;
    if (event.code !== 'KeyQ' && event.code !== 'KeyE') return;
    event.preventDefault();
    if (!event.repeat) step(event.code === 'KeyQ' ? -1 : 1);
  }

  $effect(() => {
    const other = tabs.find((each) => each.id !== tab);
    const list = [];
    if (shown && followers && party.length > 1) {
      list.push({ action: ['left', 'right'], label: 'Follower', onpick: () => stepFollower(1) });
    }
    if (shown) {
      list.push({ keys: ['Q', 'E'], pad: ['dpad'], label: other.label, onpick: () => (tab = other.id) });
    }
    hint(list);
  });
</script>

<div class="character">
  <div class="top">
    <Title name={followers ? 'Follower Character Sheets' : 'Character Sheet'} art={followers ? 'follower' : 'character'} />
    {#if shown}
      <div class="tabs">
        <TabBar {tabs} selected={tab} size="small" keys={['Q', 'E']} pad={[]} onselect={(id) => (tab = id)} />
      </div>
    {/if}
  </div>

  {#if followers && party?.length}
    <div class="party" class:compact>
      <div class="strip" bind:this={strip} role="tablist" aria-label="Followers">
        {#each party as one, i (one.form)}
          <button
            class="one"
            class:picked={one === shown}
            role="tab"
            aria-selected={one === shown}
            title={one.name}
            onclick={() => (at = i)}
          >
            <span class="face"><Portrait src={portraitUrl(one.file ?? '')} square /></span>
            {#if !compact}
              <span class="who">
                <span class="name">{one.name}</span>
                <span class="level">Level {one.level}</span>
              </span>
            {/if}
          </button>
        {/each}
      </div>
      {#if compact}
        <span class="which"><b>{Math.min(at, party.length - 1) + 1}</b> of {party.length}</span>
      {/if}
    </div>
  {/if}

  {#if shown}
    {#key `${shown.form ?? 'player'}|${tab}`}
      <div class="page">
        {#if tab === 'statistics'}
          <Statistics sheet={shown} />
        {:else if followers}
          <Spells spells={shown.spells ?? []} />
        {:else}
          <Factions factions={shown.factions} />
        {/if}
      </div>
    {/key}
  {:else if waiting}
    <div class="wait"><Spinner label={followers ? 'Reading your followers...' : 'Reading your character...'} /></div>
  {:else}
    <div class="wait">
      <Empty art="follower" title="No one is following you." note="Followers who travel with you have their sheets here." />
    </div>
  {/if}
</div>

<style>
  .character {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  .top {
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
    flex: none;
    margin-bottom: calc(var(--u) * 22);
  }

  .tabs {
    flex: none;
    min-width: calc(var(--u) * 420);
  }

  /* The followers, each a small card of their portrait and name, the one shown lit in gold. */
  .party {
    display: flex;
    align-items: center;
    flex: none;
    margin-bottom: calc(var(--u) * 18);
    gap: calc(var(--u) * 16);
  }

  .strip {
    display: flex;
    flex: 1;
    min-width: 0;
    gap: calc(var(--u) * 12);
    overflow: hidden;
  }

  /* Many followers: a portrait each, square, the one shown lit. */
  .compact .strip {
    gap: calc(var(--u) * 8);
    padding: calc(var(--u) * 6) calc(var(--u) * 2);
  }

  .compact .one {
    flex: none;
    padding: calc(var(--u) * 3);
  }

  .compact .face {
    width: calc(var(--u) * 58);
    height: calc(var(--u) * 58);
  }

  .which {
    flex: none;
    font-size: var(--ls-text-small);
    white-space: nowrap;
    color: var(--ls-mute);
  }

  .which b {
    font-size: calc(var(--u) * 24);
    font-weight: 500;
    color: var(--ls-gold-lit);
  }

  .one {
    display: flex;
    align-items: center;
    flex: 0 1 calc(var(--u) * 260);
    min-width: 0;
    padding: calc(var(--u) * 6);
    padding-right: calc(var(--u) * 14);
    gap: calc(var(--u) * 12);
    border: 1px solid rgba(255, 255, 255, .12);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), .82), rgba(var(--ls-shadow-rgb), .82));
    color: var(--ls-ink-2);
    font: inherit;
    text-align: left;
    cursor: pointer;
    transition: border-color var(--ls-t2) var(--ls-ease-out), box-shadow var(--ls-t2) var(--ls-ease-out);
  }

  .one:hover {
    border-color: rgba(var(--ls-gold-rgb), .45);
  }

  .one.picked {
    border-color: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-gold-rgb), .35);
    color: var(--ls-ink);
  }

  .face {
    display: flex;
    flex: none;
    width: calc(var(--u) * 56);
    height: calc(var(--u) * 56);
  }

  .one:not(.picked) .face {
    opacity: .7;
  }

  .who {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .name {
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .level {
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .picked .level {
    color: var(--ls-gold-lit);
  }

  .page {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .wait {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
  }
</style>
