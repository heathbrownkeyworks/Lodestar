<script>
  // Swiftly Order Squad's follower menu: the followers the mod sent, each switched on or off, and four commands
  // for the ones that are on.
  //   menu       the plugin's { followers, serial } (docs/contracts/uiext.md, kind "squad")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): one message for the plugin. A command or back ends the menu; a follower switched or
  //              hidden does not.
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Two places hold the keys: the followers (left) and the commands (right). Up and down move in each; right from
  // the followers goes to the commands, and left from the commands' left column comes back. Accept on a follower
  // switches it; holding accept for two seconds, or the Delete key, or the row's own mark, hides it from the menu
  // (the mod lists it in its MCM for putting back). Accept on a command applies it to the followers that are on
  // and closes. Cancel and Escape close without a command.
  import { untrack } from 'svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Art from '@lodestar/ui/Art.svelte';

  let { menu, sent = false, say, hints = $bindable([]) } = $props();

  // How long accept is held to hide a follower, as the movie asked.
  const HOLD = 2000;
  const ROW = 52;
  const SHOWN = 8;

  const commands = [
    { id: 'StopWaiting', label: 'Stop waiting', note: 'Follow you again', art: 'sun' },
    { id: 'StartWaiting', label: 'Start waiting', note: 'Stay where they stand', art: 'wait' },
    { id: 'Teleport', label: 'Teleport', note: 'Bring them to you', art: 'summon' },
    { id: 'Inventory', label: 'Inventory', note: 'Open their packs, one by one', art: 'pocket' },
  ];

  let followers = $state(untrack(() => (menu.followers ?? []).map((follower) => ({ ...follower }))));
  let serial = untrack(() => menu.serial);
  let zone = $state(untrack(() => ((menu.followers ?? []).length ? 'followers' : 'commands')));
  let at = $state(0); // the chosen follower
  let cmd = $state(0); // the chosen command
  let list = $state();
  let heldSince = 0; // when the accept key went down, while it is down
  let heldAt = -1; // the follower it went down on
  let hid = false; // this hold has hidden its follower already

  // The mod sent the list again while the menu was up.
  $effect.pre(() => {
    const now = menu.serial;
    untrack(() => {
      if (now === serial) return;
      serial = now;
      followers = (menu.followers ?? []).map((follower) => ({ ...follower }));
      at = Math.min(at, Math.max(0, followers.length - 1));
      if (!followers.length) zone = 'commands';
    });
  });

  const on = $derived(followers.filter((follower) => follower.enabled).length);
  const who = $derived(on === 0 ? 'Nobody is switched on' : on === 1 ? 'Applies to 1 follower' : `Applies to ${on} followers`);

  function command(place) {
    if (sent) return;
    say?.(`command|${commands[place].id}`, true);
  }

  function toggle(place) {
    const follower = followers[place];
    if (sent || !follower) return;
    follower.enabled = !follower.enabled;
    say?.(`toggle|${place}|${follower.enabled ? 1 : 0}`, false);
  }

  function hide(place) {
    if (sent || !followers[place]) return;
    say?.(`hide|${place}`, false);
    followers.splice(place, 1);
    at = Math.min(at, Math.max(0, followers.length - 1));
    if (!followers.length) zone = 'commands';
  }

  function close() {
    if (!sent) say?.('close', true);
  }

  export function act(action, event) {
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) close();
      return;
    }
    if (zone === 'followers') {
      if (list?.act(action, event)) return;
      if (action === 'accept') {
        if (!event.repeat) {
          heldSince = Date.now();
          heldAt = at;
          hid = false;
          toggle(at);
        } else if (!hid && heldAt === at && Date.now() - heldSince >= HOLD) {
          hid = true;
          hide(at);
          heldAt = -1;
        }
      } else if (action === 'right' && !event.repeat) zone = 'commands';
      return;
    }
    if (event.repeat && action === 'accept') return;
    if (action === 'accept') command(cmd);
    else if (action === 'up' && cmd >= 2) cmd -= 2;
    else if (action === 'down' && cmd < 2) cmd += 2;
    else if (action === 'right' && cmd % 2 === 0) cmd += 1;
    else if (action === 'left') {
      if (cmd % 2 === 1) cmd -= 1;
      else if (followers.length) zone = 'followers';
    }
  }

  // The Delete key hides the chosen follower.
  function onKey(event) {
    if (event.code === 'Delete' && zone === 'followers' && !sent && !event.repeat) hide(at);
  }

  $effect(() => {
    hints = [
      zone === 'followers' ? { action: 'accept', label: followers[at] ? (followers[at].enabled ? 'Switch off' : 'Switch on') : 'Switch', onpick: () => toggle(at) } : { action: 'accept', label: commands[cmd].label, onpick: () => command(cmd) },
      zone === 'followers' && { keys: ['Del'], pad: [], label: 'Hide', onpick: () => hide(at) },
      zone === 'followers' && { keys: [], pad: ['A (hold)'], label: 'Hide', onpick: () => hide(at) },
      (zone === 'followers' || followers.length > 0) && { action: zone === 'followers' ? 'right' : 'left', label: zone === 'followers' ? 'Commands' : 'Followers', onpick: () => (zone = zone === 'followers' ? 'commands' : followers.length ? 'followers' : 'commands') },
      { action: 'cancel', label: 'Close', onpick: close },
    ].filter(Boolean);
  });
</script>

<svelte:window onkeydown={onKey} />

<Dialog art="guard" kicker="Swiftly Order Squad" title="Command your followers" width={1060}>
  <div class="squad">
    <section class="people" class:here={zone === 'followers'}>
      <h3>Followers <span class="count">{followers.length ? `${on} of ${followers.length} on` : ''}</span></h3>
      <div class="rows" style:height="calc(var(--u) * {Math.min(SHOWN, Math.max(followers.length, 5)) * ROW})">
        <List
          bind:this={list}
          items={followers}
          bind:selected={at}
          rowHeight={ROW}
          key={(follower) => follower}
          quiet={zone !== 'followers'}
          label="Followers"
          onselect={() => (zone = 'followers')}
          onpick={(follower, index) => {
            at = index;
            zone = 'followers';
            toggle(index);
          }}
        >
          {#snippet row(follower, here)}
            <Row label={follower.name} selected={here.selected && zone === 'followers'} dim={!follower.enabled}>
              {#snippet lead()}<span class="pip" class:on={follower.enabled}>{#if follower.enabled}<Icon name="check" size={14} />{/if}</span>{/snippet}
              {#snippet trail()}
                <button class="hide" type="button" title="Hide from this menu" aria-label="Hide {follower.name} from this menu" onclick={(event) => { event.stopPropagation(); hide(followers.indexOf(follower)); }}>
                  <Icon name="close" size={16} />
                </button>
              {/snippet}
            </Row>
          {/snippet}
          {#snippet empty()}
            <Empty icon="person" title="No followers." note="Followers the mod knows of show here." />
          {/snippet}
        </List>
      </div>
    </section>

    <section class="orders" class:here={zone === 'commands'}>
      <h3>Commands <span class="count">{who}</span></h3>
      <div class="tiles">
        {#each commands as item, place}
          <button class="tile" type="button" class:chosen={zone === 'commands' && cmd === place} onclick={() => { cmd = place; zone = 'commands'; command(place); }} onmouseenter={() => { if (!sent) { cmd = place; zone = 'commands'; } }}>
            <span class="art"><Art name={item.art} size={64} glow lit={zone === 'commands' && cmd === place} /></span>
            <span class="label">{item.label}</span>
            <span class="note">{item.note}</span>
          </button>
        {/each}
      </div>
    </section>
  </div>
</Dialog>

<style>
  .squad {
    display: flex;
    gap: var(--ls-s5);
    margin: 0 calc(var(--u) * -12);
    text-align: left;
  }

  .people {
    flex: 0 0 46%;
    min-width: 0;
  }

  .orders {
    flex: 1;
    min-width: 0;
  }

  h3 {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin: 0 0 var(--ls-s3);
    padding: 0 calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .here h3 {
    color: var(--ls-ink);
  }

  .count {
    font-size: var(--ls-text-caption);
    letter-spacing: .04em;
    text-transform: none;
    color: var(--ls-faint);
  }

  .rows {
    display: flex;
    min-height: 0;
  }

  /* Whether a follower is switched on: a box, checked when it is. */
  .pip {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    color: var(--ls-ice);
    border: 1px solid var(--ls-metal-soft);
  }

  .pip.on {
    border-color: rgba(var(--ls-ice-rgb), .7);
    background: var(--ls-ice-veil);
  }

  .hide {
    display: flex;
    margin-left: calc(var(--u) * 8);
    padding: calc(var(--u) * 4);
    color: var(--ls-faint);
    background: none;
    border: 0;
    cursor: pointer;
    opacity: 0;
    order: 3;
  }

  :global([aria-selected='true']) .hide,
  .hide:hover,
  .hide:focus {
    opacity: 1;
  }

  .hide:hover {
    color: var(--ls-loss);
  }

  .tiles {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: var(--ls-s3);
    padding: 0 calc(var(--u) * 12);
  }

  .tile {
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: var(--ls-s4) var(--ls-s3);
    min-height: calc(var(--u) * 168);
    font: inherit;
    color: var(--ls-ink-2);
    background: rgba(255, 255, 255, .03);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    cursor: pointer;
    transition: background var(--ls-t2) ease, border-color var(--ls-t2) ease;
  }

  .tile.chosen {
    color: var(--ls-ink);
    background: var(--ls-ice-veil);
    border-color: rgba(var(--ls-ice-rgb), .7);
    box-shadow: 0 0 calc(var(--u) * 18) var(--ls-ice-glow);
  }

  .art {
    display: flex;
    margin-bottom: var(--ls-s2);
  }

  .label {
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track);
  }

  .note {
    margin-top: var(--ls-s1);
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
    text-align: center;
  }
</style>
