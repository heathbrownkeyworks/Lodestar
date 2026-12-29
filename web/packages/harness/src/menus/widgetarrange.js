// The plugin's side of the view `widgetarrange` (src/surfaces/widgets/Arrange.cpp, docs/contracts/widgets.md),
// for the harness: where the player drags Lodestar's HUD parts and mods' widgets to new places. Opened from the
// Lodestar Settings page's General page (system|lodestar|arrange), over the game, which is paused under it.
// The page is shown with the screen, Lodestar's parts (every `layout`, at the player's places), every widget
// registered and the skinned ones as they look. From the page on 'menu':
//   place|<key>|<x>|<y>   a widget (by its key) or a part (by its name) put down, already on the grid and clear
//                         of what it must keep clear of (a widget: every part and widget; a part: the widgets and
//                         the crosshair): kept for this time the view is up, not yet saved, and the state is sent
//                         again
//   reset|<key>           back to the column (skinned), the mod's own place (Flash) or where its page puts it (a
//                         part), not yet saved
//   resetall              every one back so, not yet saved
//   done                  every place is written to Lodestar.json and applied, and the view closes
//   cancel                the places given here are dropped, and the view closes
// The scenario's data, as menus/widgets.js has it (shared/widgets.js says what a widget holds):
//   screen     { w, h }: the screen in units, which the zones were measured on
//   zones      the last `layout` of every HUD-layer page: where each page puts its parts
//   parts      { name: { x, y } }: the parts' places from Lodestar.json (section "arrange"); left out, none
//   widgets    the widgets registered in the HUD movie, skinned or not
//   hud        { visible, mode }
import { keyOf, metersOf, placesOf, zonesShown } from './shared/widgets.js';

const kGrid = 8;

export default {
  title: 'Arrange HUD and widgets',
  page: 'widgetarrange',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const widgets = data.widgets ?? [];
    const frameOn = data.frameOn !== false; // the follower frame's switch: off, its room is not an obstacle or a zone
    const zones = zonesShown(data.zones ?? [], frameOn);
    const saved = { ...(data.parts ?? {}) }; // name -> { x, y }: the parts' kept places
    let moved = {}; // name -> { x, y }, or null for a reset: the parts' places given since the view opened
    const screen = data.screen ?? { w: Math.round((1080 * window.innerWidth) / window.innerHeight), h: 1080 };
    const hud = { mode: data.hud?.mode ?? 'All', visible: data.hud?.visible !== false };
    let given = {}; // key -> { x, y }, or null for a reset: the places given since the view opened, not yet saved

    // Name: the skin's name, else the widget's script name.
    const nameOf = (widget) => widget.skin?.name ?? widget.script;

    // Every part where it stands now (Places.cpp, Moved): at the player's place, else where its page puts it. The
    // crosshair stays.
    const fixed = (zone) => zone.name === 'Crosshair';
    const parts = () =>
      zones.map((zone) => {
        const place = zone.name in moved ? moved[zone.name] : saved[zone.name];
        return place && !fixed(zone) ? { ...zone, x: place.x, y: place.y, placed: true, fixed: false } : { ...zone, placed: false, fixed: fixed(zone) };
      });

    function state() {
      const now = parts();
      return {
        screen,
        zones: now,
        widgets: placesOf(widgets, now, given, screen).map(({ widget, key, x, y, placed }) => ({
          key,
          name: nameOf(widget),
          skinned: !!widget.skin,
          x,
          y,
          w: widget.w,
          h: widget.h,
          placed,
        })),
        // Every one shown, so the page can draw them while the game's HUD is down.
        preview: metersOf(widgets, now, given, hud, screen).map((meter) => ({ ...meter, shown: true })),
      };
    }

    // What the page promises of a place: on the grid, on the screen, clear of every part and every other widget.
    // The plugin trusts the page; the harness says when the promise is broken.
    function check(key, x, y) {
      const widget = widgets.find((w) => keyOf(w) === key);
      const zone = zones.find((z) => z.name === key);
      if (!widget && !zone) return `nothing called "${key}"`;
      if (zone && fixed(zone)) return 'the crosshair is not moved';
      const box = { x, y, w: (widget ?? zone).w, h: (widget ?? zone).h };
      const over = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
      if (x % kGrid || y % kGrid) return `${x}, ${y} is not on the ${kGrid}-unit grid`;
      if (x < 0 || y < 0 || x + box.w > screen.w || y + box.h > screen.h) return 'it is off the screen';
      const now = state();
      // A part may stand over another part, but not over the crosshair.
      const part = now.zones.find((other) => other.name !== key && (!zone || other.fixed) && over(box, other));
      if (part) return `it is over ${part.name}`;
      const other = now.widgets.find((w) => w.key !== key && over(box, w));
      if (other) return `it is over ${other.name}`;
      return '';
    }

    const isPart = (key) => zones.some((zone) => zone.name === key);

    return {
      state,

      onPage(text) {
        // A widget's key holds a bar of its own ("<script>|<movie>"), a part's name none: the message is read
        // from its ends.
        const what = text.slice(0, Math.max(0, text.indexOf('|')));
        const parts = text.split('|');
        const key = what === 'place' ? parts.slice(1, -2).join('|') : parts.slice(1).join('|');
        if (what === 'place' && key && parts.length >= 4) {
          const [x, y] = parts.slice(-2).map(Number);
          if (!Number.isFinite(x) || !Number.isFinite(y)) return game.note(`a place that is no place: ${text}`);
          const wrong = check(key, x, y);
          if (wrong) game.note(`the page put ${key} where it promised not to: ${wrong}`);
          if (isPart(key)) moved[key] = { x, y };
          else given[key] = { x, y };
          game.note(`${key} put down at ${x}, ${y} (not saved yet)`);
          game.update(state());
        } else if (what === 'reset' && key) {
          if (isPart(key)) {
            moved[key] = null;
            game.note(`${key} goes back to where its page puts it (not saved yet)`);
          } else {
            given[key] = null;
            game.note(`${key} goes back to ${widgets.find((w) => keyOf(w) === key)?.skin ? 'the column' : "its mod's place"} (not saved yet)`);
          }
          game.update(state());
        } else if (text === 'resetall') {
          for (const widget of widgets) given[keyOf(widget)] = null;
          for (const zone of zones) moved[zone.name] = null;
          game.note('every part and widget goes back (not saved yet)');
          game.update(state());
        } else if (text === 'done') {
          const count = Object.keys(given).length;
          const partCount = Object.keys(moved).length;
          for (const widget of widgets) {
            const key = keyOf(widget);
            if (key in given) widget.place = given[key] ?? undefined;
          }
          for (const [name, place] of Object.entries(moved)) {
            if (place) saved[name] = place;
            else delete saved[name];
          }
          game.note(`Lodestar.json keeps the widgets' places (${count} changed) and the parts' (${partCount} changed), each by its nearest corner, and they are applied`);
          game.close();
        } else if (text === 'cancel') {
          game.note('the places given here are dropped');
          game.close();
        } else {
          game.note(`not understood: ${text}`);
        }
      },

      closed() {
        given = {};
        moved = {};
      },
    };
  },
};
