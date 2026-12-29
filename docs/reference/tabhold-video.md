# TABHOLD video — outline and frame notes

Source: "I Rebuilt Skyrim's Tab Menu So You Can Make It Your Own | TABHOLD" by SethSaidThat Mods,
https://www.youtube.com/watch?v=nycNAW7TOEU (5:47, published 2026-11-18). Read on 2026-11-19 from the
video's own captions and from frames at 1080p.

This is a timestamped outline in my words, not the captions verbatim.

## What it is

A replacement for the Tab menu (the four-way hub: Skills, Items, Magic, Map, plus Quests and Wait) drawn as a
web page. It needs SKSE, Address Library and Magelight UI 1.6 or newer (or Prisma UI). It shares its look with
the same author's HUD mod, "HUD of the Hold".

## Outline

| Time | What is said or shown |
| --- | --- |
| 0:00 | Pitch: a Tab menu the player can lay out and theme. |
| 0:28 | Three layouts. Compact: a cross of four boxed entries with the lesser entries stacked above and below. Compass: four large words on a thin ring. Column: a left-aligned list. |
| 0:41 | Every widget can be dragged anywhere on screen. |
| 0:57 | Themes, eight in all: The Hold (default), Skyrim, Night Mother, Dwemer Brass, Elder Scroll, Frostfall, Sweetroll, Neon Arcana. A theme changes colour, type, frame ornament and the plate material (Elder Scroll uses parchment plates). |
| 1:46 | Sponsor read for the author's mod site. |
| 2:14 | Other look options: the ornament in the middle, how the lesser entries appear, menu size, text size, background dimming (dark, lighter, clear), 12 or 24 hour clock. |
| 2:56 | Widgets: level and progress to the next, the skills closest to levelling, followers with health, game time and date, tracked quest, active effects. |
| 3:32 | More widgets: the author's Warband mod (food, renown), reputation, bounty, gold and carry weight. |
| 3:54 | Quick menus: a grid of buttons that open the author's other mods' screens. |
| 4:08 | Beta release for supporters first. |
| 4:25 | Controller: d-pad and stick drive the menu. |
| 4:41 | The HUD mod shown in play, in the same visual language. |
| 5:03 | Opening speed was the hard part; no Papyrus scripts. |

## Frame notes

- **Hub (0:35):** the four main entries are boxed and bright; seven lesser entries are plain dimmed text. The
  screen is dimmed, not blurred. A hint bar sits at the bottom: change, tab, drag to move a widget, back.
- **Customize panel (0:35, 3:02):** a small panel with two tabs. Look has nine rows, each a left/right stepper:
  theme, layout, entries, middle, other entries, menu size, text size, background, clock. Widgets lists eleven
  widgets, each set to a corner or "placed by hand", plus a "move and resize widgets" mode.
- **Widgets (all frames):** small bracketed plates stacked in the screen corners: level and skills, followers
  and time top left; quest and effects bottom left; quick menus top right; gold, bounty, reputation and
  warband bottom right.
- **HUD (4:52):** a column of round follower portraits down the left edge, a compass strip at the top centre
  with the location name under it, vitals as thin bars bottom left with small stat icons, need icons bottom
  right.

## What matters for Lodestar

- It confirms that a UI-mode menu on Magelight opens fast enough to replace a vanilla menu, and that the
  author found open latency the hard part.
- The pattern is one hub plus many small data widgets. The widgets are the same kind of surface as our
  notification window: a plate fed by native data.
- Customising happens in the menu itself (steppers, drag to place), not in an MCM.
- Layout and theme are separate axes. Our theme kit covers the second; the first is a per-surface setting.
