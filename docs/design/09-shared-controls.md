# Lodestar's controls for other mods

2026-11-26. Goal: other mods should be able to draw with Lodestar's look, so that Lodestar's theme
and controls can spread past Lodestar itself. The first mods to move over are Horde, Romantasy and Tailor, in that
order. This document covers the first of three projects:

1. **Shared controls and the theme message** (this document): any mod's Magelight page can use Lodestar's controls
   and themes, and follows the theme the player picked in Lodestar.
2. **Native MCM entries** (a later design): a mod registers settings pages that Lodestar draws itself, marked with
   a special icon in the mod list. Likely a superset of MCM Helper's `config.json`.
3. **Horde, Romantasy, Tailor move over**, one at a time.

A Windows (Tauri) app that lets authors build pages without HTML or CSS comes after these, on top of project 2's
format.

**Approved on 2026-11-26.** Horde, Romantasy and Tailor are not to be changed yet: this project builds the
kit and the theme message in Lodestar only, and the three mods' repos are left alone.

## Decisions so far (2026-11-26)

- **Horde, Romantasy and Tailor stay separate mods.** None of them requires Lodestar.
- **Themes are Lodestar's.** Lodestar defines the themes; the three mods use the same ones. Romantasy's own
  themes (Elden Ring, Oblivion, Witcher, Guildmaster) become Lodestar themes later; Skyrim is Lodestar's own and
  stays. The extra themes are not part of this project.
- **With Lodestar installed, the mods follow its theme.** When the player changes the theme in Lodestar, the
  three mods change with it.
- **Without Lodestar, each mod's own theme dropdown decides**, a dropdown like Romantasy's.
- **Lodestar tells the mods its theme with an SKSE message.**
- **The controls are shared as drop-in web components** (below, Approaches).

## Approaches

| Approach | For | Against |
|---|---|---|
| **Drop-in web components** (picked) | One script file and one stylesheet; a page uses tags like `<ls-toggle>` in plain HTML. Built from the same Svelte sources as Lodestar's own pages, so the two never drift. The three mods keep their plain JavaScript. The builder app can use the same file. | Needed proof that Ultralight runs web components (below: it does). |
| Svelte package | The most capable; it is how Lodestar's pages are built. | All three mods would be rewritten in Svelte, and every author who adopts it needs Svelte and a build step. |
| Stylesheet only (`.ls-toggle` classes) | Any page, no risk in Ultralight. | Each mod writes the behaviour (keys, pad, focus, dialogs) itself: the controls would drift from Lodestar's feel. |

For the theme message, two other ways were set aside: each mod reading `Lodestar.json` (ties three mods to
Lodestar's settings format, and a change shows only when a page next opens), and Magelight sending a theme to
every page (work in Magelight's repo, and worth it only once other authors use the kit).

## Ultralight runs web components (tested 2026-11-26)

A throwaway Magelight mod (`LodestarSpike`, F10) wrapped Lodestar's Toggle, Slider and Row as `<ls-toggle>`,
`<ls-slider>` and `<ls-row>` (Svelte 5 custom elements, no shadow DOM), built into one ES module and one
stylesheet, and loaded Lodestar's `tokens.css` from Lodestar's folder. In the game (Ultralight 2.0, WebKit
615.1.18) all 24 checks passed, the same as in Chromium:

- the elements register and draw with Lodestar's look and theme colours;
- attributes and properties set them, a click raises `change` on the element, and the value reflects back to the
  attribute;
- methods on the element (`nudge`, `flip`) work, so a page's own keys can drive them;
- elements made from script draw and survive being removed and added again;
- DOM focus reaches a control's button;
- plain shadow DOM works too: styles inside a shadow root, theme colours through its edge, `:host`, slots, and
  page styles kept out.

Also tested moving the ring with keys, flipping toggles and dragging the slider by hand.

One thing learned: a custom element is inline until told otherwise, so a row had no height. The kit gives every
tag a default `display`.

## Goals

- Any Magelight page, written in any way, can draw Lodestar's controls with a `<script>` and a `<link>`.
- A page shows the theme the player chose in Lodestar, and its own choice when Lodestar is not installed.
- The controls in the kit and in Lodestar's own pages are the same code.
- The kit covers what Horde needs, so Horde can move over first.

## Non-goals

- Native MCM entries and the special icon (project 2).
- Romantasy's extra themes.
- Rebuilding Lodestar's own pages on the kit: they keep using the Svelte components directly.
- Every control Romantasy and Tailor need: those come with their conversions.

## Anti-goals

- A mod that stops working, or draws without a theme, when Lodestar is not installed.
- A second copy of a control written by hand for the kit, which would drift from Lodestar's.
- A page that breaks because the kit on disk is a different version from the one it was built with.

## The design

### 1. The kit

A new workspace package, `web/packages/kit`, builds two files from `@lodestar/ui`:

- `lodestar-ui.js`: an ES module that defines every `ls-*` element when loaded.
- `lodestar-ui.css`: the controls' styles, Lodestar's theme tokens (every theme), and each tag's default `display`.

Plus the fonts `tokens.css` names, and the painted art the kit's controls draw (corners, frames, the icons
Button, Row, Panel, Dialog and the others use). Lodestar's `shared/icons` is about 10 MB, so the kit's build copies
only the files its controls reference into the kit's own `art/` folder. The components take the art's folder from
one setting: Lodestar's pages keep `../../shared/`, the kit points at its own folder. (Calls of mine, 2026-11-26.)

Each kit element is a thin Svelte 5 custom-element wrapper (`*.ce.svelte`, as in
the test) around the component Lodestar's own pages use. Only the wrappers are compiled as custom elements.

The elements use no shadow DOM. Lodestar's components keep their styles in Svelte's scoped classes, which collect
into the one stylesheet, and the test showed these reach the controls without shadow DOM. Shadow DOM would need
each control's styles placed inside each shadow root, which Svelte does not do for child components. The cost is
that a page's broad rules (`button { ... }`) can reach inside a control.

### 2. How a page talks to a control

- **In:** attributes, or properties of the same name (`checked`, `value`, `min`, `max`, `disabled`, `label`...).
  Booleans by presence. Values the control changes reflect back to the attribute.
- **Out:** a `change` event on the element, bubbling, with the new value in `detail` (`{ checked }`,
  `{ value }`).
- **Methods** where a page drives a control with its own keys: `flip()`, `nudge(-1 | 1)` and the like.

### 3. Two ways to move between controls

Lodestar's own pages move a ring themselves: they set `selected` on a control. The three mods move real DOM focus
instead: Horde and Tailor with Magelight's `pad.attachNavigation`, Romantasy with its own `pad.js` and Tab. The
kit's controls do both:

- **`selected`** (attribute or property) shows the ring, as on Lodestar's pages.
- **Focus:** every control can take focus (`tabindex="0"` where its element is not focusable already, as the
  Slider is not), shows the ring on `:focus-visible`, and acts on its own keys while focused: Enter or Space flips
  a toggle, Left and Right move a slider.

### 4. Themes

`shared/tokens.css` gets one `html[data-theme="<id>"]` block per theme, as Romantasy's `themes.css` does, with
Skyrim as the default (no attribute). Lodestar's `kThemes` list (`src/core/Theme.cpp`) and the kit share the theme
ids. A page sets `data-theme` on `<html>` to change theme. This project adds the mechanism with Skyrim alone; the
other themes come later.

Romantasy's themes change more than colour: each restates the palette and the typefaces, then reshapes parts of
its own. Lodestar's components keep their styles in Svelte's scoped classes, whose names are hashed, so a theme
block could not reach a toggle's knob or a panel's corner. So each part a theme may reshape gets a stable name now
(`data-part="knob"`, `data-part="corner"`...), and theme blocks target those. Adding them after mods ship copies of
the kit would break those copies. (My call.)

### 5. The theme message

Lodestar's DLL is the SKSE plugin `Lodestar`. It sends a message to every plugin listening to it:

- **When:** once at `kDataLoaded`, and again whenever the player changes the theme or UI scale in Lodestar's
  settings.
- **What:** a public header, `LodestarAPI.h`, defines the message type and a plain struct, versioned:
  `{ version, theme id (fixed-size char array), UI scale }`. The data lives only for the call, so receivers copy
  it.
- **A receiving mod** calls `RegisterListener("Lodestar", ...)` once in its plugin load (SKSE keeps one listener
  per plugin and sender) and hands the theme to its page, which sets `data-theme`. Using the scale is up to the
  mod.
- **No Lodestar:** no message comes, and the mod's own setting decides. The mod needs no other check.
- **A theme the mod does not know** (its kit copy is older than Lodestar's) leaves the mod on its own choice.

### 6. A mod's theme dropdown

Each mod has a theme dropdown like Romantasy's, listing the kit's themes. With Lodestar installed (a theme
message has come), the dropdown reads "Follows Lodestar" and is locked, so there is one place to change the
theme. Without Lodestar, it works as Romantasy's does now and the mod saves the choice in its own settings.

The kit provides it, so the three mods do not each write the locking: an `<ls-theme-select>` element, and one
function the page calls with what its DLL passed on (`lodestarTheme(id, { fromLodestar })`) that sets
`data-theme` and the dropdown's state. While the kit has one theme, the dropdown is hidden. (My calls.)

Horde and Tailor have no theme choice today and their own looks (Horde's Emberfall tokens, Tailor's Nordic
`--nd-*` set). Moving over, they take Lodestar's themes: Horde becomes Skyrim until more themes
exist.

### 7. How a mod ships the kit

Each mod ships its own copy of the kit in its own Magelight folder and loads that copy, never Lodestar's. The
page then works without Lodestar, and a page always runs the version it was built and tested with. The kit's
version is in both files' headers. A mod updates its copy when it wants newer controls or themes.

### 8. The first controls

**Already in `@lodestar/ui`, wrapped for the kit:**

| Purpose | Elements |
|---|---|
| Controls | Button, Toggle, Slider, Choice, TextEntry, Field, Filter |
| Structure | Panel, Title, TabBar, List, Row, ScrollArea, Rule, Empty |
| Values | Meter, Tag |
| Overlays and hints | Dialog, Tooltip, HintBar, Hint, KeyCap |
| Art | Icon |

**New, because Horde needs them:**

| Element | What it is in Horde today |
|---|---|
| Segmented (a row of choices, all shown) | Orders, stances (`index.html:63`, `horde.js:375`) |
| Toast (a short message over the page) | `horde.js:854` |
| Chip | Perks (`horde.js:542`) |
| Pips (a capacity in dots) | `index.html:34`, `horde.js:787` |
| Ring gauge | `horde.js:387` |

HintBar, KeyCap and Filter get the player's keys and Escape from Lodestar's menu shell (`connectMenu`), which a mod's
page does not have. In the kit, HintBar and KeyCap take their keys as attributes, with the game's default keys when
none are given, and Filter filters as the player types and leaves Escape to the page. (My calls.)

The new elements go into `@lodestar/ui` like the others, so Lodestar's own pages can use them too. Horde's radar chart, mini
skill bars and distance rail stay Horde's own, drawn with the theme's tokens.

**Later, with Romantasy and Tailor:** a dropdown with search and multi-select, a −/+ number stepper, key capture,
a colour picker, Romantasy's four-way stamp, a plain form text field, and a help badge.

### 9. Checks

- A kit page in the browser harness showing every element in every state, with Playwright tests for attributes,
  events, focus and keys (browser-first, as with Lodestar's other pages).
- One in-game pass like the test mod's before Horde starts.

### 10. For other authors

`docs/kit/README.md`: how to add the kit to a page, each element's attributes, events and methods, the theme
message and its header, and the dropdown's behaviour with and without Lodestar.

## Open questions

- **May other authors ship the kit in their mods?** Lodestar has no licence file. The kit holds Lodestar's code,
  its painted art and the Jost font (OFL 1.1, which allows it). The README needs a licence before anyone outside
  external mods ship a copy. Horde, Romantasy and Tailor are internal ColdSun mods, so the work can start without it.

## Left to the builder

- The message type's number and the struct's exact layout.
- Names of attributes for each wrapped control, following its Svelte props.
- How the kit package and its harness page are wired into `web/`, and where the built files land.
- Whether a page's broad styles need a small reset inside `ls-*` elements.

## What was built (2026-11-26)

Branch `shared-controls`, in the worktree `lodestar-shared-controls`. Nothing is deployed, pushed or merged.

- **The kit**, `web/packages/kit`: 28 custom elements (the elements of section 8's tables and
  `ls-theme-select`; Filter is `ls-list`'s `filterable`, not a tag), one wrapper each around the `@lodestar/ui`
  component Lodestar's own pages use. `npm run kit` (from `web/`) builds `dist/lodestar-kit/` (`lodestar-ui.js`,
  `lodestar-ui.css` with the fonts inlined, `icons/corner.png`) and `dist/lodestar-kit-art/` (all the painted
  art, to copy from). `demo/index.html` is the gallery: every tag in its main states.
- **The theme message**: `api/LodestarAPI.h` (type `'LTHM'`, version 1, `{ version, theme[32], scale }`),
  `src/core/ThemeMessage.*`, and `SendTheme` in `src/main.cpp`: once at `kDataLoaded`, again when the theme or the
  scale changes. On the page: `lodestarTheme(id, { fromLodestar, scale })` and `<ls-theme-select>`.
- **In `@lodestar/ui`**: `Segmented`, `Toast`, `Chip`, `Pips`, `RingGauge`; the art folder as a setting
  (`paths.js`: `setArtBase`); stable `data-part` names on every component a theme may reshape; `HintBar` takes its
  keys as a prop for the kit (`capsOf`). Lodestar's own pages are unchanged in how they look.
- **For other authors**: `docs/kit/README.md`.

Where it differs from the design above, and why:

- **`heading`** is the attribute where a component's prop is `title` (`ls-panel`, `ls-dialog`, `ls-tooltip`,
  `ls-empty`), because `title` is a global HTML attribute and shows the browser's own tooltip.
- **A Boolean whose default is on** takes `="false"` (`lift="false"`, `open="false"`); booleans are otherwise by
  presence.
- **Content elements** (`ls-panel`, `ls-dialog`, `ls-field`, `ls-tooltip`, `ls-empty`, `ls-scroll-area`): Svelte's
  custom elements without shadow DOM have no slots, so the wrapper moves the children present at first draw into
  a box it draws in the component, and `el.body` is that box for content added later.
- **`ls-theme-select`'s `value`** is a read-only mirror of the shared theme: a mod restores its saved choice with
  `lodestarTheme(savedId)` at start. The dropdown is a Choice, not a native select.
- **`ls-text-entry`** takes focus when it is added to the page, as Lodestar's does.
- **`ls-scroll-area`'s `scroll(by)`** shadows the element's built-in `scroll()`.
- **Part names**: the groove a fill runs in is `track` on every tag (Meter's and RingGauge's were `groove`).
  Generic names (`frame`, `label`) repeat across components and nest, so a theme rule must be scoped by tag or class.
- **Up and Down are the page's** in every control except `ls-list`, so a page can walk through its controls with
  them.
- **Toast** shows plain text; Horde's bold names wait for its conversion.
- `ls-hint-bar` and `ls-hint` take keys as code lists and fall back to the game's default menu keys
  (`defaultKeys`); `ls-list`'s filter starts on `/`, since Space presses the focused control on a kit page.

**Checked:** kit tests (`npm run test:kit`): 158 passed (79 in each of chromium and webkit); C++ `LodestarTests`: 237 cases,
1992 assertions; browser harness: 1922 passed, 2 failed (`mcm.spec.js:284` in both browsers, a mod's logo, which fails on the
branch's base too). The README's tags, attributes, events and methods were checked
against `web/packages/kit/src`.

**Not done:**

- **The in-game pass** (Task 12 of the plan): the kit in Magelight's Ultralight with the gallery page, as the
  spike's pass was. Open risks until then: the ring gauge's SVG dashed stroke, and the whole set drawing under
  Ultralight's CSS. Nothing else of this project has been seen in game.
- **Horde, Romantasy and Tailor are untouched**, as approved: their conversions are project 3.
- **The licence** (Open questions, above).
- Native MCM entries (project 2), the extra themes, and the controls Romantasy and Tailor need (section 8, Later).
