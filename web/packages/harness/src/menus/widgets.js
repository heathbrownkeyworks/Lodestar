// The plugin's side of the view `widgets` (src/surfaces/widgets, docs/contracts/widgets.md), for the harness.
// For every widget whose movie has a skin, the plugin stands in for the movie's functions the skin names, and
// sends the page the whole list of skinned widgets on 'widgets' as JSON whenever any of them changes; the view
// is shown while the list has one and hidden, with an empty text, while it has none. The page sends nothing.
// The scenario's data (shared/widgets.js says what a widget holds):
//   widgets    the widgets registered in the HUD movie
//   frameOn    false: the follower frame is off, so its room (still in zones) counts for nothing
//   zones      the last `layout` of every HUD-layer page: the column stands under the active effects' room
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   phases     what Fertility Mode's script sends its movie in turn as its cycle moves ('phase' event): for
//              the first widget, { text, icon, fill, color, color2 }
//   arrival    a widget the 'register' event adds
import { metersOf } from './shared/widgets.js';

export default {
  title: 'Widgets (skinned)',
  page: 'widgets',
  kind: 'hud',

  start(data, game) {
    const widgets = data.widgets ?? [];
    const zones = data.zones ?? [];
    const phases = data.phases ?? [];
    const frameOn = data.frameOn !== false; // the follower frame's switch
    const hud = { mode: data.hud?.mode ?? 'All', visible: data.hud?.visible !== false };
    let phase = Math.max(0, phases.findIndex((one) => one.text === widgets[0]?.text)); // the state the first widget is in
    let sent = null; // what the page has now

    // Send(): the list when it differs from what the page has.
    function send() {
      const meters = metersOf(widgets, zones, {}, hud, data.screen, frameOn).map((meter) => (hud.still ? { ...meter, still: true } : meter));
      if (!meters.length) {
        if (sent) game.hide('widgets');
        sent = '';
        return;
      }
      const text = JSON.stringify(meters);
      if (text === sent) return;
      sent = text;
      game.show('widgets', text);
    }

    // A call of the movie's that the skin names: the plugin's stand-in keeps it, and the list is sent.
    function call(at, changes) {
      if (!widgets[at]) return;
      Object.assign(widgets[at], changes);
      send();
    }

    // SkyUI's fadeTo: the plugin steps the alpha as the fade runs.
    function fade(at, to, ms = 600) {
      const from = widgets[at]?.alpha ?? 100;
      const steps = 6;
      for (let i = 1; i <= steps; i += 1) setTimeout(() => call(at, { alpha: from + ((to - from) * i) / steps }), (ms * i) / steps);
    }

    return {
      ready: send,

      events: [
        {
          id: 'phase',
          label: "Fertility Mode's cycle moves on (FMPatchWidgetUpdate)",
          run() {
            if (!phases.length) return;
            phase = (phase + 1) % phases.length;
            call(0, phases[phase]);
          },
        },
        { id: 'flash', label: 'The first widget flashes (startFlash)', run: () => call(0, { flash: (widgets[0]?.flash ?? 0) + 1 }) },
        { id: 'fill', label: 'The first widget fills a quarter more, and from empty once full (setPercent)', run: () => call(0, { fill: (widgets[0]?.fill ?? 0) >= 1 ? 0 : Math.min(1, (widgets[0]?.fill ?? 0) + 0.25) }) },
        { id: 'direction', label: 'The first widget fills from the other side (setFillDirection)', run: () => call(0, { direction: { right: 'left', left: 'both', both: 'right' }[String(widgets[0]?.direction ?? 'right').toLowerCase()] ?? 'right' }) },
        { id: 'fadeOut', label: 'The first widget fades to nothing (fadeTo 0)', run: () => fade(0, 0) },
        { id: 'fadeIn', label: 'The first widget fades back (fadeTo 100)', run: () => fade(0, 100) },
        {
          id: 'dialogue',
          label: 'Dialogue starts: the HUD enters "DialogueMode"',
          run() {
            hud.mode = 'DialogueMode';
            send();
          },
        },
        {
          id: 'dialogueEnds',
          label: 'Dialogue ends: the HUD is back in "All"',
          run() {
            hud.mode = 'All';
            send();
          },
        },
        {
          id: 'hudOff',
          label: 'The game stops drawing its HUD',
          run() {
            hud.visible = false;
            send();
          },
        },
        {
          id: 'still',
          label: 'The player stands still for 4 seconds (Stillness): the widgets fade with the compass',
          run() {
            hud.still = true;
            send();
          },
        },
        {
          id: 'moves',
          label: 'The player moves again: the widgets come back at once',
          run() {
            hud.still = false;
            send();
          },
        },
        {
          id: 'hudOn',
          label: 'The game draws its HUD again',
          run() {
            hud.visible = true;
            send();
          },
        },
        {
          id: 'register',
          label: 'Another skinned widget registers',
          run() {
            if (!data.arrival) return;
            widgets.push(structuredClone(data.arrival));
            send();
          },
        },
        {
          id: 'unload',
          label: 'Every widget goes (the mods are switched off)',
          run() {
            widgets.length = 0;
            send();
          },
        },
      ],
    };
  },
};
