<script>
  // The mod configuration menu. Two views on two plates:
  //   the list   every mod that has registered a menu, in a long list at the left, and the one the selection
  //              rests on beside it
  //   a mod      its pages at the left, in the list's place, and the page chosen beside it, as the mod's script
  //              built it: its options in SkyUI's two columns, and the help line of the one the selection is on
  // Opened from the Journal's Mod Configuration entry; going back from the list returns there.
  // docs/contracts/mcm.md has every message: the page is shown with { mods, registering }, sends 'open|<id>' for a
  // mod, then 'page|<index>', 'highlight|<place>', 'select|<place>' and the rest while it is open, 'leave' when the
  // player goes back to the list, and 'back' when the player is done.
  //
  // The list is in the order of the mods' names. Typing narrows it to the mods whose name holds what was typed
  // (filter.svelte.js), and the selected mod and the list's scroll are remembered until the game quits (memory.js).
  //
  // The memory (MCM memory, in place of MCM Recorder): the plugin remembers the options the player changes, in
  // named profiles, and restores them in a new game, a loaded save or when asked. Its strip stands at the top right, across from
  // the menu's name: the active profile, how much it holds, what the last restore did (its "failed" opens the mods
  // whose settings it could not put back, as F does), and Restore all (R, the pad's X), Profile (P, the pad's Y),
  // which opens a list of the profiles to switch to, make, delete or clear, and Clear all. A mod a restore could not
  // put back all of is marked in the list. How many of the selected mod's settings are remembered is along the foot
  // of the plate beside the list, with Restore this mod, Settings and Forget all: right (D, the d-pad) shows the
  // settings themselves in the plate, those not put back first and why, to forget one at a time (T, the pad's Y).
  // While a restore runs the strip shows how far it has come and no mod opens (the plugin opens none then).
  import { onMount, tick, untrack } from 'svelte';
  import { bridge, connectMenu, Filter, padLabel, keyLabel } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Title from '@lodestar/ui/Title.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Seal from './Seal.svelte';
  import Options from './Options.svelte';
  import Dialogs from './Dialogs.svelte';
  import { plain, letterOf, hex, keyOf } from './text.js';
  import { byPlace, standable, changeable, first, along, across, page as pageAlong } from './nav.js';

  let up = $state(false);
  let mods = $state.raw([]); // as the game sent them, in the order they registered
  let registering = $state(0); // how many have yet to register
  let at = $state(0); // the selected row of the list, of those shown
  let keys = $state({});
  let list = $state();
  let menu;

  // ---- The list ----

  // What a mod is called here: its name without any markup a mod put in it, or else its plugin's name.
  const nameOf = (mod) => plain(mod.name) || (mod.file ?? '').replace(/\.es[pml]$/i, '') || 'Unnamed mod';
  // The list's order: by name, with no heed to case or to what comes before the first letter ('[SE] Bags' is
  // with the B's). No Intl in the host: plain code points, which put accented letters after z.
  const sortKey = (mod) => nameOf(mod).toLowerCase().replace(/^[^a-z0-9à-öø-ÿ]+/, '');
  const pagesOf = (mod) => (mod.pages ?? []).map(plain).filter(Boolean);
  const pageCount = (mod) => {
    const n = pagesOf(mod).length;
    return n > 1 ? `${n} pages` : '';
  };

  // Gold (3), Silver (2), Bronze (1) stars pin mods to the top of the list in tier order, then alphabetically.
  const STAR_TIERS = [
    { tier: 3, key: 'gold', label: 'Gold' },
    { tier: 2, key: 'silver', label: 'Silver' },
    { tier: 1, key: 'bronze', label: 'Bronze' },
  ];
  const starOf = (mod) => (mod?.star >= 1 && mod?.star <= 3 ? mod.star : 0);
  const starName = (tier) => (tier === 3 ? 'Gold' : tier === 2 ? 'Silver' : tier === 1 ? 'Bronze' : '');
  const nextStar = (tier, dir = 1) => {
    const order = [0, 3, 2, 1];
    const i = order.indexOf(tier);
    return order[(i + (dir >= 0 ? 1 : order.length - 1)) % order.length];
  };

  const ordered = $derived(
    [...mods].sort((a, b) => {
      const sa = starOf(a);
      const sb = starOf(b);
      if (sa !== sb) return sb - sa;
      const ka = sortKey(a);
      const kb = sortKey(b);
      return ka < kb ? -1 : ka > kb ? 1 : a.id - b.id;
    }),
  );

  // Not while the keys are in a mod's remembered settings: Escape goes back to the list first.
  const filter = new Filter({ armed: () => up && view === 'list' && mods.length > 0 && !mine && listZone !== 'memory', onchange: refilter });
  const shown = $derived(filter.text.trim() ? ordered.filter((mod) => filter.test(nameOf(mod))) : ordered);
  const selected = $derived(shown[at]);

  // What a mod is, for finding its row again in a list sent since: its plugin and its name.
  const idOf = (mod) => `${mod.file ?? ''}|${mod.name ?? ''}`;

  // The selected mod stays selected while it is left in the list, and the first that is left when not.
  let kept = null;
  $effect(() => {
    kept = selected ? idOf(selected) : kept;
  });
  function refilter() {
    at = Math.max(0, shown.findIndex((mod) => idOf(mod) === kept));
  }

  // ---- The memory ----

  // The key that restores every remembered setting (the pad's X), and the one that opens the profiles (Y). F opens
  // the mods the last restore could not put back all of. In a mod's remembered settings: T or Delete forgets the
  // one chosen (the pad's Y), F forgets them all (X).
  const restoreKey = 'KeyR';
  const profileKey = 'KeyP';
  const failedKey = 'KeyF';
  const forgetKey = 'KeyT';
  const excludeKey = 'KeyX';
  const starKey = 'KeyQ';
  // The names the plugin takes for a profile: 1 to 40 characters, none of these.
  const NAME_MOST = 40;
  const unfit = /[<>:"/\\|?*]/g;

  let memory = $state.raw(null); // the plugin's, or null when it sends none
  let listZone = $state('mods'); // where the keys are in the list's view: 'mods', or 'memory', the selected mod's
  let settings = $state.raw(null); // the plugin's `remembered`: the settings of the mod it was asked for
  let settingRow = $state(0); // the setting chosen among them
  let settingsList = $state();
  let toFailed = false; // once the settings come, the first not put back is chosen
  let mine = $state(null); // a question of the page's own: the profiles, a new profile's name, forget or delete
  let choice = $state(0); // the row the keys are on in a list of choices
  let fresh = $state(false); // the restore has just ended: its result stands out for a moment
  let nudged = $state(0); // a mod was refused while restoring: the strip shakes and says why
  let freshTimer;

  const restoring = $derived(memory?.restoring ?? null);
  const countOf = (mod) => (mod && memory?.mods?.[mod.id]) || 0;
  const excludedOf = (mod) => (mod && memory?.excluded?.[mod.id]) || '';
  const selectedExcluded = $derived(excludedOf(selected));
  const remembered = $derived(countOf(selected));
  const heldMods = $derived(Object.keys(memory?.mods ?? {}).length);
  const restorableMods = $derived(mods.filter((m) => countOf(m) > 0 && !excludedOf(m)).length);
  const heldHere = $derived(Object.values(memory?.mods ?? {}).reduce((sum, n) => sum + n, 0));
  const plural = (n, one, many = `${one}s`) => `${n} ${n === 1 ? one : many}`;
  // How many of a mod's settings its last restore could not put back, or were unavailable; in the list's order.
  const failedOf = (mod) => (mod && memory?.failed?.[mod.id]) || 0;
  const unavailableOf = (mod) => (mod && memory?.unavailable?.[mod.id]) || 0;
  const failedMods = $derived(ordered.filter((mod) => failedOf(mod) > 0));
  const unavailableMods = $derived(ordered.filter((mod) => unavailableOf(mod) > 0));
  const issueMods = $derived(ordered.filter((mod) => failedOf(mod) > 0 || unavailableOf(mod) > 0));
  const totalFailed = $derived(Object.values(memory?.failed ?? {}).reduce((sum, n) => sum + n, 0));
  const totalUnavailable = $derived(Object.values(memory?.unavailable ?? {}).reduce((sum, n) => sum + n, 0));
  const statusOf = (setting) => setting?.status ?? (setting?.failed ? 'failed' : null);
  // The selected mod's settings, once the plugin has sent them.
  const shownSettings = $derived(settings && selected && settings.id === selected.id ? settings.settings : null);
  const settingKey = (setting) => `${plain(setting.page)}|${plain(setting.label)}|${plain(setting.section)}|${setting.state ?? ''}`;
  const duplicateKeys = $derived.by(() => {
    const counts = new Map();
    for (const s of shownSettings ?? []) {
      const k = settingKey(s);
      counts.set(k, (counts.get(k) ?? 0) + 1);
    }
    return counts;
  });

  // What the profile holds: "34 settings in 9 mods", and apart those of mods that have no menu in this game.
  const holds = $derived.by(() => {
    const settings = memory?.settings ?? 0;
    if (!settings) return 'Nothing remembered yet';
    if (!heldMods) return `${plural(settings, 'setting')} of mods not here`;
    const here = `${plural(heldHere, 'setting')} in ${plural(heldMods, 'mod')}`;
    return heldHere >= settings ? here : `${here}, ${settings - heldHere} of mods not here`;
  });
  const lastText = $derived.by(() => {
    const last = memory?.last;
    if (!last) return '';
    const hasIssues = !!(last.failed || last.unavailable);
    return `Last restore: ${last.restored} restored${hasIssues ? '' : ` in ${plural(last.mods, 'mod')}`}`;
  });

  // The keys go back to the list when the mod changes, or has nothing remembered left.
  $effect(() => {
    selected;
    untrack(() => (listZone = 'mods'));
  });
  $effect(() => {
    if (listZone === 'memory' && (!remembered || restoring)) listZone = 'mods';
  });

  function restoreAll() {
    if (!memory || restoring || !restorableMods) return;
    menu.send('memoryRestore');
  }

  function restoreMod(mod = selected) {
    if (!mod || restoring || !countOf(mod) || excludedOf(mod)) return;
    menu.send(`memoryRestore|${mod.id}`);
  }

  function retryFailed(mod = null) {
    if (!memory || restoring) return;
    if (mod) {
      if (excludedOf(mod) || !(failedOf(mod) + unavailableOf(mod))) return;
      menu.send(`memoryRetryFailed|${mod.id}`);
      return;
    }
    if (!issueMods.length) return;
    menu.send('memoryRetryFailed');
  }

  function askForgetUnavailable(mod = null) {
    if (!memory || restoring) return;
    const count = mod ? unavailableOf(mod) : totalUnavailable;
    if (!count) return;
    mine = {
      kind: 'message',
      own: 'forgetUnavailable',
      id: mod ? mod.id : undefined,
      text: mod
        ? `Remove the ${plural(count, 'unavailable setting')} ${memory.profile} remembers for ${nameOf(mod)}?`
        : `Remove all ${plural(count, 'unavailable setting')} across ${memory.profile}?`,
      accept: 'Clean unavailable',
      cancel: 'Keep',
    };
  }

  function askForgetFailed(mod = null) {
    if (!memory || restoring) return;
    const count = mod ? failedOf(mod) : totalFailed;
    if (!count) return;
    mine = {
      kind: 'message',
      own: 'forgetFailed',
      id: mod ? mod.id : undefined,
      text: mod
        ? `Forget the ${plural(count, 'failed setting')} ${memory.profile} remembers for ${nameOf(mod)}?`
        : `Forget all ${plural(count, 'failed setting')} across ${memory.profile}?`,
      accept: 'Forget failed',
      cancel: 'Keep',
    };
  }

  function toggleExclude(mod = selected) {
    if (!mod || !memory || restoring) return;
    menu.send(`${excludedOf(mod) ? 'memoryInclude' : 'memoryExclude'}|${mod.id}`);
  }

  function setStar(mod, tier) {
    if (!mod) return;
    const clamped = tier >= 1 && tier <= 3 ? tier : 0;
    if (starOf(mod) === clamped) return;
    kept = idOf(mod);
    menu.send(`star|${mod.id}|${clamped}`);
  }

  function cycleStar(mod = selected, dir = 1) {
    if (!mod) return;
    setStar(mod, nextStar(starOf(mod), dir));
  }

  const isStarGroupEnd = (index) => {
    const cur = shown[index];
    const next = shown[index + 1];
    return !!cur && !!next && starOf(cur) > 0 && starOf(next) === 0;
  };

  function askForget(mod = selected) {
    if (!mod || restoring || !countOf(mod)) return;
    const n = countOf(mod);
    mine = {
      kind: 'message',
      own: 'forget',
      id: mod.id,
      text: `Forget the ${plural(n, 'setting')} ${memory.profile} remembers for ${nameOf(mod)}? A restore will leave ${n === 1 ? 'it' : 'them'} as ${n === 1 ? 'it is' : 'they are'}.`,
      accept: 'Forget all',
      cancel: 'Keep',
    };
  }

  // Every setting the active profile remembers, of mods not here too: after asking.
  function askClear() {
    if (!memory?.settings || restoring) return;
    mine = {
      kind: 'message',
      own: 'clear',
      text: `Forget all ${plural(memory.settings, 'setting')} ${memory.profile} remembers, of every mod? The profile starts again from nothing. This cannot be undone.`,
      accept: 'Clear all',
      cancel: 'Keep',
    };
  }

  // The profiles to switch to, and a new one; a profile other than Default may be deleted from here, and the
  // active one cleared.
  function chooseProfile() {
    if (!memory || restoring) return;
    const profiles = memory.profiles?.length ? memory.profiles : [memory.profile];
    const clearable = (memory.settings ?? 0) > 0;
    mine = {
      kind: 'menu',
      own: 'profiles',
      kicker: 'Memory',
      title: 'Profile',
      options: [...profiles, 'New profile…', ...(clearable ? [`Clear ${memory.profile}…`] : [])],
      start: profiles.indexOf(memory.profile),
      default: -1,
      marks: { [profiles.length]: 'plus', ...(clearable ? { [profiles.length + 1]: 'close' } : {}) },
      deletable: profiles.map((name, i) => (name === 'Default' ? -1 : i)).filter((i) => i >= 0),
      profiles,
    };
  }

  // The mods whose settings the last restore could not all put back or found unavailable, with bulk actions.
  function chooseFailed() {
    if (!memory || restoring || !issueMods.length) return;
    const listed = [...failedMods, ...unavailableMods.filter((mod) => !failedOf(mod))];
    const options = listed.map((mod) => {
      const f = failedOf(mod);
      const u = unavailableOf(mod);
      const parts = [];
      if (f) parts.push(`${f} failed`);
      if (u) parts.push(`${u} unavailable`);
      return `${nameOf(mod)} — ${parts.join(', ')}`;
    });
    const marks = Object.fromEntries(listed.map((mod, i) => [i, failedOf(mod) > 0 ? 'warning' : 'info']));
    const actions = [];
    if (issueMods.length) {
      marks[options.length] = 'refresh';
      options.push('Retry failed');
      actions.push('retry');
    }
    if (totalUnavailable > 0) {
      marks[options.length] = 'minus';
      options.push('Clean unavailable…');
      actions.push('cleanUnavailable');
    }
    if (totalFailed > 0) {
      marks[options.length] = 'close';
      options.push('Forget failed…');
      actions.push('forgetFailed');
    }
    mine = {
      kind: 'menu',
      own: 'failed',
      kicker: 'Memory',
      title: 'Not restored',
      options,
      start: -1, // no row is the current one: each keeps its mark
      default: -1,
      marks,
      ids: listed.map((mod) => mod.id), // the page's own state holds copies of what it is given: ids, not mods
      actions,
    };
  }

  // The selected mod's remembered settings, in the plate beside the list: the plugin is asked for them.
  function toMemory({ failed = false } = {}) {
    if (!remembered || restoring) return;
    listZone = 'memory';
    toFailed = failed || failedOf(selected) > 0 || unavailableOf(selected) > 0;
    if (!shownSettings) settingRow = 0;
    else if (toFailed) firstFailed();
    menu.send(`memorySettings|${selected.id}`);
  }

  function firstFailed() {
    let idx = shownSettings?.findIndex((s) => statusOf(s) === 'failed') ?? -1;
    if (idx < 0) idx = shownSettings?.findIndex((s) => statusOf(s) === 'unavailable') ?? -1;
    if (idx >= 0) settingRow = idx;
    toFailed = false;
  }

  // A mod from the list of those not restored: chosen in the list (the filter cleared if it hides it), its
  // settings shown with the first not put back chosen.
  function goToFailed(mod) {
    if (!shown.includes(mod)) filter.clear();
    const index = (filter.text.trim() ? shown : ordered).findIndex((m) => m.id === mod.id);
    if (index < 0) return;
    at = index;
    tick().then(() => toMemory({ failed: true }));
  }

  function forgetSetting(row = settingRow) {
    if (!shownSettings?.[row] || restoring) return;
    menu.send(`memoryForgetSetting|${selected.id}|${row}`);
  }

  // What a remembered setting was set to, as its option shows it.
  function valueOf(setting) {
    switch (setting.type) {
      case 'toggle':
        return setting.number ? 'On' : 'Off';
      case 'slider':
        return String(Math.round(setting.number * 100) / 100);
      case 'color':
        return hex(setting.number).toUpperCase();
      case 'keymap':
        return keyOf(setting.key)?.label ?? 'No key';
      default:
        return plain(setting.text);
    }
  }
  function whereOf(setting, status = statusOf(setting)) {
    let where = plain(setting.page) || 'Opening page';
    const section = plain(setting.section);
    if (section) where += ` · ${section}`;
    else if (setting.state) where += ` · ${setting.state}`;
    if ((duplicateKeys.get(settingKey(setting)) ?? 0) > 1) where += ` #${(setting.nth ?? 0) + 1}`;
    if (status === 'unavailable') where += setting.failed ? ` · Unavailable: ${setting.failed}` : ' · Unavailable';
    else if (status === 'failed') where += setting.failed ? ` · Failed: ${setting.failed}` : ' · Failed';
    return where;
  }

  // The answers to the page's own questions.
  function answerMine(kind, value) {
    const asked = mine;
    mine = null;
    if (restoring) return;
    if (asked.own === 'profiles') {
      if (kind === 'menuDelete') {
        const name = asked.profiles[value];
        if (!name || name === 'Default') return;
        mine = { kind: 'message', own: 'delete', name, text: `Delete the profile ${name}? The settings it remembers are lost.`, accept: 'Delete', cancel: 'Keep' };
      } else if (value === asked.profiles.length) {
        mine = { kind: 'input', own: 'name', kicker: 'Memory', title: 'New profile', text: '', most: NAME_MOST };
      } else if (value === asked.profiles.length + 1) {
        askClear();
      } else if (asked.profiles[value] && asked.profiles[value] !== memory.profile) {
        menu.send(`memoryProfile|${asked.profiles[value]}`);
      }
    } else if (asked.own === 'name') {
      const name = String(value ?? '').replace(unfit, '').trim().slice(0, NAME_MOST).trim();
      if (name) menu.send(`memoryProfile|${name}`);
    } else if (asked.own === 'delete') {
      if (value) menu.send(`memoryDelete|${asked.name}`);
    } else if (asked.own === 'forget') {
      if (value) menu.send(`memoryForget|${asked.id}`);
    } else if (asked.own === 'forgetUnavailable') {
      if (value) menu.send(asked.id !== undefined ? `memoryForgetUnavailable|${asked.id}` : 'memoryForgetUnavailable');
    } else if (asked.own === 'forgetFailed') {
      if (value) menu.send(asked.id !== undefined ? `memoryForgetFailed|${asked.id}` : 'memoryForgetFailed');
    } else if (asked.own === 'clear') {
      if (value) menu.send('memoryClear');
    } else if (asked.own === 'failed') {
      if (value < asked.ids.length) {
        const mod = mods.find((m) => m.id === asked.ids[value]);
        if (mod) goToFailed(mod);
      } else {
        const act = asked.actions?.[value - asked.ids.length];
        if (act === 'retry') retryFailed();
        else if (act === 'cleanUnavailable') askForgetUnavailable();
        else if (act === 'forgetFailed') askForgetFailed();
      }
    }
  }

  // The memory as the plugin sent it. A restore that has just ended has its result stand out for a moment; one
  // that has begun closes any question of the page's own.
  function remembering(next) {
    const was = memory;
    memory = next ?? null;
    if (was?.restoring && !memory?.restoring && memory?.last) {
      fresh = true;
      nudged = 0;
      clearTimeout(freshTimer);
      freshTimer = setTimeout(() => (fresh = false), 6000);
    }
    if (memory?.restoring && !was?.restoring) {
      fresh = false;
      if (mine) mine = null;
    }
    // The settings shown may have changed with it: a restore marks those it could not put back.
    if (listZone === 'memory' && selected && countOf(selected) && !memory?.restoring) menu.send(`memorySettings|${selected.id}`);
  }

  // A mod's settings as the plugin sent them. The chosen one stays in the list (the next after one forgotten).
  function rememberedCame(next) {
    settings = next ?? null;
    const count = shownSettings?.length ?? 0;
    if (settingRow >= count) settingRow = Math.max(0, count - 1);
    if (toFailed && shownSettings) firstFailed();
  }

  // ---- A mod ----

  let view = $state('list'); // 'list' or 'mod'
  let config = $state(null); // { id, name, pages }: the mod open, once its OpenConfig has run
  let opening = $state(null); // the mod asked for, until then
  let shownPage = $state(null); // the page as the plugin sent it
  let zone = $state('options'); // where the keys are: 'pages' or 'options'
  let pageRow = $state(0); // the selected row of the pages
  let place = $state(-1); // the option the selection is on
  let info = $state(''); // its help line
  let dialog = $state(null); // the dialog an option opened
  let message = $state(null); // a question the mod asks
  let keying = $state(null); // a key map option waiting for a key
  // An option chosen that the mod is still working on: { index, answered, paged }. The mod's script may take a
  // while (Fertility Mode+ goes through every actor it tracks), and the toggle shows the new state only once the
  // mod has set it: until then the page takes no other change, as SkyUI's panel took none, so a second click cannot
  // undo the first.
  let working = $state(null);
  // Options chosen whose mod has not answered after a while (lateAfter): Fertility Mode+ turned on or off starts and
  // stops a quest, which the game does only once the menu is closed. The page is built again to show what the mod has
  // set so far, the rest of the page is free again, and these stay held, pulsing, until the mod answers.
  let lingering = $state([]);
  const lateAfter = 1500;
  let serial = 0; // each choice's own number: working holds a proxy of the object, not the object
  let pagesList = $state();
  let overview = $state(true); // the mod's opening page has something on it: false once it came empty
  let dialogs = $state();

  const places = $derived(byPlace(shownPage?.options));
  const option = $derived(places[place]);

  // The mod's pages as rows. Its opening page first, as Overview, when it has others; Settings when it has none.
  const pageRows = $derived(
    !config
      ? []
      : config.pages.length
        ? [...(overview ? [{ name: 'Overview', index: -1 }] : []), ...config.pages.map((name, index) => ({ name: plain(name), index }))]
        : [{ name: 'Settings', index: -1 }],
  );
  const shownRow = $derived(shownPage ? pageRows.findIndex((row) => row.index === shownPage.number - 1) : -1);

  function open(mod = selected) {
    if (!mod) return;
    // The plugin opens no mod while it restores: the strip says so.
    if (restoring) {
      nudged += 1;
      return;
    }
    enter(mod);
    menu.send(`open|${mod.id}`);
  }

  // The mod's view, for a mod being opened: by the player, or by the plugin for a mod that asked (NL_MCM, through
  // SkyUI's panel), which has its OpenConfig run already.
  function enter(mod) {
    view = 'mod';
    opening = mod;
    config = null;
    shownPage = null;
    place = -1;
    info = '';
    pageRow = 0;
    zone = 'options';
    overview = true;
    working = null;
    lingering = [];
  }

  function leave() {
    if (dialog || message || keying) return;
    view = 'list';
    config = null;
    opening = null;
    shownPage = null;
    working = null;
    lingering = [];
    menu.send('leave');
  }

  function toPage(row) {
    const target = pageRows[row];
    if (!target) return;
    pageRow = row;
    menu.send(`page|${target.index}`);
  }

  // The selection comes to an option: the mod is asked for its help line.
  function standOn(to) {
    if (to === place || !standable(places[to])) return;
    place = to;
    info = '';
    menu.send(`highlight|${to}`);
  }

  // Accept on an option: a toggle or a text is chosen; the others open their dialog, which the mod sets up.
  function activate(at = place) {
    const o = places[at];
    if (!changeable(o) || working || lingering.includes(at)) return;
    if (at !== place) standOn(at);
    if (o.type === 2 || o.type === 3) {
      const chosen = ++serial;
      working = { index: at, answered: false, paged: false, serial: chosen };
      menu.send(`select|${at}`);
      setTimeout(() => late(chosen), lateAfter);
    }
    else if (o.type === 4) menu.send(`slider|${at}`);
    else if (o.type === 5) menu.send(`menu|${at}`);
    else if (o.type === 6) menu.send(`color|${at}`);
    else if (o.type === 8) menu.send(`input|${at}`);
    else if (o.type === 7) keying = { index: at, text: o.text, unmap: !!(o.flags & 4) };
  }

  // The mod has not answered an option chosen: unless it is asking the player something, the page is built again to
  // show what it has set so far, and the option lingers while the rest of the page is free.
  function late(chosen) {
    if (working?.serial !== chosen || view !== 'mod' || !shownPage) return;
    if (message || dialog) {
      setTimeout(() => late(chosen), lateAfter);
      return;
    }
    lingering = [...lingering, working.index];
    working = null;
    menu.send(`page|${shownPage.number - 1}`);
  }

  function toDefault() {
    if (changeable(option) && !working && !lingering.includes(place)) menu.send(`default|${place}`);
  }

  // A page has come. The keys go into its options, on the first, unless it was built again in place; to the pages
  // when it has none. An opening page that came empty (most of MCM Helper's mods have one) is passed over: the
  // mod's first page is opened in its place, and Overview leaves the list of pages.
  function arrived(pageJson) {
    // The page the mod asked for as it worked: done once the mod has also said it is.
    if (working) working = working.answered ? null : { ...working, paged: true };
    const same = shownPage && shownPage.number === pageJson.number;
    const p = byPlace(pageJson.options);
    const start = first(p);
    if (pageJson.number === 0 && !pageJson.content && start < 0 && config?.pages.length) {
      overview = false;
      shownPage = pageJson;
      menu.send('page|0');
      return;
    }
    shownPage = pageJson;
    const row = pageRows.findIndex((r) => r.index === pageJson.number - 1);
    if (row >= 0) pageRow = row;
    if (same && standable(p[place])) return;
    place = -1;
    info = '';
    if (start >= 0) {
      zone = 'options';
      standOn(start);
    } else zone = 'pages';
  }

  // ---- The plugin ----

  function onShow(state, bound) {
    keys = bound;
    mods = state.mods ?? [];
    registering = state.registering ?? 0;
    memory = state.memory ?? null;
    settings = null;
    fresh = false;
    nudged = 0;
    mine = null;
    listZone = 'mods';
    view = 'list';
    config = null;
    dialog = null;
    message = null;
    keying = null;
    working = null;
    lingering = [];
    up = true;
    // Escape and the pad's B step back: from a dialog, from a mod to the list, from the list to the Journal.
    menu.holdEscape(true);
    // A mod asked to be opened as the menu came up.
    if (state.shown !== undefined) {
      const target = mods.find((m) => m.id === state.shown);
      if (target) open(target);
    }
  }

  function onHide() {
    up = false;
    dialog = null;
    message = null;
    keying = null;
    mine = null;
    working = null;
    lingering = [];
  }

  function onUpdate(message_) {
    if (message_.mods) {
      mods = message_.mods;
      registering = message_.registering ?? 0;
      refilter();
    }
    if (message_.memory !== undefined) remembering(message_.memory);
    if (message_.remembered !== undefined) rememberedCame(message_.remembered);
    // The plugin opened a mod (its config and page follow), or went back to the list.
    if (message_.opened !== undefined) {
      const mod = mods.find((m) => m.id === message_.opened);
      if (mod) enter(mod);
    }
    if (message_.list && view === 'mod') {
      view = 'list';
      config = null;
      opening = null;
      shownPage = null;
      dialog = null;
      message = null;
      keying = null;
      working = null;
      lingering = [];
    }
    if (view !== 'mod') return;
    if (message_.config) {
      config = message_.config;
      opening = null;
    }
    if (message_.page) arrived(message_.page);
    // The mod is done with the option chosen; a page it asked for is still to come when rebuild is set and that page
    // has not come yet.
    if (message_.selected && working?.index === message_.selected.index) {
      working = message_.selected.rebuild && !working.paged ? { ...working, answered: true } : null;
    } else if (message_.selected) {
      // A lingering option's mod answered at last; a page it asked for comes as any page does.
      lingering = lingering.filter((i) => i !== message_.selected.index);
    }
    if (message_.options && shownPage) {
      const options = [...shownPage.options];
      for (const changed of message_.options) {
        const i = options.findIndex((o) => o.index === changed.index);
        if (i >= 0) options[i] = changed;
      }
      shownPage = { ...shownPage, options };
    }
    if (message_.title !== undefined && shownPage) shownPage = { ...shownPage, title: message_.title };
    if (message_.info && message_.info.index === place) info = message_.info.text ?? '';
    if (message_.dialog) dialog = message_.dialog;
    if (message_.message) message = message_.message;
  }

  // The dialogs' answers.
  function onDialogAccept(kind, value) {
    if (mine) return answerMine(kind, value);
    if (kind === 'message') {
      message = null;
      menu.send(`message|${value ? 1 : 0}`);
      return;
    }
    if (kind === 'keymap') {
      const targetIndex = keying?.index ?? place;
      keying = null;
      menu.send(`keymap|${targetIndex}|${value || 'none'}`);
      return;
    }
    dialog = null;
    if (kind === 'slider') menu.send(`sliderAccept|${value}`);
    else if (kind === 'menu') menu.send(`menuAccept|${value}`);
    else if (kind === 'color') menu.send(`colorAccept|${value}`);
    else if (kind === 'input') menu.send(`inputAccept|${value}`);
  }

  function onDialogCancel(kind) {
    if (mine) mine = null;
    else if (kind === 'keymap') keying = null;
    else dialog = null;
  }

  function back() {
    up = false;
    menu.send('back');
  }

  // How many options a window of the page holds: a page up or down moves the selection that far.
  const windowRows = () => Math.max(1, Math.floor((window.innerHeight * 0.62) / ((54 * window.innerHeight) / 1080)) - 1);

  function onAction(action, event) {
    if (!up) return;
    if (dialogs?.action(action, event)) return;
    if (view === 'list') {
      // The selected mod's remembered settings: up and down through them, accept restores the mod, the pad's Y
      // forgets the setting chosen and X all of them; left goes back to the list.
      if (listZone === 'memory') {
        if (settingsList?.act(action, event)) return;
        if (event.repeat) return;
        if (action === 'accept') restoreMod();
        else if (action === 'tertiary') forgetSetting();
        else if (action === 'secondary') askForget();
        else if (action === 'left' || action === 'cancel' || action === 'back') listZone = 'mods';
        return;
      }
      if (list?.act(action, event)) return;
      if (event.repeat) return;
      if (action === 'accept') open();
      else if (action === 'right') toMemory();
      else if (action === 'nextTab') cycleStar(selected, 1);
      else if (action === 'previousTab') cycleStar(selected, -1);
      else if (action === 'secondary') restoreAll();
      else if (action === 'tertiary') chooseProfile();
      else if (action === 'cancel' || action === 'back') back();
      return;
    }
    // A mod.
    if ((action === 'cancel' || action === 'back') && !event.repeat) return leave();
    if (action === 'previousTab' || action === 'nextTab') {
      if (!event.repeat && pageRows.length > 1) toPage((pageRow + (action === 'nextTab' ? 1 : pageRows.length - 1)) % pageRows.length);
      return;
    }
    if (zone === 'pages') {
      if (pagesList?.act(action, event)) return;
      if (action === 'right' && first(places) >= 0) {
        zone = 'options';
        if (!standable(option)) standOn(first(places));
      } else if (action === 'accept' && !event.repeat) toPage(pageRow);
      return;
    }
    if (action === 'up' || action === 'down') standOn(along(places, place, action === 'up' ? -1 : 1));
    else if (action === 'pageUp' || action === 'pageDown') standOn(pageAlong(places, place, action === 'pageUp' ? -1 : 1, windowRows()));
    else if (action === 'left') {
      const to = place % 2 === 1 ? across(places, place, 0) : -1;
      if (to >= 0) standOn(to);
      else zone = 'pages';
    } else if (action === 'right' && place % 2 === 0) {
      const to = across(places, place, 1);
      if (to >= 0) standOn(to);
    } else if (event.repeat) return;
    else if (action === 'accept') activate();
    else if (action === 'tertiary') toDefault();
  }

  // The keys that are no menu action: PageUp, PageDown, Home and End in the list; T for an option's default and the
  // digits for a mod's pages; and, while a key map option waits, the key pressed.
  function onKey(event) {
    if (!up) return;
    if (dialogs?.key(event)) return;
    if (mine) return;
    if (view === 'list') {
      if (filter.typing) return;
      const plainKey = !event.ctrlKey && !event.altKey && !event.metaKey;
      const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
      if (listZone === 'memory') {
        if ((event.code === forgetKey || event.code === 'Delete' || event.code === failedKey) && plainKey) {
          event.preventDefault();
          if (event.repeat) return;
          if (event.code === failedKey) askForget();
          else forgetSetting();
        } else if (move && settingsList?.act(move, event)) event.preventDefault();
        return;
      }
      if ((event.code === restoreKey || event.code === profileKey || event.code === failedKey || event.code === excludeKey || event.code === starKey) && plainKey) {
        event.preventDefault();
        if (event.repeat) return;
        if (event.code === restoreKey) restoreAll();
        else if (event.code === profileKey) chooseProfile();
        else if (event.code === excludeKey) toggleExclude();
        else if (event.code === starKey) cycleStar();
        else chooseFailed();
        return;
      }
      if (move && list?.act(move, event)) event.preventDefault();
      return;
    }
    if (event.repeat || dialog || message || keying) return;
    if (event.code === 'KeyT' && zone === 'options') toDefault();
    else if (event.code === 'PageUp' || event.code === 'PageDown') onAction(event.code === 'PageUp' ? 'pageUp' : 'pageDown', event);
    else {
      const digit = /^Digit([1-9])$/.exec(event.code);
      const row = digit ? Number(digit[1]) - (pageRows[0]?.index === -1 && pageRows.length > 1 ? 0 : 1) : -1;
      if (digit && pageRows[row]) toPage(row);
    }
  }

  // ---- The bar at the foot ----

  const verbs = { 2: 'Choose', 3: 'Switch', 4: 'Adjust', 5: 'Choose', 6: 'Choose color', 7: 'Set key', 8: 'Edit' };
  const hints = $derived.by(() => {
    if (mine || dialog || message || keying) {
      const kind = mine ? mine.kind : message ? 'message' : keying ? 'keymap' : dialog.kind;
      const standing = mine ?? dialog;
      if (kind === 'keymap') return [{ keys: ['Esc'], pad: [padLabel('cancel')], label: 'Leave as it is' }];
      if (kind === 'message') return [{ action: 'accept', label: 'Choose' }, { keys: ['A', 'D'], pad: ['dpad'], label: 'Answer' }];
      return [
        { action: 'accept', label: 'Accept' },
        kind === 'slider' && { keys: ['A', 'D'], pad: ['dpad'], label: 'Adjust' },
        kind === 'menu' && standing.deletable?.includes(choice) && { keys: ['T'], pad: [padLabel('tertiary')], label: 'Delete' },
        kind !== 'input' && standing.default !== undefined && standing.default !== -1 && { keys: ['T'], pad: [padLabel('tertiary')], label: 'Default' },
        { action: 'cancel', label: 'Cancel' },
      ].filter(Boolean);
    }
    if (view === 'list') {
      if (filter.typing) return filter.hints();
      if (listZone === 'memory') {
        return [
          !selectedExcluded && { action: 'accept', label: 'Restore this mod', onpick: () => restoreMod() },
          shownSettings?.length > 0 && { action: 'tertiary', keys: [keyLabel(forgetKey)], label: 'Forget setting', onpick: () => forgetSetting() },
          { action: 'secondary', keys: [keyLabel(failedKey)], label: 'Forget all', onpick: () => askForget() },
          { action: 'cancel', label: 'Mods', onpick: () => (listZone = 'mods') },
        ].filter(Boolean);
      }
      const selStar = starOf(selected);
      return [
        selected && !restoring && { action: 'accept', label: 'Open', onpick: () => open() },
        selected && { action: 'nextTab', keys: [keyLabel(starKey)], label: selStar ? `Star: ${starName(selStar)}` : 'Star', onpick: () => cycleStar() },
        remembered > 0 && !restoring && { action: 'right', label: 'Settings', onpick: () => toMemory() },
        memory && selected && !restoring && { keys: [keyLabel(excludeKey)], label: selectedExcluded ? 'Include in memory' : 'Exclude from memory', onpick: () => toggleExclude() },
        memory && restorableMods > 0 && !restoring && { action: 'secondary', keys: [keyLabel(restoreKey)], label: 'Restore all', onpick: restoreAll },
        memory && !restoring && { action: 'tertiary', keys: [keyLabel(profileKey)], label: 'Profile', onpick: chooseProfile },
        issueMods.length > 0 && !restoring && { keys: [keyLabel(failedKey)], label: 'Not restored', onpick: chooseFailed },
        filter.active && filter.clearHint(),
        { action: 'cancel', label: 'Back', onpick: back },
      ].filter(Boolean);
    }
    const pageHint = pageRows.length > 1 && { keys: ['1-9'], pad: ['LB', 'RB'], label: 'Pages' };
    if (zone === 'pages') {
      return [{ action: 'accept', label: 'Open page', onpick: () => toPage(pageRow) }, pageHint, { action: 'cancel', label: 'Mods', onpick: leave }].filter(Boolean);
    }
    return [
      changeable(option) && { action: 'accept', label: verbs[option.type] ?? 'Choose', onpick: () => activate() },
      changeable(option) && { keys: ['T'], pad: [padLabel('tertiary')], label: 'Default', onpick: toDefault },
      pageHint,
      { action: 'cancel', label: 'Mods', onpick: leave },
    ].filter(Boolean);
  });

  onMount(() => {
    // Ahead of connectMenu's pad handler: a pad button awaited by a key map option is the option's,
    // whatever action it is bound to.
    const unpad = bridge.onPad((input) => !!dialogs?.pad(input));
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    const onMouse = (event) => dialogs?.mouse(event);
    // Ahead of the menu's own: a key awaited by a key map option is the option's, whatever it is bound to.
    window.addEventListener('keydown', onKey, true);
    // A key map option takes a mouse button, the wheel or a pad button too.
    window.addEventListener('mousedown', onMouse, true);
    window.addEventListener('wheel', onMouse, { capture: true, passive: false });
    return () => {
      unpad?.();
      window.removeEventListener('keydown', onKey, true);
      window.removeEventListener('mousedown', onMouse, true);
      window.removeEventListener('wheel', onMouse, { capture: true });
    };
  });
</script>

<!-- The count of settings the last restore could not put back or found unavailable: opens the mods they are of. -->
{#snippet failedLink(text)}
  {#if failedMods.length}<button type="button" class="failedlink" onclick={chooseFailed}><Icon name="warning" size={14} /><span class="linktext">{text}</span></button>{:else}<span class="failedtext"><Icon name="warning" size={14} /><span class="linktext">{text}</span></span>{/if}
{/snippet}

{#snippet unavailableLink(text)}
  {#if unavailableMods.length}<button type="button" class="unavailablelink" onclick={chooseFailed}><Icon name="info" size={14} /><span class="linktext">{text}</span></button>{:else}<span class="unavailabletext"><Icon name="info" size={14} /><span class="linktext">{text}</span></span>{/if}
{/snippet}

<div class="mcm" class:up>
  <Screen ambient>
    <div class="menu">
      <div class="top">
        <Title name="Mod Configuration" art="mods" />
        {#if memory && view === 'list'}
          {#key nudged}
            <div class="strip" class:busy={restoring} class:fresh={fresh && !restoring} class:nudged={nudged > 0 && restoring} role="status" aria-label="Memory">
              {#if restoring}
                <span class="spin"><Spinner size={44} /></span>
                <div class="words">
                  {#if nudged}
                    <div class="head why">Mods open again once the restore is done.</div>
                  {:else}
                    <div class="head"><span class="caps">Memory</span><span class="profile">{memory.profile}</span></div>
                  {/if}
                  <div class="progress">Restoring settings: {restoring.done} of {restoring.total}{restoring.mod ? ` — ${plain(restoring.mod)}` : ''}</div>
                  <div class="bar"><Meter value={restoring.done} max={restoring.total || 1} tone="ice" slim /></div>
                </div>
              {:else}
                <span class="glyph"><Icon name="save" size={26} /></span>
                <div class="words">
                  <div class="head">
                    <span class="caps">Memory</span><span class="profile">{memory.profile}</span>
                    {#if lastText && !fresh}
                      <span class="last">{lastText}{#if memory.last.unavailable}{' · '}{@render unavailableLink(`${memory.last.unavailable} unavailable`)}{/if}{#if memory.last.failed}{' · '}{@render failedLink(`${memory.last.failed} failed`)}{/if}</span>
                    {/if}
                  </div>
                  {#if fresh && memory.last}
                    <div class="result">
                      Restored {plural(memory.last.restored, 'setting')} in {plural(memory.last.mods, 'mod')}{#if memory.last.unavailable}<span class="unavailable">{' · '}{@render unavailableLink(`${memory.last.unavailable} unavailable`)}</span>{/if}{#if memory.last.failed}<span class="failed">{' · '}{@render failedLink(`${memory.last.failed} could not be restored`)}</span>{/if}
                    </div>
                  {:else}
                    <div class="holds">{holds}</div>
                  {/if}
                </div>
                <div class="acts">
                  {#if restorableMods}<Button label="Restore all" icon="load" kind="ghost" onpick={restoreAll} />{/if}
                  {#if issueMods.length}<Button label="Retry failed" icon="refresh" kind="ghost" onpick={() => retryFailed()} />{/if}
                  <Button label="Profile" icon="person" kind="ghost" onpick={chooseProfile} />
                  {#if memory.settings}<Button label="Clear all" icon="close" kind="ghost" onpick={askClear} />{/if}
                </div>
              {/if}
            </div>
          {/key}
        {/if}
      </div>

      <div class="sheet">
        {#if view === 'mod'}
          {@const mod = config ?? opening}
          {@const name = config ? plain(config.name) : nameOf(opening)}
          <div class="mods">
            <Panel kicker={opening?.file ?? mods.find((m) => m.id === config?.id)?.file ?? ''} title={name} flush>
              {#snippet aside()}<Seal text={letterOf(name)} size={46} lit />{/snippet}
              {#if config}
                <List
                  items={pageRows}
                  bind:selected={pageRow}
                  bind:this={pagesList}
                  key={(row) => row.index}
                  label="Pages"
                  rowHeight={60}
                  quiet={zone !== 'pages'}
                  onpick={(row, i) => {
                    zone = 'pages';
                    toPage(i);
                  }}
                >
                  {#snippet row(r, here)}
                    <Row label={r.name} selected={here.selected} value={here.index === shownRow ? 'Shown' : ''}>
                      {#snippet lead()}<Seal text={String(r.index + 1)} icon={r.index < 0 ? 'markerDone' : ''} size={36} lit={here.selected && zone === 'pages'} />{/snippet}
                    </Row>
                  {/snippet}
                </List>
              {/if}
            </Panel>
          </div>

          <div class="detail">
            <Panel kicker={shownPage && plain(shownPage.title) !== name ? name : ''} title={shownPage ? plain(shownPage.title) || name : name}>
              {#if !shownPage}
                <div class="waiting"><Spinner label="Opening {name}" /></div>
              {:else if !shownPage.content && !shownPage.options.some((o) => o.type > 0)}
                <div class="waiting"><Empty icon="info" title="Nothing on this page." note="The mod put no settings here: choose another of its pages." /></div>
              {:else}
                <Options
                  page={shownPage}
                  {places}
                  selected={place}
                  busy={working ? [working.index, ...lingering] : lingering}
                  active={zone === 'options' && !dialog && !message && !keying}
                  modName={name}
                  onhover={(to) => {
                    zone = 'options';
                    standOn(to);
                  }}
                  onpick={(to) => {
                    zone = 'options';
                    activate(to);
                  }}
                />
                {#if shownPage.options.some((o) => o.type > 0)}
                  <div class="info">
                    {#if lingering.includes(place)}<span class="glyph"><Icon name="info" size={18} /></span><span class="line">{name} is still working on this: some mods finish a change only once the menu is closed.</span>
                    {:else if info}<span class="glyph"><Icon name="info" size={18} /></span><span class="line">{plain(info)}</span>{/if}
                  </div>
                {/if}
              {/if}
            </Panel>
          </div>
        {:else if mods.length}
          <div class="mods">
            <Panel art="mods" kicker="{mods.length} {mods.length === 1 ? 'mod' : 'mods'}" title="Mods" flush>
              {#snippet aside()}{#if registering}<Tag label="{registering} still loading" icon="time" tone="ice" />{/if}{/snippet}
              <FilterField {filter} count={shown.length} total={mods.length} />
              <List
                items={shown}
                bind:selected={at}
                bind:this={list}
                key={(mod) => mod.id}
                same={idOf}
                place="mcm/mods"
                label="Mods"
                rowHeight={60}
                onpick={(mod) => open(mod)}
                onaltpick={(mod) => cycleStar(mod)}
              >
                {#snippet row(mod, here)}
                  {@const tier = starOf(mod)}
                  {@const modFailed = failedOf(mod)}
                  {@const modUnavail = unavailableOf(mod)}
                  <div class="mod-row" class:star-end={isStarGroupEnd(here.index)}>
                    <Row label={nameOf(mod)} find={filter.text} sub={mod.file ?? ''} value={pageCount(mod)} selected={here.selected} mark={modFailed ? 'warning' : modUnavail ? 'info' : excludedOf(mod) ? 'minus' : countOf(mod) ? 'save' : ''} tone={modFailed ? 'loss' : modUnavail ? 'warm' : ''}>
                      {#snippet lead()}<Seal text={letterOf(nameOf(mod))} size={40} lit={here.selected} />{/snippet}
                      {#snippet trail()}
                        <button
                          type="button"
                          class="row-star tier-{tier}"
                          class:lit={here.selected}
                          aria-label={tier ? `${starName(tier)} star for ${nameOf(mod)}` : `Star ${nameOf(mod)}`}
                          title={tier ? `${starName(tier)} star (click to cycle)` : 'Star mod (Gold / Silver / Bronze)'}
                          onclick={(e) => {
                            e.stopPropagation();
                            cycleStar(mod);
                          }}
                        >
                          <Icon name={tier ? 'starFilled' : 'favorite'} size={18} />
                        </button>
                      {/snippet}
                    </Row>
                  </div>
                {/snippet}
                {#snippet empty()}
                  <Empty icon="search" title="No mod is called that." note="Esc clears the filter." />
                {/snippet}
              </List>
            </Panel>
          </div>

          <div class="detail">
            {#if selected}
              {@const pages = pagesOf(selected)}
              <Panel kicker={selected.file ?? ''} title={nameOf(selected)}>
                {#snippet aside()}
                  {#if memory && !restoring}
                    <div class="excl-aside">
                      {#if selectedExcluded}
                        <Tag label={selectedExcluded === 'default' ? 'Excluded (default)' : 'Excluded'} icon="minus" tone="warm" />
                        <Button label="Include in memory" icon="plus" kind="ghost" onpick={() => toggleExclude()} />
                      {:else}
                        <Button label="Exclude from memory" icon="minus" kind="ghost" onpick={() => toggleExclude()} />
                      {/if}
                    </div>
                  {/if}
                {/snippet}
                {#if listZone === 'memory'}
                  <div class="settings">
                    {#if shownSettings}
                      <List
                        items={shownSettings}
                        bind:selected={settingRow}
                        bind:this={settingsList}
                        label="Remembered settings"
                        rowHeight={60}
                        onpick={(_, i) => (settingRow = i)}
                      >
                        {#snippet row(setting, here)}
                          {@const status = statusOf(setting)}
                          <Row label={plain(setting.label) || 'Unnamed option'} sub={whereOf(setting, status)} value={valueOf(setting)} selected={here.selected} mark={status === 'failed' ? 'warning' : status === 'unavailable' ? 'info' : status === 'restored' ? 'check' : ''} tone={status === 'failed' ? 'loss' : status === 'unavailable' ? 'warm' : ''} dim={status === 'unavailable'}>
                            {#snippet trail()}{#if setting.type === 'color'}<span class="swatch" style="background: {hex(setting.number)}"></span>{/if}{/snippet}
                          </Row>
                        {/snippet}
                        {#snippet empty()}
                          <Empty icon="save" title="Nothing remembered." note="{memory.profile} holds none of this mod's settings now." />
                        {/snippet}
                      </List>
                    {:else}
                      <div class="waiting"><Spinner label="Reading the remembered settings" /></div>
                    {/if}
                  </div>
                {:else}
                <div class="about">
                  <div class="crest"><Seal text={letterOf(nameOf(selected))} size={132} lit glow /></div>
                  <div class="star-bar" role="group" aria-label="Star tier">
                    {#each STAR_TIERS as t}
                      {@const active = starOf(selected) === t.tier}
                      <button
                        type="button"
                        class="star-pill tier-{t.tier}"
                        class:active
                        aria-pressed={active}
                        onclick={() => setStar(selected, active ? 0 : t.tier)}
                      >
                        <span class="star-ic"><Icon name={active ? 'starFilled' : 'favorite'} size={15} /></span>
                        <span>{t.label}</span>
                      </button>
                    {/each}
                  </div>
                  <Rule mark />
                  <div class="cap">{pages.length > 1 ? `${pages.length} pages` : 'One page'}</div>
                  {#if pages.length > 1}
                    <ol class="pages">
                      {#each pages as page, i}
                        <li><span class="numeral">{i + 1}</span><span class="page">{page}</span></li>
                      {/each}
                    </ol>
                  {:else}
                    <p class="single">Every setting of this mod is on a single page.</p>
                  {/if}
                </div>
                {/if}
                {#if remembered}
                  {@const selFailed = failedOf(selected)}
                  {@const selUnavail = unavailableOf(selected)}
                  {@const selIssues = selFailed + selUnavail}
                  <div class="kept" class:here={listZone === 'memory'} class:excluded={!!selectedExcluded}>
                    <div class="kept-info">
                      <span class="glyph"><Icon name={selectedExcluded ? 'minus' : 'save'} size={20} /></span>
                      <span class="count">
                        {#if selectedExcluded}
                          <b>Excluded from memory</b> · {plural(remembered, 'setting')} held in {memory.profile}
                        {:else}
                          <b>{plural(remembered, 'setting')}</b> remembered in {memory.profile}{#if selFailed}<span class="failed">{` · ${selFailed} failed`}</span>{/if}{#if selUnavail}<span class="unavailable">{` · ${selUnavail} unavailable`}</span>{/if}
                        {/if}
                      </span>
                    </div>
                    {#if !restoring}
                      <span class="acts">
                        {#if !selectedExcluded}<Button label="Restore this mod" icon="load" kind="ghost" onpick={() => restoreMod()} />{/if}
                        {#if !selectedExcluded && selIssues > 0}<Button label="Retry failed" icon="refresh" kind="ghost" onpick={() => retryFailed(selected)} />{/if}
                        {#if listZone === 'memory'}
                          {#if selUnavail > 0}<Button label="Clean unavailable" icon="minus" kind="ghost" onpick={() => askForgetUnavailable(selected)} />{/if}
                          {#if selFailed > 0}<Button label="Forget failed" icon="close" kind="ghost" onpick={() => askForgetFailed(selected)} />{/if}
                          <Button label="Forget setting" icon="minus" kind="ghost" disabled={!shownSettings?.length} onpick={() => forgetSetting()} />
                        {:else}
                          <Button label="Settings" icon="eye" kind="ghost" onpick={() => toMemory()} />
                        {/if}
                        <Button label="Forget all" icon="close" kind="ghost" onpick={() => askForget()} />
                      </span>
                    {/if}
                  </div>
                {/if}
              </Panel>
            {:else}
              <Panel />
            {/if}
          </div>
        {:else}
          <div class="none">
            <Panel>
              {#if registering}
                <Empty art="mods" title="Your mods are still loading." note="{registering} {registering === 1 ? 'mod has' : 'mods have'} yet to set up its menu. They appear here as they do." />
              {:else}
                <Empty art="mods" title="No mod has settings here." note="A mod with a Mod Configuration menu lists itself here once the game has loaded it." />
              {/if}
            </Panel>
          </div>
        {/if}
      </div>

      <!-- Under the hints, which say what the keys do in it. -->
      <Dialogs
        bind:this={dialogs}
        bind:choice
        dialog={mine ? (mine.kind === 'message' ? null : mine) : dialog}
        option={!mine && dialog ? places[dialog.index] : null}
        keying={mine ? null : keying}
        message={mine ? (mine.kind === 'message' ? mine : null) : message}
        onaccept={onDialogAccept}
        oncancel={onDialogCancel}
      />
      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  </Screen>
</div>

<style>
  /* The page is always there; it is drawn while the menu is up. */
  .mcm {
    display: none;
  }

  .mcm.up {
    display: block;
  }

  /* The menu's name, the two plates, and the bar of hints at the foot: placed as the Journal's are. */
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

  /* The memory's strip, across from the menu's name: a plate of its own, low, with its rule along the foot. */
  .strip {
    display: flex;
    align-items: center;
    flex: none;
    min-width: calc(var(--u) * 640);
    max-width: calc(var(--u) * 1240);
    height: calc(var(--u) * 80);
    box-sizing: border-box;
    margin-left: auto;
    padding: calc(var(--u) * 10) calc(var(--u) * 14) calc(var(--u) * 10) calc(var(--u) * 18);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.12);
    border-radius: calc(var(--u) * 4);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), 0.55) 30%, rgba(var(--ls-ice-rgb), 0.55) 70%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      rgba(8, 10, 13, 0.72);
    transition:
      border-color var(--ls-t3) ease,
      box-shadow var(--ls-t3) ease;
  }

  .strip.busy,
  .strip.fresh {
    border-color: rgba(var(--ls-ice-rgb), 0.45);
    box-shadow: 0 0 calc(var(--u) * 22) rgba(var(--ls-ice-rgb), 0.18);
  }

  /* A mod was refused while the restore runs: the strip shakes once. */
  .strip.nudged {
    animation: nudge 360ms var(--ls-ease-out) both;
  }

  @keyframes nudge {
    0%,
    100% {
      transform: translateX(0);
    }
    25% {
      transform: translateX(calc(var(--u) * -8));
    }
    60% {
      transform: translateX(calc(var(--u) * 6));
    }
  }

  .strip .glyph {
    margin: 0 calc(var(--u) * 14) 0 0;
  }

  .spin {
    display: flex;
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  /* Its words take the room they need, up to the strip's widest: the last restore gives way first. */
  .words {
    display: flex;
    flex-direction: column;
    flex: 1 1 auto;
    min-width: 0;
  }

  .head {
    display: flex;
    align-items: baseline;
    white-space: nowrap;
  }

  .caps {
    margin-right: calc(var(--u) * 10);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .profile {
    flex: 0 1 auto;
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .holds,
  .result,
  .progress {
    overflow: hidden;
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-small);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink-2);
  }

  .last {
    flex: 0 100 auto;
    overflow: hidden;
    margin-left: calc(var(--u) * 14);
    padding-left: calc(var(--u) * 14);
    font-size: var(--ls-text-caption);
    text-overflow: ellipsis;
    color: var(--ls-mute);
    background: linear-gradient(rgba(var(--ls-ink-rgb), 0.22), rgba(var(--ls-ink-rgb), 0.22)) left center / 1px calc(var(--u) * 14) no-repeat;
  }

  .result,
  .progress {
    color: var(--ls-ice);
  }

  .failed {
    color: var(--ls-loss);
  }

  .unavailable {
    color: var(--ls-warm);
  }

  /* What the last restore could not put back, or found unavailable: links to the mods they are of. */
  .failedlink,
  .failedtext,
  .unavailablelink,
  .unavailabletext {
    display: inline-flex;
    align-items: center;
    vertical-align: baseline;
  }

  .failedlink,
  .failedtext {
    color: var(--ls-loss);
  }

  .unavailablelink,
  .unavailabletext {
    color: var(--ls-warm);
  }

  .linktext {
    margin-left: calc(var(--u) * 5);
  }

  .failedlink,
  .unavailablelink {
    padding: 0;
    border: 0;
    font: inherit;
    background: none;
    cursor: pointer;
  }

  .failedlink {
    border-bottom: 1px solid rgba(var(--ls-loss-rgb), 0.45);
  }

  .unavailablelink {
    border-bottom: 1px solid rgba(var(--ls-warm-rgb), 0.45);
  }

  .failedlink:hover {
    border-bottom-color: var(--ls-loss);
    color: var(--ls-ink);
  }

  .unavailablelink:hover {
    border-bottom-color: var(--ls-warm);
    color: var(--ls-ink);
  }

  /* The selected mod's remembered settings, in the plate in place of its pages. */
  .settings {
    display: flex;
    flex: 1;
    flex-direction: column;
    width: 100%;
    min-height: 0;
  }

  .swatch {
    display: inline-block;
    width: calc(var(--u) * 18);
    height: calc(var(--u) * 18);
    margin-left: calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.35);
    border-radius: calc(var(--u) * 3);
    vertical-align: middle;
  }

  .head.why {
    overflow: hidden;
    font-size: var(--ls-text-small);
    line-height: calc(var(--u) * 30);
    text-overflow: ellipsis;
    color: var(--ls-warm);
  }

  .bar {
    margin-top: calc(var(--u) * 6);
  }

  .strip .acts {
    display: flex;
    flex: none;
    margin-left: calc(var(--u) * 16);
  }

  .acts :global(.button) {
    min-width: 0;
    margin-left: calc(var(--u) * 8);
    padding: 0 calc(var(--u) * 16);
  }

  .sheet {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
    margin: calc(var(--u) * 30) 0 calc(var(--u) * 22);
  }

  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }

  /* The mods, or a mod's pages, in a tall plate at the left; the chosen one beside it. */
  .mods {
    display: flex;
    flex: none;
    width: calc(var(--u) * 640);
  }

  .detail,
  .none {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .detail {
    margin-left: calc(var(--u) * 28);
  }

  .sheet :global(.panel) {
    flex: 1;
  }

  .none :global(.body) {
    align-items: center;
    justify-content: center;
  }

  .waiting {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
  }

  /* The help line of the option the selection is on, along the foot of the page. */
  .info {
    display: flex;
    align-items: flex-start;
    flex: none;
    min-height: calc(var(--u) * 58);
    margin-top: var(--ls-s3);
    padding: var(--ls-s3) var(--ls-s4) 0;
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
    color: var(--ls-ink-2);
  }

  .glyph {
    display: flex;
    flex: none;
    margin: calc(var(--u) * 2) calc(var(--u) * 12) 0 0;
    color: var(--ls-ice);
  }

  .line {
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    line-height: 1.35;
  }

  /* The list's detail: the mod's seal large, then its pages in the order it gives them. */
  .about {
    display: flex;
    flex-direction: column;
    align-items: center;
    width: 100%;
    max-width: calc(var(--u) * 720);
    margin: auto;
  }

  .crest {
    margin-bottom: var(--ls-s5);
  }

  .cap {
    margin: var(--ls-s4) 0 var(--ls-s4);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .pages {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    margin: 0;
    padding: 0;
    list-style: none;
  }

  .pages li {
    display: flex;
    align-items: center;
    margin: 0 calc(var(--u) * 8) calc(var(--u) * 12);
    padding: calc(var(--u) * 7) calc(var(--u) * 16) calc(var(--u) * 7) calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.12);
    border-radius: calc(var(--u) * 4);
    background: rgba(var(--ls-ink-rgb), 0.03);
    white-space: nowrap;
  }

  .numeral {
    min-width: calc(var(--u) * 22);
    margin-right: calc(var(--u) * 8);
    font-size: var(--ls-text-small);
    text-align: center;
    color: var(--ls-ice);
  }

  .page {
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .single {
    margin: 0;
    color: var(--ls-ink-2);
  }

  /* The selected mod's remembered settings, along the foot of its plate, as an option's help line is. */
  .kept {
    display: flex;
    align-items: center;
    flex: none;
    flex-wrap: wrap;
    min-height: calc(var(--u) * 58);
    margin-top: var(--ls-s3);
    padding: var(--ls-s3) var(--ls-s2) 0 var(--ls-s4);
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
    color: var(--ls-ink-2);
  }

  .kept-info {
    display: flex;
    align-items: center;
    flex: 1 1 auto;
    min-width: calc(var(--u) * 260);
    margin-bottom: calc(var(--u) * 6);
  }

  .kept .glyph {
    margin-top: 0;
  }

  .count {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .count b {
    font-weight: 500;
    color: var(--ls-ink);
  }

  .kept .acts {
    display: flex;
    flex: 0 1 auto;
    flex-wrap: wrap;
    justify-content: flex-end;
    margin-left: auto;
  }

  .kept .acts :global(.button) {
    height: calc(var(--u) * 38);
    margin: 0 0 calc(var(--u) * 6) calc(var(--u) * 8);
    padding: 0 calc(var(--u) * 14);
    font-size: var(--ls-text-small);
  }

  .kept.excluded .glyph {
    color: var(--ls-warm);
  }

  .excl-aside {
    display: flex;
    align-items: center;
    flex: none;
  }

  .excl-aside > :global(* + *) {
    margin-left: calc(var(--u) * 10);
  }

  /* Gold / Silver / Bronze star organization */
  .mod-row {
    position: relative;
    width: 100%;
    height: 100%;
  }

  .mod-row.star-end::after {
    content: '';
    position: absolute;
    left: calc(var(--u) * 14);
    right: calc(var(--u) * 14);
    bottom: 0;
    height: 1px;
    background: linear-gradient(90deg, rgba(240, 200, 105, 0), rgba(240, 200, 105, 0.5) 20%, rgba(220, 228, 238, 0.4) 80%, rgba(220, 228, 238, 0));
    pointer-events: none;
  }

  .row-star {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 30);
    height: calc(var(--u) * 30);
    padding: 0;
    border: 0;
    border-radius: 50%;
    background: transparent;
    cursor: pointer;
    transition:
      opacity var(--ls-t2) ease,
      color var(--ls-t2) ease,
      transform var(--ls-t2) ease;
  }

  .row-star.tier-0 {
    color: var(--ls-mute);
    opacity: 0;
  }

  .row-star.tier-0.lit,
  .mod-row:hover .row-star.tier-0 {
    opacity: 0.42;
  }

  .row-star.tier-0:hover {
    color: var(--ls-ink);
    opacity: 0.92;
  }

  .row-star.tier-3 {
    color: #f0c869;
    opacity: 1;
  }

  .row-star.tier-2 {
    color: #dce4ee;
    opacity: 1;
  }

  .row-star.tier-1 {
    color: #d48c57;
    opacity: 1;
  }

  .row-star:hover {
    transform: scale(1.14);
  }

  .star-bar {
    display: flex;
    align-items: center;
    justify-content: center;
    margin-bottom: var(--ls-s4);
  }

  .star-pill {
    display: inline-flex;
    align-items: center;
    padding: calc(var(--u) * 6) calc(var(--u) * 14);
    margin: 0 calc(var(--u) * 5);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.14);
    border-radius: calc(var(--u) * 4);
    background: rgba(var(--ls-ink-rgb), 0.03);
    font: inherit;
    font-size: var(--ls-text-small);
    letter-spacing: 0.04em;
    color: var(--ls-ink-2);
    cursor: pointer;
    transition:
      border-color var(--ls-t2) ease,
      background-color var(--ls-t2) ease,
      color var(--ls-t2) ease,
      box-shadow var(--ls-t2) ease;
  }

  .star-pill .star-ic {
    display: inline-flex;
    align-items: center;
    margin-right: calc(var(--u) * 7);
  }

  .star-pill.tier-3 .star-ic {
    color: #f0c869;
  }

  .star-pill.tier-2 .star-ic {
    color: #dce4ee;
  }

  .star-pill.tier-1 .star-ic {
    color: #d48c57;
  }

  .star-pill:hover {
    border-color: rgba(var(--ls-ink-rgb), 0.34);
    color: var(--ls-ink);
  }

  .star-pill.tier-3.active {
    border-color: rgba(240, 200, 105, 0.7);
    background: rgba(240, 200, 105, 0.14);
    color: #f7df9d;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(240, 200, 105, 0.24);
  }

  .star-pill.tier-2.active {
    border-color: rgba(220, 228, 238, 0.65);
    background: rgba(220, 228, 238, 0.13);
    color: #f2f6fb;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(220, 228, 238, 0.2);
  }

  .star-pill.tier-1.active {
    border-color: rgba(212, 140, 87, 0.7);
    background: rgba(212, 140, 87, 0.14);
    color: #ebb084;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(212, 140, 87, 0.22);
  }
</style>
