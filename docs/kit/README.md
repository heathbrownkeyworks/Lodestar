# The Lodestar kit

Lodestar's controls and themes as drop-in web components, for any Skyrim mod whose in-game page is plain HTML and
JavaScript on Magelight UI. A page adds one script and one stylesheet and then writes tags: `<ls-toggle>`,
`<ls-slider>`, `<ls-panel>`. The controls are built from the same code as Lodestar's own menus, so they look and
behave alike, and they follow the theme the player picked in Lodestar.

The kit does not need Lodestar installed. Each mod ships its own copy of the kit in its own Magelight folder and
loads that copy, never Lodestar's. Without Lodestar the page uses the mod's own theme choice (see Themes). The
design is `docs/design/09-shared-controls.md`.

Licence: not decided yet (see the last section).

## Getting the kit

The kit is built from this repository. From `web/`: `npm install`, then `npm run kit`. The result is in
`web/packages/kit/dist/`:

- `lodestar-kit/` is what a mod copies: `lodestar-ui.js`, `lodestar-ui.css` and `icons/corner.png`. The Jost
  typeface is inside the stylesheet, so there is no font folder. Both files start with a comment naming the kit's
  version (`/* Lodestar kit 0.1.0 */`); a mod updates its copy when it wants newer controls or themes.
- `lodestar-kit-art/icons/` is all of Lodestar's painted icons (316 files, about 10 MB). It is a store to pick
  from, not something to ship whole.

## Adding the kit to a page

Copy `lodestar-kit/` into your mod's Magelight folder, beside your page, and load it:

```html
<link rel="stylesheet" href="lodestar-kit/lodestar-ui.css">
<script type="module" src="lodestar-kit/lodestar-ui.js"></script>
```

Loading the script defines every `ls-*` tag. The tags can be in the page's markup or made from script
(`document.createElement('ls-toggle')`), and a property set on an element before the script has loaded is kept
and applied when it does.

**Painted icons.** Any tag with an `art` attribute (and the `art` field of a list item, a tab, a dialog button, a
hint bar stat) names a painted icon: `art="gold"` draws `icons/gold.png`. The names are in
`web/packages/ui/src/art.js`. Copy only the files your page names from `lodestar-kit-art/icons/` into
`lodestar-kit/icons/`, beside `corner.png`. The kit looks for `icons/` next to `lodestar-ui.js`, wherever the page
is. A name with no file draws a broken image. Line icons (`icon="search"`, `<ls-icon name="...">`) are in the
script and need no files; their names are the keys of `web/packages/ui/src/icons.js`.

**Your page's CSS.** The elements use no shadow DOM, so a broad rule of yours (`button { ... }`, `p { ... }`) can
reach inside a control. Scope your rules. Each tag has a default `display` (a row, a panel and a field are blocks;
a toggle, a button and a choice sit in a line), and draws in Lodestar's typeface whatever your page's font is.

## How a page talks to a control

**In.** Attributes, or properties of the same name. A hyphenated attribute is camelCase as a property
(`row-height` is `rowHeight`, `art-size` is `artSize`). A property set by script wins over the attribute.

- Text, as it is. Numbers: `value="40"`; as a property, a number.
- Lists and objects (`options`, `tabs`, `items`, `buttons`, `hints`, `keys`): JSON in the attribute, or the
  array or object itself as a property. Use a property when you build them in script, and for options whose
  values are numbers (an attribute's text is always a string).
- Booleans are on by presence: `<ls-toggle checked>`. To turn one off, remove the attribute or set the property to
  `false`. Writing `disabled="false"` still disables.
- A Boolean whose default is on takes `="false"` to turn it off: `lift="false"` on `<ls-panel>`, `open="false"`
  on `<ls-dialog>` and `<ls-toast>`. Any other value, or the bare attribute, is on, and leaving the attribute out
  leaves the control's own default.
- `heading` is the attribute and property where the control's own name for it is `title`: `<ls-panel
  heading="Orders">`, and the same on `ls-dialog`, `ls-tooltip` and `ls-empty`. `title` is a global HTML attribute,
  and a browser shows its text as its own tooltip, so the kit does not use it. (`<ls-title>` takes `name`.)
- `selected` means three things, by tag. On most controls it is a Boolean: the selected ring is drawn on it, as on
  Lodestar's own pages, where the page moves the ring with its own keys. On `ls-tab-bar` it is the chosen tab's
  `id` (text). On `ls-list` and `ls-dialog` it is an index (number: the chosen row, the lit button).
- Values the control changes (`checked` on a toggle, `value` on a slider, choice, segmented and text entry,
  `selected` on a tab bar, list and dialog, `open` on a toast) are written back to the attribute, so an element
  taken off the page and put back keeps them.

**Out.** A bubbling event on the element, named in the tables below, with its data in `event.detail`.

```js
document.querySelector('#compass').addEventListener('change', (event) => save(event.detail.checked));
```

`select` on `ls-list`, `ls-tab-bar` and `ls-dialog` is raised whenever the chosen row, tab or button changes,
also when your page sets `selected` itself.

**Methods.** Where a page drives a control with its own keys: `flip()`, `nudge(-1 | 1)` and the like, in the
tables.

**Content elements.** `ls-panel`, `ls-dialog`, `ls-field`, `ls-tooltip`, `ls-empty` and `ls-scroll-area` hold
your own markup:

```html
<ls-panel heading="Orders" kicker="Horde">
  <p>Hold</p>
</ls-panel>
```

Children that are in the element when it is first drawn are moved into its body. Content you add later goes
through `el.body`, never straight onto the element, which would land beside the panel's plate and not in it:
`panel.body.append(row)`. `el.body` is always the one box that holds the content, even before the element has
drawn or while a dialog is closed.

**Events from inside content elements.** The kit's events bubble, so an event from a control in a content
element's body reaches a listener on the content element under the same name: an `ls-button` in a dialog's body
raises `pick` (with `{}`), and a listener for the dialog's own `pick` hears it too; an `ls-list` in it raises
`select`. Your own `<input>` raises a native `select`, with no `detail`, when its text is selected. A listener on
a content element that means the element's own event checks where it came from:

```js
dialog.addEventListener('pick', (event) => {
  if (event.target !== dialog) return;  // a control in the body, not one of the dialog's buttons
  answer(event.detail.index);
});
```

## The tags

Every tag also takes the page's `id`, `class`, `style` and `hidden`.

### Controls

| Tag | Attributes | Events | Methods and properties |
|---|---|---|---|
| `ls-toggle` | `checked`, `selected`, `disabled`, `label` | `change` `{ checked }` | `flip()` |
| `ls-slider` | `value`, `min` (0), `max` (100), `step` (1), `ticks` (0, no marks), `selected`, `disabled`, `label` | `change` `{ value }` | `nudge(-1 \| 1)` |
| `ls-button` | `label`, `icon`, `art`, `kind` (`action`, `ghost`, `danger`), `selected`, `disabled`, `show` | `pick`; `enter` when the pointer comes onto it | none |
| `ls-choice` | `options`, `value`, `selected`, `disabled`, `label` | `change` `{ value }` | `nudge(-1 \| 1)` |
| `ls-segmented` | `options`, `value`, `selected`, `disabled`, `label` | `change` `{ value }` | `nudge(-1 \| 1)` |
| `ls-text-entry` | `value`, `label`, `most` (longest text, 0 for no limit), `select` (start with the text selected), `readonly` | `input` `{ value }` | none |
| `ls-field` | `label`, `note`, `art`, `selected`, `disabled`; its content is the control | `enter` on every pointer move over it | none |
| `ls-theme-select` | none to set; `value` mirrors the shared theme (see Themes) | `change` `{ theme }` | none |

`label` on a toggle, slider, choice and segmented is the name a screen reader says; it is not drawn. A toggle's
words are fixed (Off, On). `show` on a button (`hover`, `press`) draws it in that state for good; it is for
Lodestar's design sheet only, and a page leaves it out.

`options` of a choice or a segmented are labels (`["Low","High"]`) or `{ value, label }`
(`[{"value":"close","label":"Close"}]`). `value` is the chosen option's value.

`ls-text-entry` takes keyboard focus when it is added to the page, and keeps it while it is there (focused again
if it loses it); the page lets the keys go by removing it. Add it when the player is to type, and remove it on
Enter or Escape, which are yours to catch (`el.addEventListener('keydown', ...)`). `el.value` is the text.

`ls-field` is one setting: its name at the left and whatever you write inside it at the right. Its `enter` is
raised on every move of the pointer over it, not once, so a page that has the mouse choose sets `selected` there
and lets repeats change nothing.

```html
<ls-field label="Compass" note="At the top of the screen"><ls-toggle label="Show"></ls-toggle></ls-field>
```

### Structure

| Tag | Attributes | Events | Methods and properties |
|---|---|---|---|
| `ls-panel` | `heading`, `kicker`, `art`, `tone` (`plate`, `deep`, `bare`), `lift` (on), `flush` | none | `body` |
| `ls-title` | `name`, `art` | none | none |
| `ls-tab-bar` | `tabs` `[{ id, label, icon, art, count, disabled }]`, `selected` (a tab's id), `size` (`large`, `small`), `stacked`, `tight`, `align` (`center`, `start`), `keys`, `pad`, `device` | `select` `{ id }` | none |
| `ls-list` | `items`, `selected` (index), `row-height` (56), `label`, `filterable` | `select` `{ index, item }`, `pick` `{ index, item }` | `act(action)`, `clearFilter()` |
| `ls-row` | `label`, `sub`, `value`, `icon`, `art`, `art-size` (44), `mark`, `note`, `selected`, `dim`, `equipped`, `tone` (`warm`, `loss`, `gain`, `ice`), `badges`, `stats`, `find` | none | none |
| `ls-scroll-area` | `step` (90) | none | `body`, `scroll(by)`, `scrolls()`, `toTop()` |
| `ls-rule` | `mark` (the diamond at its middle), `soft` | none | none |
| `ls-empty` | `icon`, `art`, `heading`, `note`; its content stands under the words | none | `body` |

- `ls-tab-bar`: `keys` and `pad` are what is printed at the two ends (`["Q","E"]`, `["LB","RB"]`).
- `ls-list` draws only the rows in its window, so a thousand cost what twenty do. `items` are `ls-row`'s fields
  (`{ label, sub, value, icon, ... }`), set as a property or JSON. **A list has no height of its own**: give it
  one (`style="height: 360px"`), or put it in a column it fills, such as a panel's body. `filterable` adds a
  filter field (see keys). `act(action)` moves the chosen row for your own keys: `'up'`, `'down'`, `'pageUp'`,
  `'pageDown'`, `'first'`, `'last'`. `clearFilter()` clears the typed filter and is true when there was one: call
  it on Escape.
- `ls-row`: `mark` is a line-icon name for a state the row is in, at its far left (`check` for worn, `marker`
  for tracked). `badges` is a list of painted marks after the name (`["stolen","enchanted"]`). `stats` is a list
  of columns at the right: `[{ art, value, tone }]`.
- `ls-scroll-area` also needs a height. `scroll(1)` or `scroll(-1)` moves it a step for your own keys and is true
  when it moved. **This replaces the browser's own `Element.scroll()` on that element**: `el.scroll(by)` takes a
  step, not a position. For ordinary scrolling by script use `scrollTop`. `scrolls()` is true while the content is
  taller than the window; `toTop()` goes back to the start. The wheel scrolls it by itself.
- `ls-empty` shows what a list or panel says when it has nothing. Put a button inside it when there is something
  to do about it.

### Values

| Tag | Attributes | Events | Methods and properties |
|---|---|---|---|
| `ls-meter` | `value`, `max` (100), `tone`, `label`, `text`, `art`, `centered`, `was`, `end`, `slim` | none | none |
| `ls-ring-gauge` | `value`, `max` (100), `label`, `text`, `tone`, `size` (64) | none | none |
| `ls-pips` | `value`, `max` (5), `tone`, `label` | none | none |
| `ls-tag` | `label`, `icon`, `art`, `tone` (`plain`, `ice`, `warm`, `loss`, `gain`) | none | none |
| `ls-chip` | `label`, `icon`, `tone` (as a tag's), `selected` | none | none |

`tone` on a meter, ring gauge and pips is `ice` (the default), `health`, `magicka`, `stamina`, `warm` or `loss`.
`ls-meter`: `text` is the amount in words above the bar and `label` what it measures; `was` is the value a moment
ago, which leaves the part just lost paler behind the fill; `end` fills from the right; `slim` is a thin bar with no
notches. `ls-ring-gauge`: `text` stands at its middle and `label` under it; `size` is its width in screen units.
`ls-pips`: `label` is for a screen reader and is not drawn.

### Overlays and hints

| Tag | Attributes | Events | Methods and properties |
|---|---|---|---|
| `ls-dialog` | `open` (on), `heading`, `kicker`, `icon`, `art`, `buttons`, `selected` (index, 0), `width` (620), `inline` | `pick` `{ index, button }`, `select` `{ index }` | `body` |
| `ls-tooltip` | `text`, `heading`, `art`, `place` (`top`, `bottom`, `right`), `show`; its content is what the tip is about | none | `body` |
| `ls-toast` | `text`, `tone` (`plain`, `gain`, `loss`), `open` (on), `duration` (3000, ms) | `close` | none |
| `ls-hint-bar` | `hints`, `keys`, `device`, `stats` | `pick` `{ index, hint }` | none |
| `ls-hint` | `action`, `label`, `keys`, `pad`, `device`, `live` | `pick` | none |
| `ls-key-cap` | `label`, `pad` | none | none |
| `ls-icon` | `name`, `size` (24) | none | none |

- `ls-dialog` rises over the whole page, dimming it. `inline` draws it where it stands instead. `buttons` are
  labels or `{ label, kind, icon, art }`, left to right. `selected` is the lit button; `select` is raised when it
  changes. `pick`'s `button` is the entry you gave. The dialog does not decide what Left and Right do: your page
  sets `selected` from its own keys. Put your content inside it, and `open="false"` or `el.open = false` closes it.
- `ls-tooltip`: the pointer on the content brings the tip up; `show` brings it up for your keys or pad.
- `ls-toast` is up as soon as it is added, and closes itself after `duration`. `el.open` is then `false`, and
  `close` is raised, so a page that adds one per message removes it there. `el.open = true` shows it again. It
  shows plain text.
- `ls-hint-bar` is the bar at the foot of a page. `hints` are `[{ action, label }]`; `action` is a menu action
  (`accept`, `cancel`, `secondary`, `tertiary`, `previousTab`, `nextTab`, `pageUp`, `pageDown`, `up`, `down`,
  `left`, `right`) or a list of them (`["up","down"]`); a hint may give its own `keys: ["F5"]` or `pad: ["LT"]`; a
  hint with `live: true` can be clicked and raises `pick`. `stats` are `[{ art, text }]` at the left end. The kit
  has no menu shell to tell it the player's keys, so `keys` is `{ accept: ["KeyE"] }` (key codes) over the game's
  default menu keys, which stand for any action you leave out. `device` is `auto` (the device last used), `keys`
  or `pad`.
- `ls-hint` is one hint on its own, with the same fields; its `keys` is either that object or the keys to print
  (`["F5"]`). `ls-key-cap` is a key as printed (`E`, `Tab`) or, with `pad`, a control of the pad (`A`, `LB`,
  `dpad`).

## Focus and keys

Lodestar's own pages move a selected ring with their own keys and set `selected` on a control. A mod's page can
do the same, or move real focus (Tab, or Magelight's `pad.attachNavigation`) and let each control take its own
keys. Both draw the same ring. Controls take focus, and a focused one answers these keys and keeps them from
the page (your `keydown` listeners on a parent do not hear them):

| Control | While it has focus |
|---|---|
| `ls-toggle` | Enter or Space flips it. |
| `ls-slider` | Left and Right nudge it by `step`. |
| `ls-choice`, `ls-segmented`, `ls-theme-select` | Left and Right step to the previous and next option. The whole control is one Tab stop. A disabled one, or a theme select locked to Lodestar's theme, takes none. |
| `ls-button`, `ls-hint` (with `live`), a live hint in `ls-hint-bar` | Enter or Space presses it. |
| `ls-tab-bar` | Enter or Space chooses the focused tab. Left and Right choose the tab beside it, skipping disabled ones, and move focus there. |
| `ls-dialog` | Enter or Space presses the focused dialog button. Buttons you put in the dialog's own content are yours and are not touched. |
| `ls-list` | Up and Down move the chosen row. Enter picks it. With `filterable`: `/` starts the filter, letters narrow the rows to those whose label holds every word typed, and Enter ends the typing. Escape is yours: call `clearFilter()`. |
| `ls-text-entry` | Every key goes to the text, except Enter, Escape, Tab, Up and Down, which reach your page. |

Controls with no entry take no keys: `ls-field`, `ls-row`, `ls-panel`, `ls-meter` and the other displays. The wheel
scrolls an `ls-scroll-area`; for keys call its `scroll(by)`.

**Up and Down are the page's** everywhere except `ls-list`, so your own up and down can walk through the controls
(setting `selected`, or calling `.focus()`) with a slider or a toggle under the ring. A control has no way to know
which one is next. Escape is always yours.

One press of Enter or Space acts once, even in browsers that also click a button on the key's release.

## Themes

A page's theme is `data-theme` on `<html>`, and the kit's stylesheet has a block for each theme. The themes are
`skyrim`, the default, named "Lodestar" (no attribute needed), and three in black glass with no corner knots or
diamonds: `regal`, "Regal" (ivory ink, headings in Cinzel capitals, rules and round studs), `obsidian`, "Obsidian"
(strict monochrome, hairline plates with ticks at their corners) and `frost`, "Frost" (a faint cool tint, an open
frame of lines lit from the top left). The list the kit knows is
the one in `src/core/Theme.cpp` (`kThemes`) when the kit was built.

Set it with one function the kit puts on `window`:

```js
lodestarTheme(id, { fromLodestar, scale })   // true when the kit knows the theme, false (and nothing changes) when not
```

- `id` is a theme id. `fromLodestar: true` says the id came from Lodestar's message: any theme dropdown then locks.
  Leave it out (or false) for the mod's own choice.
- `scale` is Lodestar's UI scale, set as `--ls-scale` on `<html>`. Using it is up to your page: the kit's
  controls draw at that size, and your own CSS can read it.

**`<ls-theme-select>`** is the dropdown, a stepped choice of the kit's themes (not a native select, which the
game's browser draws poorly). It behaves in three ways:

- **Without Lodestar** it works as a normal dropdown. The player steps it, the theme applies at once, and the
  element raises `change` with `{ theme }`. The mod saves that id in its own settings.
- **With Lodestar installed**, after your page has called `lodestarTheme(id, { fromLodestar: true })`, the
  dropdown reads "Follows Lodestar" and is locked, so there is one place to change the theme.
- **While the kit has one theme** the dropdown hides itself. Add it now; it appears when there is a choice.

Its `value` attribute and property are a read-only mirror of the shared theme, kept up to date for you to read. Do
not write it: a `value=` in your markup is replaced. **A mod restores its saved choice by calling
`lodestarTheme(savedId)` when its page starts**, not by setting the select. Several selects on one page stay in
step, and so does a select made after the call.

A mod's start-up, then:

```js
lodestarTheme(settings.theme ?? 'skyrim');                                  // the mod's own choice
document.querySelector('ls-theme-select').addEventListener('change', (event) => {
  settings.theme = event.detail.theme;                                      // save it your own way
});
// ...and when Lodestar's message arrives (below): lodestarTheme(id, { fromLodestar: true, scale });
```

A theme id the page's copy of the kit does not know (Lodestar is newer than the copy) is ignored, and the page
stays on its own choice.

## Telling the page Lodestar's theme

`api/LodestarAPI.h` is the whole public interface for other SKSE plugins. Copy it into your project: it needs only
`<cstdint>`, and no Lodestar or CommonLibSSE header. Lodestar sends a `LodestarAPI::kThemeMessage` message to every
plugin that listens to it, once at `kDataLoaded` and again whenever the player changes the theme or the UI scale
in Lodestar's settings. The data is `LodestarAPI::ThemeMessage { version, theme[32], scale }`: a version
(`kThemeMessageVersion`, now 1), the theme's id as a null-terminated string, and the scale (1.0 is the size the
themes are drawn at). The data lives only for the call, so copy it. If Lodestar is not installed no message comes,
and the mod needs no other check.

The message only grows: a later version adds fields after `scale` and raises `version`, and the fields above keep
their offsets and meaning. So accept a message at least as long as the struct you were built with
(`dataLen >= sizeof(ThemeMessage)`) whose `version` is 1 or more, and read the fields you know. A plugin built
today keeps working with a newer Lodestar.

Register once, in your plugin load. SKSE keeps one listener per plugin and sender:

```cpp
SKSE::GetMessagingInterface()->RegisterListener("Lodestar", OnLodestar);
```

A listener that keeps the theme and hands it to the page:

```cpp
#include <cstring>
#include <format>
#include <string>

#include "LodestarAPI.h"
#include "MagelightUI_API.h"

// g_api is your Magelight API, a const MAGELIGHT_API::MagelightApi1* (or a later version) from
// MAGELIGHT_API::RequestApi(); g_view is the view your page is in.
static std::string g_theme;      // empty until Lodestar speaks
static float       g_scale = 1.0f;

void PushThemeToPage();

void OnLodestar(SKSE::MessagingInterface::Message* a_message)
{
    if (a_message->type != LodestarAPI::kThemeMessage || a_message->dataLen < sizeof(LodestarAPI::ThemeMessage)) return;
    const auto& m = *static_cast<const LodestarAPI::ThemeMessage*>(a_message->data);
    if (m.version < 1) return;
    g_theme.assign(m.theme, strnlen(m.theme, sizeof m.theme));
    g_scale = m.scale;
    PushThemeToPage();
}

void PushThemeToPage()  // also call it when your view's DOM is ready: the message may come first
{
    if (g_theme.empty() || !g_view) return;
    const auto js = std::format("lodestarTheme('{}', {{ fromLodestar: true, scale: {} }})", g_theme, g_scale);
    g_api->InvokeJS(g_view, js.c_str());
}
```

Magelight's calls may be made from any thread (the threading note at the top of `MagelightUI_API.h`), and a call
sent before the page's DOM is ready is queued and lands once it is. So the call from the listener is enough when
the view already exists; running `PushThemeToPage` again on Magelight's `ViewDomReady` event is a safety net, for
a view made after the message or a page loaded again. If the kit's script has not run when a call lands,
`lodestarTheme` is undefined there and Magelight logs the script's error; the `ViewDomReady` call sends the theme
again. Theme ids are plain lowercase words, so they need no escaping in the script.

## Parts, for theme authors

A theme may reshape a control's pieces, not only its colours. Svelte hashes the components' own class names, so a
theme cannot rely on them. Each piece a theme may reshape carries a stable name, `data-part="<name>"`, and
these names are a fixed contract: a copy of the kit on a player's disk does not change under a theme written
for another copy.

| Tag | Parts |
|---|---|
| `ls-toggle` | `track` (the groove), `lit` (the lit fill along it), `knob` (the stone), `gem` (the stone's inside), `word` (Off or On) |
| `ls-slider` | `track`, `fill` (the lit part), `tick` (a mark along it), `thumb` (the cut stone) |
| `ls-panel` | `frame` (the plate), `head`, `corner` (two), `crown` and `foot` (the lines a theme may draw in the corners' place; hidden in the default theme), `body`, `content` |
| `ls-dialog` | `frame`, `corner` (four), `crown`, `foot`, `body`, `content` |
| `ls-button` | `frame`, `label` |
| `ls-meter` | `track`, `fill` |
| `ls-tab-bar` | `tab`, `underline` (the line that slides under the chosen one) |
| `ls-row` | `mark` (the state icon at the row's far left), `label`, `sub`, `value` |
| `ls-segmented` | `frame`, `segment` (one choice), `word` |
| `ls-toast` | `frame`, `mark` (the lit diamond at its left), `text` |
| `ls-chip` | `frame`, `label` |
| `ls-pips` | `pip` |
| `ls-ring-gauge` | `face` (the dial), `track`, `band` (the softer, wider band), `arc`, `tip` (the mark at the arc's end), `text`, `label` |
| `ls-field`, `ls-tooltip`, `ls-empty`, `ls-scroll-area` | `content` |

`content` is the box that holds your own markup; do not restyle it into something that is not a box. The groove a
fill runs in is `track` on every tag that has one. A tag not in the table has no named parts yet.

Scope a theme rule by tag (or by a class of yours), always. Generic names repeat across components and nest: a
`frame` is the plate of a panel and of a button, and a button inside a panel's content is a `frame` inside a
`frame`. A rule on `[data-part="frame"]` alone reaches every one.

```css
html[data-theme="stone"] ls-toggle [data-part="knob"] { border-radius: 2px; }
html[data-theme="stone"] ls-panel > [data-part="frame"] { border-width: 2px; }  /* the panel's own plate, not a nested one */
```

## Ultralight 2.0 `HTMLMediaElement` shim (TODO)

Ultralight 2.0 (WebKit 615) omits `globalThis.HTMLMediaElement`, which Svelte 5 reads inside its non-delegated
`event()` helper (`dom instanceof HTMLMediaElement`). Without a shim, mounting `<ls-button>`, `<ls-dialog>`,
`<ls-tooltip>`, `<ls-text-entry>`, `<ls-list>`, and `<ls-scroll-area>` throws
`ReferenceError: Can't find variable: HTMLMediaElement` in-game (seen during Horde integration on Magelight
1.12.5) and leaves those elements empty/unclickable.

- **Upstream fix (TODO):** Add `globalThis.HTMLMediaElement ??= class HTMLMediaElement {};` at the top of
  `web/packages/kit/src/elements.js`, then rebuild and re-vendor `lodestar-kit` before Tailor and Romantasy
  adopt it (Lodestar's own standalone views already include this shim in their `main.js` entries).
- **Temporary consumer workaround:** Define `globalThis.HTMLMediaElement` in an inline `<script>` before
  loading `lodestar-ui.js` (as Horde's `view/index.html` currently does).

## Licence

Lodestar (including the kit's code) is distributed under `GPL-3.0-or-later` with the additional permissions in [EXCEPTIONS.md](../../EXCEPTIONS.md); see [LICENSE](../../LICENSE) and [LICENSING.md](../../LICENSING.md). The standalone SKSE messaging header `api/LodestarAPI.h` is separately licensed under the MIT License ([licenses/LodestarAPI-MIT.txt](../../licenses/LodestarAPI-MIT.txt)). The bundled Jost typeface is licensed under SIL OFL 1.1 (`fonts/OFL-1.1.txt`), whose licence text must accompany redistributed copies.
