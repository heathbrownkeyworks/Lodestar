<script>
  // The system tab's Lodestar Settings page (what a page gets and may export is in System.svelte): a page of
  // settings for each section of Lodestar, with the section list beside it. Selecting a section shows only that
  // section's settings in the right pane.
  // The page asks its code with 'open' when it comes up and is answered
  //   { values: { scale, scaleMin, scaleMax, scaleStep }, settings }
  // "settings" is the settings panel as the plugin describes it (SettingsStore::Panel): [{ section, title,
  // fields: [{ key, label, value, min, max, step, unit, choices, kind, act }] }], a section a part of Lodestar, whose
  // first field is its on/off switch ("enabled") when it can be switched off. Each page shows the parts it names;
  // a part no page names is in Other Menus, so every setting has a place.
  // 'set|scale|<number>' changes the UI scale, which every page takes at once and the settings file keeps.
  // 'set|{ section, key, value }' changes one described setting, which takes effect at once (a switch starts
  // or stops its part) and the settings file keeps. A change is not answered: the page has the value, and an
  // answer to one press could come after the next. 'arrange' (General's entry, under the theme) closes the Journal
  // and opens the view where the HUD's parts and widgets are moved (docs/contracts/widgets.md); when that cannot open, the answer
  // comes as for 'open'. A field of kind 'action' has no value: its row is a button labelled by its `act`, and
  // Accept on it sends 'act|{ section, key }', which the plugin runs and answers as for 'open'.
  // The keys are in the section list first: up and down switch pages, and accept goes into the chosen page's
  // settings. Inside a page, up and down move through that page's settings only, and back returns to the list.
  import { onMount } from 'svelte';
  import { figure, keyLabel, listWindow, remember, placeOf } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Field from '@lodestar/ui/Field.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import Choice from '@lodestar/ui/Choice.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Portrait from '@lodestar/ui/Portrait.svelte';
  import { portraitUrl } from '@lodestar/ui/paths';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import CustomPortraits from './CustomPortraits.svelte';

  let { send, hint, keys } = $props();

  // Each section, its painted icon, and the parts of the settings panel it shows, in order. General also has
  // the UI scale, and an entry that does something ({ key, text, note, act, after }: Accept on it sends `key`;
  // it stands under the row `after` names, or last).
  const sections = [
    {
      id: 'general',
      text: 'General',
      art: 'settings',
      scale: true,
      parts: ['core'],
      acts: [{ key: 'arrange', text: 'Arrange HUD and widgets', note: "Move the HUD's parts and mods' widgets on screen.", act: 'Arrange', after: 'core.theme' }],
    },
    { id: 'mainmenu', text: 'Main Menu', art: 'lodestar', parts: ['mainmenu'] },
    { id: 'hud', text: 'HUD', art: 'display', parts: ['vitals', 'portraits', 'followers', 'shout', 'oxygen', 'casting', 'effects', 'tracker'] },
    { id: 'notifications', text: 'Notifications', art: 'item-added', parts: ['notifications', 'banners'] },
    { id: 'bars', text: 'Floating Bars', art: 'health', parts: ['nameplates'] },
    { id: 'targets', text: 'Target Cards', art: 'person', parts: ['target'] },
    { id: 'crosshair', text: 'Crosshair', art: 'eye', parts: ['crosshair', 'prompt'] },
    { id: 'quickloot', text: 'FastLoot', art: 'chest', parts: ['quickloot'] },
    { id: 'compass', text: 'Compass', art: 'compass-n', parts: ['compass'] },
    { id: 'dialogue', text: 'Dialogue', art: 'rumor', parts: ['dialogue', 'subtitles'] },
    { id: 'loading', text: 'Loading Screens', art: 'wait', parts: ['loading'] },
    { id: 'items', text: 'Items', art: 'hub-items', parts: ['favorites', 'lore', 'inventory', 'magic', 'container', 'barter', 'gift', 'crafting'] },
    { id: 'character', text: 'Character', art: 'hub-skills', parts: ['skills', 'levelup', 'racemenu', 'training'] },
    { id: 'cheats', text: 'Cheats', art: 'lockpick', parts: ['cheats'] },
    { id: 'map', text: 'Map', art: 'hub-map', parts: ['map'] },
    { id: 'mcm', text: 'Mod Configuration', art: 'mods', parts: ['mcm'] },
    { id: 'menus', text: 'Other Menus', art: 'question', parts: ['book', 'console', 'lockpicking', 'message', 'tutorial', 'uiext', 'sleep'], rest: true },
    { id: 'widgets', text: 'Widgets', art: 'gem', parts: ['widgets'] },
  ];
  const named = new Set(sections.flatMap((s) => s.parts));

  // The painted icon by each part's switch, by its section of the panel.
  const arts = {
    core: 'lodestar',
    mainmenu: 'lodestar',
    vitals: 'health',
    followers: 'follower',
    portraits: 'person',
    shout: 'map-dragon-lair',
    oxygen: 'frost',
    casting: 'hub-magic',
    effects: 'cat-effects',
    tracker: 'quests',
    notifications: 'item-added',
    banners: 'quest-started',
    nameplates: 'health',
    target: 'person',
    crosshair: 'eye',
    prompt: 'info',
    quickloot: 'chest',
    compass: 'compass-n',
    dialogue: 'rumor',
    subtitles: 'note',
    loading: 'wait',
    lore: 'cat-books',
    favorites: 'favorite',
    inventory: 'hub-items',
    magic: 'hub-magic',
    container: 'chest',
    barter: 'barter',
    gift: 'sack',
    crafting: 'forge',
    skills: 'hub-skills',
    levelup: 'level-up',
    racemenu: 'character',
    training: 'train',
    cheats: 'lockpick',
    map: 'hub-map',
    book: 'book',
    console: 'note',
    lockpicking: 'lockpick',
    message: 'question',
    tutorial: 'help',
    uiext: 'mods',
    sleep: 'sleep',
    mcm: 'mods',
    widgets: 'gem',
  };

  // What a switch does, where its name alone does not say.
  const notes = {
    'followers.enabled': "Off, the follower frame is hidden and Lodestar takes no pictures of your followers, only your own: easier on a weaker graphics card.",
    'portraits.retake': "Retakes every unlocked portrait: yours and each follower's.",
    'widgets.enabled': "Off, mods' widgets show as their own Flash movies.",
    'mcm.autoRestore': "Controls when MCM Memory restores saved mod settings automatically. Per-mod exclusions can be managed in the Mod Configuration menu or via MCM Memory\\exclusions.ini.",
    'quickloot.enabled': 'Off, activating a container opens it as normal.',
    'quickloot.keyTakeAll': 'On a pad: X (fixed).',
    'quickloot.keySearch': 'On a pad: Back (fixed).',
  };

  // What each setting does, as its tooltip, by "<part>.<key>". A part's switch is "<part>.enabled"; a part's
  // switch not here has the words of tipOf.
  const tips = {
    'core.scale': 'How large Lodestar draws its text, icons and bars, in every menu and on the HUD. Where each thing stands on screen stays the same.',
    'core.theme': "The look of all of Lodestar's menus and HUD.",
    'mainmenu.enabled': "Lodestar's main menu: continue, new game, load and quit. Off, the game's own main menu shows.",
    'mainmenu.atmosphere': "Theme-matched falling snow, starlit dust, or drifting ash with rolling horizon mist on the main menu (loading screens are unaffected). Hides vanilla MistMenu fog while active.",

    'vitals.enabled': "Lodestar's health, magicka and stamina bars, with your weapons' charge and your arrows. Off, the game's own bars show.",
    'vitals.style': 'Frost Aperture shows your portrait with a circular XP arc; Chalkline is a portrait-free minimalist frame with a slim XP bar.',
    'followers.style': 'Frost Aperture shows circular portraits for up to 6 followers (automatically switches to Chalkline above 6); Chalkline is a portrait-free list supporting up to 20 followers in two columns of 10.',
    'effects.enabled': 'A list of the magic effects on you, each with the time it has left.',
    'effects.showBelow': 'An effect joins the list once it has this little time left. At 0, every effect shows for its whole time.',
    'effects.survival': "Hunger, cold, tiredness, thirst, dirt and stress at the top of the list while they hold you back, from Survival Mode and the mods that add to it, and any disease you have. The needs show only while Survival Mode is on.",
    'tracker.enabled': "Your tracked quests' objectives, in a column at the right of the screen.",
    'tracker.opacity': 'How solid the quest tracker is. At 100%, it is fully opaque; at 0%, it is invisible.',

    'notifications.enabled': "The game's short messages (an item added, a spell learned) as Lodestar's lines. Off, the game's own show.",
    'notifications.holdMs': 'How long each line stays on screen before it leaves.',
    'notifications.openMs': 'How long the first lines take to come in when none were showing.',
    'notifications.closeMs': 'How long the last lines take to go when none are left to show.',
    'notifications.rowInMs': 'How long a new line takes to come in while others are showing.',
    'notifications.rowOutMs': 'How long a line takes to leave once its time is up.',
    'notifications.moveMs': 'How long the other lines take to close up the gap a line leaves.',
    'notifications.maxRows': 'The most lines on screen at once. A new line past this pushes out the oldest.',
    'banners.enabled': "The large banners for a quest started or completed, a place discovered and the like. Off, the game's own show.",

    'nameplates.enabled': 'A small plate with a name, a level and a health bar over nearby actors.',
    'nameplates.mode': 'When floating bars appear: Combat & aimed shows enemies in combat and allies or neutral actors in combat or under the crosshair; Always shows every nearby actor; In combat shows only actors actively fighting; Hostile only shows only hostile enemies in combat.',
    'nameplates.followers': 'Shows floating health bars over your followers. Turn off to hide follower bars in all modes (useful when using Lodestar follower unit frames).',
    'nameplates.walls': 'Leaves out the plate of anyone you cannot see, behind a wall or a door.',
    'target.enabled': "The name and health bar of whoever you fight or aim at. Off, the game's own enemy bar shows.",
    'crosshair.enabled': "Lodestar's crosshair, and the eye that shows how hidden you are while you sneak. Off, the game's own show.",
    'crosshair.opacity': 'How solid the crosshair is. At 100%, it is fully opaque; at 0%, it is invisible.',
    'prompt.enabled': "The window by your crosshair that names what it is on, says what is worth knowing of it, and shows the key to use it. Off, the game's own prompt shows.",
    'prompt.opacity': 'How solid the prompt window background is. Only the window changes; text and icons inside it stay fully visible.',

    'quickloot.enabled': 'Shows what a container or a body holds as you look at it, so you can take from it without opening it.',
    'quickloot.inCombat': 'Shows the panel while you are in combat.',
    'quickloot.whenEmpty': 'Shows the panel for a container or body with nothing in it.',
    'quickloot.thirdPerson': 'Shows the panel while you play in third person.',
    'quickloot.mounted': 'Shows the panel while you ride a horse.',
    'quickloot.bodies': 'Shows the panel when you look at a dead person.',
    'quickloot.animals': 'Shows the panel when you look at a dead animal or creature.',
    'quickloot.dragons': 'Shows the panel when you look at a dead dragon.',
    'quickloot.anchor': 'The place on screen the panel stands at. The two settings below move it from there.',
    'quickloot.offsetX': 'How far the panel is moved right from where it stands. Below 0, it moves left.',
    'quickloot.offsetY': 'How far the panel is moved down from where it stands. Below 0, it moves up.',
    'quickloot.scale': 'How large the panel is drawn.',
    'quickloot.opacity': 'How solid the panel is. At 100%, nothing shows through it.',
    'quickloot.emptyOpacity': 'How solid the panel is for a container with nothing in it, when Show when empty is on.',
    'quickloot.minRows': 'The panel stays at least this many rows tall, however little the container holds.',
    'quickloot.maxRows': 'The most items shown at once. The list scrolls for more.',
    'quickloot.columns': 'The figures beside each item: its value, its weight, and its value for each unit of weight (V/W).',
    'quickloot.sort': 'The order the items are listed in.',
    'quickloot.keyTakeAll': 'The key that takes everything in the container at once.',
    'quickloot.keySearch': "The key that opens the container in the game's own menu, to see all of it.",

    'compass.enabled': "Lodestar's compass at the top of the screen. Off, the game's own compass shows.",
    'compass.details': 'Under the compass, the name of the marker you face and how far away it is.',
    'compass.height': 'Adds an arrow and how far above or below you the marker is, once it is more than 30 feet.',
    'compass.questLabel': "What a quest marker's name says: the objective, or the person or place it points to.",
    'compass.undiscovered': 'How places you have not found yet show: as the game shows them, as "?", or not at all.',
    'compass.foes': 'Shows markers for the enemies near you.',
    'compass.inside': "Shows the places inside a walled city, such as its shops and inns, while you are outside its walls.",
    'compass.clock': 'Shows the current season, in-game date and time, and real-world time along the top of the compass.',

    'dialogue.enabled': "Lodestar's conversation screen: what is said, and the topics you can choose. Off, the game's own shows.",
    'subtitles.enabled': "Lodestar's subtitles for what people say. They show when the game's own subtitle options are on.",
    'loading.enabled': "Over the loading screen's art: your character, level, best skills, followers, the date and your tracked quest. Off, the game's own level meter and tip show.",
    'loading.hideGameText': "Hides the game's level meter and loading tip, and anything another mod puts there, while Lodestar's overlay is up.",

    'favorites.enabled': "Lodestar's Favorites menu. Off, the game's own shows.",
    'inventory.enabled': "Lodestar's inventory. Off, the game's own shows.",
    'magic.enabled': "Lodestar's magic menu. Off, the game's own shows.",
    'container.enabled': "Lodestar's menu for what a chest, a body or a follower holds. Off, the game's own shows.",
    'barter.enabled': "Lodestar's menu for trading with a merchant. Off, the game's own shows.",
    'gift.enabled': "Lodestar's menu for giving something to someone. Off, the game's own shows.",
    'crafting.enabled': "Lodestar's menus for the forge, the workbench, the grindstone, the alchemy lab and the enchanter. Off, the game's own show.",
    'skills.enabled': "Lodestar's skills and perk trees. Off, the game's own show.",
    'levelup.enabled': "Lodestar's level-up screen, where you choose health, magicka or stamina. Off, the game's own shows.",
    'racemenu.enabled': "Lodestar's character creation, in place of RaceMenu's. Off, RaceMenu's own shows.",
    'training.enabled': "Lodestar's screen for paying a trainer. Off, the game's own shows.",
    'map.enabled': "Lodestar's world map. Off, the game's own shows.",
    'book.enabled': "Lodestar's painted Book and Note reading menu with theme-forged tomes, wax-sealed notes, and physical page turning. Off, the game's own book menu shows.",
    'book.textSize': 'Default reading font size for books and notes (can also be cycled live with F).',
    'book.paperTone': 'Default parchment appearance: Warm Parchment or Smoked Night Vellum (can also be toggled live with V).',
    'console.enabled': "Lodestar's terminal console and reference inspector, with mouse click-picking and controller navigation. Off, the game's own console shows.",
    'console.inspectorOpen': 'Opens the docked More Informative Console inspector drawer automatically whenever the console opens.',
    'lockpicking.enabled': "Lodestar's painted Lockpicking screen with live angle, tension, and skill display. Off, the game's own lockpicking interface shows.",
    'lockpicking.showDegrees': 'Shows the -90° to +90° calibration ticks and live angle indicator along the top of the lock.',
    'lockpicking.hide3D': "Shows Lodestar's custom theme-forged painted lock, pick, and tension wrench in place of the vanilla 3D lock mesh.",
    'message.enabled': "The game's message boxes, the questions and notices with buttons, in Lodestar's look. Off, the game's own show.",
    'tutorial.enabled': "The game's and mods' tutorial popups in Lodestar's look, with topic medals, live keyboard and gamepad keycaps, and scrollable guides. Off, the game's own show.",
    'uiext.enabled': "The menus other mods open through UIExtensions (wheels, lists, text entry) in Lodestar's look. Off, UIExtensions' own show.",
    'sleep.enabled': "Lodestar's Wait and Sleep screen. Off, the game's own shows.",
    'bestiary.enabled': "The Dragonborn's Bestiary in Lodestar's look. Off, the mod's own screen shows.",
    'charactersheet.enabled': "Skyrim Character Sheet in Lodestar's look. Off, the mod's own sheet shows.",

    'widgets.enabled': "Other mods' HUD widgets, such as their meters and counters, drawn in Lodestar's look.",
    arrange: "Closes the Journal and opens a view where you drag the HUD's parts, such as your bars, the compass and the quest tracker, and mods' widgets to where you want them.",
  };
  const tipOf = (id, title) => tips[id] ?? (id.endsWith('.enabled') ? `Turns Lodestar's ${title} on or off. Off, the game's own shows.` : '');

  let values = $state(null); // the UI scale and its bounds: null until the plugin has answered
  let groups = $state.raw(null); // the settings panel: null until the plugin has answered
  let portraits = $state.raw([]); // player + party followers for per-character portrait retake
  let at = $state(0); // the chosen section page
  let view = $state('pages'); // 'pages' while the keys are in the section list, 'options' while they are in the page
  let rowAt = $state(0); // the chosen setting on the active page
  let portraitBtn = $state(1); // on a portrait row: 0 = Lock/Unlock, 1 = Retake
  let asked = $state(false); // an entry's message is on its way
  let reading = $state(''); // the key setting the game is reading a press for: its row's id, until the answer
  let scroll = $state(null); // { top, size }: the active page's window as parts of its height; null when all fits
  let pageScroll = $state(null); // { top, size }: the section list's window as parts of the list; null when all show
  let pageList = $state();
  let list = $state();
  let customOpen = $state(false);
  let customRef = $state();

  const followersEnabled = $derived.by(() => {
    const followersGroup = (groups ?? []).find((g) => g.section === 'followers');
    return followersGroup?.fields?.find((f) => f.key === 'enabled')?.value !== false;
  });

  const within = (n, low, high) => Math.max(low, Math.min(high, n));

  // What kind of setting a field is, from what it carries: its value's type says, as the contract has it.
  function kindOf(f) {
    if (f.kind === 'action') return 'act';
    if (f.value === undefined) return 'none';
    if (f.kind === 'key' && typeof f.value === 'string') return 'key';
    if (f.choices) return 'choice';
    if (typeof f.value === 'boolean') return 'switch';
    if (typeof f.value === 'number' && [f.min, f.max, f.step].every(Number.isFinite) && f.step > 0) return 'number';
    return 'text';
  }

  // The parts of the panel a section shows: those it names, and in Other Menus every one no section names.
  function partsOf(section) {
    const all = groups ?? [];
    const own = section.parts.map((id) => all.find((g) => g.section === id)).filter(Boolean);
    return section.rest ? [...own, ...all.filter((g) => !named.has(g.section))] : own;
  }

  function portraitNote(p) {
    if (p.custom && p.locked) return p.player ? 'Your portrait — custom (locked until replaced or retaken)' : 'Follower — custom (locked until replaced or retaken)';
    if (p.locked) return p.player ? 'Your portrait — locked (kept across appearance changes)' : 'Follower — locked (kept across appearance changes)';
    if (p.player) return p.pending ? 'Your portrait — queued (face the camera in third person; 4 s to adjust)' : 'Your portrait';
    if (p.pending) return p.nearby ? 'Follower — queued (look at them face-on)' : 'Follower (away) — queued for when they return';
    return p.nearby ? 'Follower' : 'Follower — away';
  }

  // Each section with its own rows, numbered within that page. A part whose first setting is its switch has that
  // row carry the part's name, and its other settings are set in under it. A part with no switch, among others in
  // its section, has its name over its first row. Once the plugin has answered, a section with nothing in it is
  // left out of the section list.
  const blocks = $derived.by(() => {
    const out = [];
    const followersGroup = (groups ?? []).find((g) => g.section === 'followers');
    const followersOn = followersGroup?.fields?.find((f) => f.key === 'enabled')?.value !== false;
    for (const section of sections) {
      const parts = partsOf(section);
      const rows = [];
      if (section.scale) rows.push({ id: 'core.scale', kind: 'scale', name: 'UI Scale', tip: tipOf('core.scale') });
      for (const group of parts) {
        const switched = group.fields?.[0]?.key === 'enabled' && typeof group.fields[0].value === 'boolean';
        // A field with shownWhen shows only while another field of its group has that value (Retake portraits,
        // while the frames are portraits): a change made here hides or brings it at once.
        const shown = (group.fields ?? []).filter((f) => !f.shownWhen || group.fields.find((other) => other.key === f.shownWhen.key)?.value === f.shownWhen.value);
        shown.forEach((f, i) => {
          rows.push({
            ...f,
            id: `${group.section}.${f.key}`,
            section: group.section,
            kind: kindOf(f),
            lead: switched && i === 0,
            under: switched && i > 0,
            name: switched && i === 0 ? group.title : f.label,
            heading: !switched && i === 0 && parts.length > 1 ? group.title : '',
            art: arts[group.section] ?? 'settings',
            act: f.act ?? 'Do',
            note: notes[`${group.section}.${f.key}`] ?? (f.value === undefined && f.kind !== 'action' ? 'No value' : ''),
            tip: tipOf(`${group.section}.${f.key}`, group.title),
          });
        });
        if (group.section === 'portraits') {
          rows.push({
            id: 'portraits.custom',
            section: 'portraits',
            key: 'custom',
            kind: 'customPortraits',
            lead: false,
            under: false,
            name: 'Custom Portraits',
            heading: '',
            art: '',
            act: 'Open',
            note: "Import portrait images from your computer to replace your own or a follower's portrait.",
            tip: 'Opens the Custom Portraits screen to browse your computer and import custom portrait images. Imported portraits stay locked until replaced or retaken.',
          });
        }
        if (group.section === 'portraits' && portraits.length) {
          for (const p of portraits) {
            if (!p.player && !followersOn) continue;
            rows.push({
              id: `portraits.one.${p.form}`,
              section: 'portraits',
              key: `retake:${p.form}`,
              form: p.form,
              portrait: p,
              kind: 'portrait',
              lead: false,
              under: true,
              name: p.name,
              heading: '',
              art: '',
              act: 'Retake',
              note: portraitNote(p),
              tip: p.custom && p.locked
                ? `Custom portrait locked. Click Retake to unlock and recapture ${p.player ? 'your' : `${p.name}'s`} portrait, or replace it in Custom Portraits.`
                : p.locked
                  ? `Unlock ${p.player ? 'your' : `${p.name}'s`} portrait to allow new pictures again.`
                  : p.player
                    ? 'Retake only your portrait, or lock it so appearance changes never overwrite it.'
                    : `Retake only ${p.name}'s portrait, or lock it so appearance changes never overwrite it.`,
            });
          }
        }
      }
      for (const a of section.acts ?? []) {
        const row = { ...a, id: a.key, kind: 'act', name: a.text, tip: tipOf(a.key) };
        const under = a.after ? rows.findIndex((r) => r.id === a.after) : -1;
        if (under >= 0) rows.splice(under + 1, 0, row);
        else rows.push(row);
      }
      if (groups && !rows.length) continue;
      out.push({ ...section, rows: rows.map((r, index) => ({ ...r, index, block: out.length })) });
    }
    return out;
  });
  const block = $derived(blocks[Math.min(at, Math.max(0, blocks.length - 1))] ?? sections[0]);
  const rows = $derived(block.rows ?? []);
  const ready = $derived(!!groups && !!values);

  onMount(() => {
    // The section page the player was on is found again, until the game quits (memory.js).
    at = Math.max(0, placeOf('journal/lodestar', sections, (s) => s.id));
    send('open');
    const measure = () => {
      pageScroll = listWindow(pageList);
      if (list) scroll = listWindow(list);
    };
    const watch = window.ResizeObserver ? new ResizeObserver(measure) : null;
    if (watch && pageList) watch.observe(pageList);
    window.addEventListener('resize', measure);
    return () => {
      watch?.disconnect();
      window.removeEventListener('resize', measure);
    };
  });

  $effect(() => {
    if (blocks.length && at >= blocks.length) at = blocks.length - 1;
    if (rows.length && rowAt >= rows.length) rowAt = rows.length - 1;
    else if (!rows.length) rowAt = 0;
  });

  $effect(() => {
    remember('journal/lodestar', { id: blocks[at]?.id ?? sections[0].id, at, top: 0 });
  });

  export function update(message) {
    if (message.values) values = message.values;
    if (message.settings) groups = message.settings;
    if (Array.isArray(message.portraits)) portraits = message.portraits;
    if (message.cp) customRef?.update?.(message.cp);
    asked = false;
    reading = '';
  }

  export function locked() {
    if (customOpen) return !!customRef?.locked?.();
    return !!reading || asked;
  }

  export function key(event) {
    if (customOpen) return !!customRef?.key?.(event);
    return false;
  }

  function openCustomPortraits() {
    customOpen = true;
  }

  function closeCustomPortraits() {
    customOpen = false;
    send('open');
  }

  // Switches to a section page, resetting its scroll and row selection to the top.
  function selectPage(b) {
    at = within(b, 0, Math.max(0, blocks.length - 1));
    rowAt = 0;
    portraitBtn = 1;
    if (list) list.scrollTop = 0;
    scroll = listWindow(list);
  }

  // Keeps a setting in view as the keys move to it. The first setting brings the page heading back into view.
  function reveal(i) {
    const row = list?.querySelector(`[data-row="${i}"]`);
    if (!row) return;
    const el = i === 0 ? list.querySelector('.block') : row;
    const frame = list.getBoundingClientRect();
    const top = el.getBoundingClientRect().top - frame.top + list.scrollTop;
    const bottom = row.getBoundingClientRect().bottom - frame.top + list.scrollTop;
    const end = list.querySelector('.end')?.offsetHeight ?? 0;
    if (top < list.scrollTop) list.scrollTop = Math.max(0, top);
    else if (bottom > list.scrollTop + list.clientHeight) {
      list.scrollTop = bottom - list.clientHeight + (i === rows.length - 1 ? end : 0);
    }
    scroll = listWindow(list);
  }

  // Into the chosen page, at its first setting.
  function enter(b) {
    selectPage(b);
    if (!blocks[at]?.rows?.length) return;
    view = 'options';
  }

  // A section clicked on the left: switches straight to that page and enters its settings.
  function dive(b) {
    enter(b);
  }

  function choose(i) {
    view = 'options';
    rowAt = i;
  }

  // An entry that does something: its message once, until the code answers (or the Journal goes).
  // A per-character portrait row sends retake|{ form } or lock|{ form, locked }; an action field sends
  // act|{ section, key }; General's Arrange entry sends its bare key.
  function act(r) {
    if (r.kind === 'customPortraits') {
      openCustomPortraits();
      return;
    }
    if (asked) return;
    const isCustomLocked = !!(r.kind === 'portrait' && r.portrait?.custom && r.portrait?.locked);
    if (r.kind === 'portrait' && r.portrait?.locked && !isCustomLocked) return;
    asked = true;
    if (isCustomLocked) send(`unlockRetake|${JSON.stringify({ form: r.form })}`);
    else if (r.form !== undefined) send(`retake|${JSON.stringify({ form: r.form })}`);
    else send(r.section ? `act|${JSON.stringify({ section: r.section, key: r.key })}` : r.key);
  }

  function toggleLock(r) {
    if (asked || r.form === undefined) return;
    asked = true;
    send(`lock|${JSON.stringify({ form: r.form, locked: !r.portrait?.locked })}`);
  }

  // A key setting: the game reads the next press itself (the page has no keys until it answers), and the
  // answer is the whole panel, with the key the press set, or as it was.
  function readKey(r) {
    if (reading) return;
    reading = r.id;
    send(`readkey|${JSON.stringify({ section: r.section, key: r.key })}`);
  }

  // The UI scale: put on its step, inside its bounds.
  function scaleTo(value) {
    if (!values) return;
    const { scaleMin: min, scaleMax: max, scaleStep: step } = values;
    const next = +within(Math.round((value - min) / step) * step + min, min, max).toFixed(2);
    if (next === values.scale) return;
    values.scale = next;
    send(`set|scale|${next}`);
  }

  // One described setting to a new value. The plugin does not answer: the page keeps it.
  function change(r, value) {
    if (value === r.value) return;
    groups = groups.map((g) =>
      g.section === r.section ? { ...g, fields: g.fields.map((f) => (f.key === r.key ? { ...f, value } : f)) } : g,
    );
    send(`set|${JSON.stringify({ section: r.section, key: r.key, value })}`);
  }

  // Moves a setting one step down (-1) or up (1): a number along its range, a choice round its list, and a
  // switch to its other side.
  function step(r, by) {
    if (r.kind === 'scale') scaleTo(values.scale + by * values.scaleStep);
    else if (r.kind === 'switch') change(r, by > 0);
    else if (r.kind === 'choice' && r.choices?.length) {
      const here = r.choices.findIndex((choice) => choice.value === r.value);
      change(r, r.choices[(here + by + r.choices.length) % r.choices.length].value);
    } else if (r.kind === 'number') change(r, Math.min(r.max, Math.max(r.min, (Math.round(r.value / r.step) + by) * r.step)));
  }

  export function action(what, event) {
    if (customOpen) return customRef?.action?.(what, event) ?? true;
    const back = (what === 'cancel' || what === 'back') && !event.repeat;
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (!ready) return !back;
    if (view === 'options') {
      const row = rows[rowAt];
      if (by && rows.length) {
        rowAt = (rowAt + by + rows.length) % rows.length;
        reveal(rowAt);
      } else if (what === 'accept' && !event.repeat && (row?.kind === 'act' || row?.kind === 'customPortraits')) act(row);
      else if (what === 'accept' && !event.repeat && row?.kind === 'portrait') {
        const canRetake = !row.portrait?.locked || !!row.portrait?.custom;
        if (!canRetake || portraitBtn === 0) toggleLock(row);
        else act(row);
      } else if (what === 'accept' && !event.repeat && row?.kind === 'switch') change(row, !row.value);
      else if (what === 'accept' && !event.repeat && row?.kind === 'choice') step(row, 1);
      else if (what === 'accept' && !event.repeat && row?.kind === 'key') readKey(row);
      else if (what === 'left' || what === 'right') {
        const canRetake = !row?.portrait?.locked || !!row?.portrait?.custom;
        if (row?.kind === 'portrait' && !event.repeat && canRetake) {
          portraitBtn = what === 'left' ? 0 : 1;
        } else if (row && (!event.repeat || row.kind === 'number' || row.kind === 'scale')) {
          step(row, what === 'left' ? -1 : 1);
        }
      } else if (back) view = 'pages';
      return true;
    }
    if (by && blocks.length) selectPage((at + by + blocks.length) % blocks.length);
    else if (what === 'accept' && !event.repeat) enter(at);
    else if (back) return false;
    return true;
  }

  // Keeps the chosen section button in view and keeps both scrollbars matched to their windows.
  $effect(() => {
    void customOpen;
    void blocks.length;
    void rows.length;
    void values?.scale;
    const button = pageList?.children[at];
    if (button) {
      const here = button.getBoundingClientRect();
      const frame = pageList.getBoundingClientRect();
      if (here.top < frame.top) pageList.scrollTop -= frame.top - here.top;
      else if (here.bottom > frame.bottom) {
        pageList.scrollTop = at === blocks.length - 1 ? pageList.scrollHeight - pageList.clientHeight : pageList.scrollTop + (here.bottom - frame.bottom);
      }
    }
    pageScroll = listWindow(pageList);
    if (list) scroll = listWindow(list);
    const raf = requestAnimationFrame(() => {
      pageScroll = listWindow(pageList);
      if (list) scroll = listWindow(list);
    });
    return () => cancelAnimationFrame(raf);
  });

  // The wheel over the section list moves it three rows at a time.
  function wheelPages(event) {
    if (!pageList) return;
    const row = pageList.children[0];
    const step = row?.offsetHeight ? row.offsetHeight * 3 : pageList.clientHeight / 4;
    pageList.scrollTop += Math.sign(event.deltaY) * step;
    pageScroll = listWindow(pageList);
  }

  // The mouse on the section list's scrollbar.
  function seekPages(top) {
    if (!pageList) return;
    pageList.scrollTop = top * pageList.scrollHeight;
    pageScroll = listWindow(pageList);
  }

  // The wheel scrolls the active page's settings.
  function wheel(event) {
    if (!list) return;
    list.scrollTop += Math.sign(event.deltaY) * (list.clientHeight / 4);
    scroll = listWindow(list);
  }

  // The mouse on the active page's scrollbar.
  function seek(top) {
    if (!list) return;
    list.scrollTop = top * list.scrollHeight;
    scroll = listWindow(list);
  }

  $effect(() => {
    if (customOpen) return;
    const sides = `${keyLabel(keys.left?.[0])} ${keyLabel(keys.right?.[0])}`;
    const row = rows[rowAt];
    const canRetake = !row?.portrait?.locked || !!row?.portrait?.custom;
    const inside =
      row?.kind === 'portrait'
        ? !canRetake
          ? [{ action: 'accept', text: 'Unlock' }]
          : [
              { caption: sides, text: 'Switch' },
              { action: 'accept', text: portraitBtn === 0 ? (row.portrait?.locked ? 'Unlock' : 'Lock') : 'Retake' },
            ]
        : row?.kind === 'act' || row?.kind === 'customPortraits'
          ? [{ action: 'accept', text: row.act }]
        : row?.kind === 'switch'
          ? [{ action: 'accept', text: row.value ? 'Turn off' : 'Turn on' }]
          : row?.kind === 'choice'
            ? [
                { caption: sides, text: 'Change' },
                { action: 'accept', text: 'Next' },
              ]
            : row?.kind === 'number' || row?.kind === 'scale'
              ? [{ caption: sides, text: 'Change' }]
              : row?.kind === 'key'
                ? [{ action: 'accept', text: 'Change key' }]
                : [];
    hint(!ready ? [] : view === 'options' ? inside : [{ action: 'accept', text: 'Select' }]);
  });

  const percent = (n) => `${Math.round(n * 100)}%`;
  // A number as it is printed: grouped by thousands, with its unit.
  const amount = (r) => (r.unit ? `${figure(r.value)} ${r.unit}` : figure(r.value));
  const enters = (i) => () => choose(i);
</script>

<div class="lodestar">
  {#if customOpen}
    <CustomPortraits
      bind:this={customRef}
      {portraits}
      {followersEnabled}
      {send}
      close={closeCustomPortraits}
      {hint}
      {keys}
    />
  {:else}
  <div class="pages">
    <Panel art="lodestar" title="Lodestar Settings" flush>
      <div class="window" class:above={pageScroll && pageScroll.top > 0.001} class:below={pageScroll && pageScroll.top + pageScroll.size < 0.999}>
        <div class="rows" bind:this={pageList} onwheel={wheelPages}>
          {#each blocks as b, i (b.id)}
            <button
              class="page"
              class:selected={at === i && view === 'pages'}
              class:kept={at === i && view === 'options'}
              onclick={() => dive(i)}
            >
              <span class="light"><span class="bar"></span></span>
              <Row art={b.art} artSize={44} label={b.text} selected={at === i && view === 'pages'} tone={at === i && view === 'options' ? 'ice' : ''} />
            </button>
          {/each}
        </div>
        {#if pageScroll}<Scrollbar top={pageScroll.top} size={pageScroll.size} onseek={seekPages} />{/if}
      </div>
    </Panel>
  </div>

  <div class="options">
    <Panel art={block.art} kicker="Lodestar Settings" title={block.text} flush>
      {#if ready}
        <div class="window" class:above={scroll && scroll.top > 0.001} class:below={scroll && scroll.top + scroll.size < 0.999}>
          <div class="list" bind:this={list} onwheel={wheel}>
            <section class="block first here" data-block={at}>
              <header class="head">
                <span class="mark"><Art name={block.art} size={56} glow /></span>
                <span class="name">{block.text}</span>
                <span class="count">{rows.length} {rows.length === 1 ? 'setting' : 'settings'}</span>
              </header>
              <div class="rule" aria-hidden="true"><span class="gem"></span></div>
              {#each rows as r (r.id)}
                  {@const lit = view === 'options' && rowAt === r.index}
                  <!-- svelte-ignore a11y_no_static_element_interactions -->
                  <div class="item" class:lead={r.lead} class:under={r.under} data-row={r.index} onmousedown={() => choose(r.index)}>
                    {#if r.heading}
                      <div class="heading"><Art name={r.art} size={34} glow /><span class="title">{r.heading}</span></div>
                    {/if}
                    {#if r.kind === 'portrait'}
                      {@const locked = !!r.portrait.locked}
                      {@const customLocked = locked && !!r.portrait.custom}
                      <Field label={r.name} note={r.note} tip={r.tip} selected={lit} onenter={enters(r.index)}>
                        {#snippet leading()}
                          <span class="thumb" class:pending={r.portrait.pending} class:locked>
                            <Portrait src={portraitUrl(r.portrait.file ?? '')} grey={!r.portrait.player && !r.portrait.nearby} square />
                          </span>
                        {/snippet}
                        <span class="portrait-actions">
                          <Button
                            label={customLocked ? 'Custom' : locked ? 'Locked' : 'Lock'}
                            icon="lock"
                            kind={locked ? 'action' : 'ghost'}
                            selected={lit && ((!customLocked && locked) || portraitBtn === 0)}
                            disabled={asked}
                            onenter={() => {
                              choose(r.index);
                              portraitBtn = 0;
                            }}
                            onpick={() => {
                              choose(r.index);
                              portraitBtn = 0;
                              toggleLock(r);
                            }}
                          />
                          <span class="portrait-gap">
                            <Button
                              label={!locked && r.portrait.pending ? 'Queued' : r.act}
                              icon={customLocked ? 'unlock' : ''}
                              kind={!locked && r.portrait.pending ? 'action' : 'ghost'}
                              selected={lit && (!locked || customLocked) && portraitBtn === 1}
                              disabled={asked || (locked && !customLocked)}
                              onenter={() => {
                                choose(r.index);
                                if (!locked || customLocked) portraitBtn = 1;
                              }}
                              onpick={() => {
                                choose(r.index);
                                portraitBtn = 1;
                                act(r);
                              }}
                            />
                          </span>
                        </span>
                      </Field>
                    {:else if r.kind === 'act' || r.kind === 'customPortraits'}
                      <Field label={r.name} note={r.note} tip={r.tip} selected={lit} onenter={enters(r.index)}>
                        <Button
                          label={r.act}
                          kind="ghost"
                          selected={lit}
                          disabled={asked}
                          onpick={() => {
                            choose(r.index);
                            act(r);
                          }}
                        />
                      </Field>
                    {:else if r.kind === 'scale'}
                      <Field label={r.name} tip={r.tip} selected={lit} onenter={enters(r.index)}>
                        <span class="amount" class:lit>{percent(values.scale)}</span>
                        <Slider
                          value={values.scale}
                          min={values.scaleMin}
                          max={values.scaleMax}
                          step={values.scaleStep}
                          selected={lit}
                          label={r.name}
                          onchange={(value) => (choose(r.index), scaleTo(value))}
                        />
                      </Field>
                    {:else}
                      <Field label={r.name} art={r.lead ? r.art : ''} note={r.note} tip={r.tip} selected={lit} disabled={r.kind === 'none'} onenter={enters(r.index)}>
                        {#if r.kind === 'switch'}
                          <Toggle checked={r.value} selected={lit} label={r.name} onchange={(on) => (choose(r.index), change(r, on))} />
                        {:else if r.kind === 'choice'}
                          <!-- A click on the chosen one's name goes to the next, round the list, as accept does. -->
                          <!-- svelte-ignore a11y_click_events_have_key_events -->
                          <span class="steps" role="presentation" onclick={(event) => !event.target.closest('button') && (choose(r.index), step(r, 1))}>
                            <Choice options={r.choices} value={r.value} selected={lit} label={r.name} onchange={(value) => (choose(r.index), change(r, value))} />
                          </span>
                        {:else if r.kind === 'number'}
                          <span class="amount wide" class:lit>{amount(r)}</span>
                          <Slider value={r.value} min={r.min} max={r.max} step={r.step} selected={lit} label={r.name} onchange={(value) => (choose(r.index), change(r, value))} />
                        {:else if r.kind === 'key'}
                          <!-- svelte-ignore a11y_click_events_have_key_events -->
                          <span class="bound" class:lit role="presentation" onclick={() => (choose(r.index), readKey(r))}>
                            {#if reading === r.id}<span class="waiting">Press a key…</span>{:else}{#each String(r.value).split('+') as part, i}{#if i}<span class="plus">+</span>{/if}<KeyCap label={keyLabel(part)} />{/each}{/if}
                          </span>
                        {:else if r.kind === 'text'}
                          <span class="amount wide" class:lit>{r.value}</span>
                        {/if}
                      </Field>
                    {/if}
                </div>
              {/each}
            </section>
            <div class="end"></div>
          </div>
          {#if scroll}<Scrollbar top={scroll.top} size={scroll.size} onseek={seek} />{/if}
        </div>
      {:else}
        <div class="middle"><Spinner label="Asking Lodestar..." /></div>
      {/if}
    </Panel>
  </div>
  {/if}
</div>

<style>
  /* A character's current portrait thumbnail beside their per-character Retake row. */
  .thumb {
    display: block;
    width: calc(var(--u) * 40);
    height: calc(var(--u) * 40);
    border: 1px solid rgba(255, 255, 255, .22);
    box-sizing: border-box;
    overflow: hidden;
  }

  .thumb.pending {
    border-color: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .45);
  }

  .thumb.locked {
    border-color: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .4);
  }

  .portrait-actions {
    display: flex;
    align-items: center;
  }

  .portrait-gap {
    display: inline-flex;
    margin-left: calc(var(--u) * 10);
  }

  /* A key setting: the key's cap, or the word that the game waits for a press. */
  .bound {
    display: flex;
    align-items: center;
    justify-content: flex-end;
    min-width: calc(var(--u) * 140);
    cursor: pointer;
  }

  /* The plus between the caps of a combination, such as Shift + 5. */
  .plus {
    margin: 0 calc(var(--u) * 6);
    color: var(--ls-ice);
  }

  .waiting {
    font-size: var(--ls-text-small);
    letter-spacing: .06em;
    color: var(--ls-ice);
  }

  /* Fills the box the tab gives a page, as the game's settings page does: the shortcuts in a plate at the
     left, every setting in a plate beside it. */
  .lodestar {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .pages {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 380);
  }

  .options {
    display: flex;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--uf) * 28);
  }

  .lodestar :global(.panel) {
    flex: 1;
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  .rows {
    flex: 1;
    min-width: 0;
    min-height: 0;
    overflow: hidden;
    padding-bottom: calc(var(--u) * 12);
    box-sizing: border-box;
  }

  .page {
    position: relative;
    display: block;
    width: 100%;
    height: calc(var(--u) * 56);
    margin: 0;
    padding: 0;
    border: 0;
    font: inherit;
    letter-spacing: inherit;
    text-align: left;
    color: inherit;
    background: none;
    cursor: pointer;
  }

  /* The light on the chosen shortcut, as on the chosen row of a list. */
  .light {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .bar {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .page:hover .light {
    opacity: .5;
  }

  .selected .light,
  .selected:hover .light {
    opacity: 1;
  }

  /* The section the keys are in, in the list: its shortcut's light is dimmer. */
  .kept .light {
    opacity: .4;
  }

  .page :global(.row) {
    position: relative;
  }

  /* Every setting, in one list the page scrolls: it keeps the chosen one in view, glides to a section, and
     takes the wheel. */
  .window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .list {
    position: relative;
    flex: 1;
    min-width: 0;
    min-height: 0;
    overflow: hidden;
  }

  /* Settings and shortcuts fade out at an end that has more beyond it. */
  .above .list,
  .above .rows {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .below .list,
  .below .rows {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30));
  }

  .above.below .list,
  .above.below .rows {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 30), #000 calc(100% - var(--u) * 30), rgba(0, 0, 0, 0));
  }

  /* The active section page under its heading. */
  .block {
    position: relative;
    padding-top: calc(var(--u) * 10);
  }

  /* The section's heading: its icon, its name large, and how many settings it has. */
  .head {
    display: flex;
    align-items: center;
    padding: 0 var(--ls-s5) calc(var(--u) * 6);
  }

  .mark {
    display: flex;
    flex: none;
  }

  .name {
    min-width: 0;
    margin-left: calc(var(--u) * 16);
    overflow: hidden;
    font-size: var(--ls-text-heading);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .count {
    flex: none;
    margin-left: auto;
    padding-left: var(--ls-s4);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  /* Under the heading, a marked rule that runs out to the right. */
  .rule {
    position: relative;
    height: 1px;
    margin: 0 var(--ls-s5) calc(var(--u) * 8);
    background: var(--ls-rule-lead);
  }

  .gem {
    position: absolute;
    top: calc(var(--u) * -4);
    left: calc(var(--u) * -4);
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-near);
  }

  /* A part with no switch, among others in its section: its name over its first setting. */
  .heading {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 16) var(--ls-s5) calc(var(--u) * 6);
  }

  .title {
    min-width: 0;
    margin-left: calc(var(--u) * 12);
    overflow: hidden;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-gold-lit);
  }

  /* A setting is a little lower here than on its own, so more of them show at once. A name longer than its
     room goes on to a second line. */
  .list :global(.field) {
    min-height: calc(var(--u) * 52);
    padding-top: calc(var(--u) * 6);
    padding-bottom: calc(var(--u) * 6);
  }

  .list :global(.field .label) {
    overflow-wrap: break-word;
    word-break: break-word;
  }

  /* A part of Lodestar and its switch: the name is a little larger than a setting's. */
  .lead :global(.field .label) {
    font-size: calc(var(--u) * 21);
    font-weight: 500;
    color: var(--ls-ink);
  }

  /* What else can be set for that part, set in under its name. */
  .under :global(.field) {
    padding-left: calc(var(--u) * 86);
  }

  /* A slider's value, before it. */
  .amount {
    flex: none;
    width: calc(var(--u) * 64);
    margin-right: calc(var(--u) * 4);
    font-size: var(--ls-text-small);
    text-align: right;
    color: var(--ls-ink-2);
  }

  /* A number with its unit: as wide as it needs. */
  .amount.wide {
    width: auto;
    max-width: calc(var(--u) * 250);
    margin-right: calc(var(--u) * 14);
    overflow-wrap: break-word;
  }

  .amount.lit {
    color: var(--ls-ink);
  }

  .steps {
    display: flex;
    cursor: pointer;
  }

  /* A choice has more room here than on its own, for a theme's whole name. */
  .steps :global(.choice) {
    width: calc(var(--u) * 420);
  }

  .steps :global(.middle) {
    padding: 0 calc(var(--u) * 8);
  }

  /* Room below the last setting, for the knot at the plate's corner. */
  .end {
    height: calc(var(--u) * 40);
  }
</style>
