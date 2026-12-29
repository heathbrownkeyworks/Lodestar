// The plugin's widgets surface (src/surfaces/widgets, docs/contracts/widgets.md), as the two stand-ins that
// share it see it: menus/widgets.js (the view `widgets`) and menus/widgetarrange.js (the view `widgetarrange`).
//
// A scenario's widgets are the SkyUI widgets registered in the HUD movie, as the plugin holds them:
//   script, movie   the widget's script and its movie (GetWidgetSource): its key is "<script>|<movie>"
//   skin            the skin for its movie, or left out for a widget Lodestar draws no skin for (its own Flash
//                   movie draws it): { name, kind: 'meter', icons: { "<n>" or "<a>-<b>": "<icon name>" } }
//   w, h            a skinned widget's box (the column's width, the meter's height); a Flash widget's movie
//                   bounds on the screen
//   x, y            a Flash widget's place as its mod set it (setPositionX, setPositionY)
//   place           { x, y }: the player's place for it, from Lodestar.json
//   alpha, modes    the mod's Alpha (0 to 100, as SkyUI's) and Modes (the HUD modes it is shown in; left out:
//                   every mode)
//   fill, color, color2, direction, flash, text, icon   what the movie's functions were last called with,
//                   as the skin's calls name them: fill 0 to 1, colours 0xRRGGBB or -1, icon the movie's number
// and the scenario's zones are the last `layout` of every HUD-layer page, as Core keeps them (captured from the
// pages by fixtures/build/widgets.mjs).
export const kGap = 8; // units between widgets in the column
const kColumnAbove = 'Vitals'; // the column stands above this part's room
const kBesideFrame = 'Follower frame'; // and, while this one has a room (its surface is on), 16 units past it

export const keyOf = (widget) => `${widget.script}|${widget.movie}`;

// A skin's icons: the icon name for the movie's number, or '' (ReadIcons).
export function iconFor(skin, number) {
  if (!Number.isInteger(number)) return '';
  for (const [range, name] of Object.entries(skin?.icons ?? {})) {
    const [from, to = from] = range.split('-').map(Number);
    if (number >= from && number <= to) return name;
  }
  return '';
}

// The zones that count: the follower frame's room is left out while the frame is off.
export const zonesShown = (zones, frameOn = true) => (frameOn ? zones : zones.filter((zone) => zone.name !== kBesideFrame));

const overlaps = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;

// Where each widget is now: the player's place (saved, or given in the arrange view and not yet saved), else a
// skinned one's place in the column and a Flash one's place as its mod set it. places: key -> { x, y } or
// null for "back to where it was before the player placed it" (a reset not yet saved). Returns
// [{ widget, key, x, y, placed }].
// The column (Places.cpp): left-aligned above the vitals' room, stacked upward 8 apart, in the
// order the widgets registered; one that would cover a part's room or a placed widget goes up past it, and none
// goes off the screen. With no room for the vitals it starts 56 in from the bottom left corner.
// While the follower frame is on, the column's left edge is 16 units past its right edge. The HUD page sends the
// frame's room whether the frame is on or not, so frameOn (the plugin's Followers::On) says whether it counts:
// off, the room is no obstacle and the column stands at the vitals' left edge.
export function placesOf(widgets, allZones, places = {}, screen = { w: (1080 * window.innerWidth) / window.innerHeight, h: 1080 }, frameOn = true) {
  const zones = zonesShown(allZones, frameOn);
  const above = zones.find((zone) => zone.name === kColumnAbove);
  const frame = zones.find((zone) => zone.name === kBesideFrame);
  const left = frame ? frame.x + frame.w + 16 : above ? above.x : 56;
  let bottom = above ? above.y - kGap : screen.h - 56;
  const all = widgets.map((widget) => {
    const key = keyOf(widget);
    const given = key in places ? places[key] : widget.place;
    if (given) return { widget, key, x: given.x, y: given.y, placed: true };
    return { widget, key, x: widget.x ?? 0, y: widget.y ?? 0, placed: false };
  });
  const placed = all.filter((at) => at.placed).map((at) => ({ x: at.x, y: at.y, w: at.widget.w, h: at.widget.h }));
  for (const at of all) {
    if (at.placed || !at.widget.skin) continue;
    const box = { x: left, y: bottom - at.widget.h, w: at.widget.w, h: at.widget.h };
    for (let blocker = true; blocker && box.y > 0; ) {
      blocker = [...zones, ...placed].find((other) => overlaps(box, other));
      if (blocker) box.y = blocker.y - kGap - box.h;
    }
    box.y = Math.max(0, Math.min(box.y, screen.h - box.h));
    Object.assign(at, { x: box.x, y: box.y });
    bottom = box.y - kGap;
  }
  return all;
}

// The HUD modes in force: shown when the widget's Modes name it, or name none.
const shownIn = (widget, mode, visible) => visible && (!Array.isArray(widget.modes) || widget.modes.includes(mode));

// What the view `widgets` is sent for one skinned widget at its place.
export function meterOf({ widget, key, x, y }, { mode = 'All', visible = true } = {}) {
  const number = (value, or) => (typeof value === 'number' && isFinite(value) ? value : or);
  return {
    key,
    kind: 'meter',
    name: widget.skin.name,
    x,
    y,
    w: widget.w,
    h: widget.h,
    alpha: Math.min(1, Math.max(0, number(widget.alpha, 100) / 100)),
    shown: shownIn(widget, mode, visible),
    fill: Math.min(1, Math.max(0, number(widget.fill, 0))),
    color: number(widget.color, -1),
    color2: number(widget.color2, -1),
    direction: String(widget.direction ?? 'right').toLowerCase(),
    flash: number(widget.flash, 0),
    text: String(widget.text ?? ''),
    icon: iconFor(widget.skin, widget.icon),
  };
}

// The `widgets` message: every skinned widget at its place.
export const metersOf = (widgets, zones, places, hud, screen, frameOn = true) => placesOf(widgets, zones, places, screen, frameOn).filter((at) => at.widget.skin).map((at) => meterOf(at, hud));
