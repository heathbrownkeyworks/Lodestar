# Lodestar harness

Runs every Lodestar page in a browser against a stand-in for the game, so the UI can be built and checked
without Skyrim. Dev only: nothing here is built into the mod. The phase it serves is described in
`docs/LODESTAR_BROWSER_FIRST.md`.

## Run it

From `web/`:

| Command | What it does |
|---|---|
| `npm run harness` | Dev server at http://localhost:5180. The front page is the menu switcher. |
| `npm test` | Playwright tests, in Chromium and WebKit (the game's Ultralight is WebKit). |
| `npm run shots` | A screenshot of every menu, scenario and screen size into `packages/harness/shots/out/`. Narrow it with `MENU=journal`, `SIZE=1080` (or `1440`, `wide`), `BACKDROP=snow`. |
| `npm run sheet` | The design foundation as pictures, into `packages/harness/shots/out/<engine>/foundation/`: the whole sheet and each part. Needs the harness running. |

One menu alone, with the browser window as the screen: `/stage.html?menu=journal&scenario=typical`.
`&backdrop=` picks what stands in for the game behind it: `dungeon`, `snow`, `tundra`, `black`, `title`
for the main menu's own scene, or `character` for RaceMenu's room with a figure where the character stands.

The design foundation, live: `/foundation.html` (`?world=snow` or `tundra` changes what is behind the menu).
Every token is in `data/Magelight/Lodestar/shared/tokens.css` and every core component in
`packages/ui/src/components/`; a page imports one as `@lodestar/ui/List.svelte`. What they use that the
game's browser may draw differently is in `docs/ultralight-risks.md`, and `tests/ultralight.spec.js` holds
every page to its "Never" list.

## How a page reaches the game

Every page and helper goes through `packages/ui/src/bridge.js` and nothing else reads `window.magelight`.
In the game that is Magelight's bridge. Here the stage puts a fake one there before the page mounts
(`src/fake/bridge.js`), with the host's input rules (`src/fake/input.js`). No page has a line of code for
the harness.

The stage (`src/stage.js`) does what the plugin's shared code does around a page: it answers `core`
`ready` with `theme`, and for a menu it is the menu shell (`show`, `update`, `menu`). What is particular to
one menu is that menu's stand-in.

## Input

- The keyboard reaches the page as in the game. Escape ends the menu unless the page holds it.
- A controller works through the browser's Gamepad API.
- **F2** makes the keyboard stand in for the pad: arrows d-pad, WASD left stick, Enter or Space A,
  Backspace or Escape B, X, Y, Q LB, E RB, Z LT, C RT.
- **F4** opens a closed menu again.
- **1 to 9** answer the stage's message box, which stands in for a box of the game's above a menu.

## A menu is two files

`src/menus/<menu>.js` is the plugin's side of the menu, and `fixtures/<menu>.json` is its data. Both are
picked up by name. `<menu>` is the view's name in the plugin (`inventory`, `barter`), which is not always
the page's (`items`).

### The fixture

```json
{
  "menu": "sleep",
  "invented": true,
  "note": "Invented data, not captured from the game. Replace with a capture in phase 2.",
  "scenarios": {
    "typical": { "label": "Waiting, mid-morning", "data": { } },
    "empty":   { "label": "...", "data": { } },
    "stress":  { "label": "...", "data": { } }
  }
}
```

- Every menu has `typical`, `empty` and `stress`. Add more where a menu has states worth seeing on their own.
- `data` is whatever the stand-in reads. Keep it close to what the plugin holds: the game's state, not the
  page's.
- `stress` is the unkind case: hundreds of rows, very long names, text with markup or odd characters, missing
  fields.
- `"invented": true` stays until the file is replaced with data captured from the game.
- A scenario may carry `"keys"` (rebound menu keys, as `{ "accept": ["Enter"] }`) and `"knownDefect": "..."`
  (the page fails on this data; the test is expected to fail until the page is fixed).
- A large scenario may be written by a script, `fixtures/build/<menu>.mjs`, which writes the whole JSON file.
  It must give the same file every run (no `Math.random` without a fixed seed, no dates). Commit both.

### The stand-in

```js
export default {
  title: 'Sleep / Wait',     // in the switcher
  page: 'sleep',             // the package under web/packages whose App.svelte draws it
  kind: 'menu',              // 'menu': behind the menu shell. 'hud': a HUD view with channels of its own
  pad: 'keys',               // a menu's pad style, as its MenuShell is built: 'keys' or 'actions'; for a HUD view,
                             // the style while it has the keys (game.takeKeys)
  view: { anchor: 'topRight', x: 24, y: 24, w: 480, h: 420 },   // a HUD view smaller than the screen; leave out for fullscreen

  // Once for each load of the stage. data is a copy of the scenario's data.
  start(data, game) {
    return {
      state() {},            // a menu: what the page is shown with (Client::State), read each time it comes up
      onPage(text) {},       // a menu: a message from the page that is not the shell's own (Client::OnPage)
      closed() {},           // a menu: it has closed
      ready() {},            // a HUD view: the page has mounted, start sending
      onSend(channel, text) {},   // a message from the page on a channel that is not 'core' or 'menu'
      keysLost() {},         // a HUD view with the keys: Escape or B ended UI mode in the host
      events: [{ id: 'questUpdated', label: 'A quest moves on', run() {} }],
    };
  },
};
```

`game` is what the stand-in answers with:

| Call | What it is in the plugin |
|---|---|
| `game.update(message)` | `MenuShell::Update`: more for the page while it is up. Dropped when it is not. |
| `game.close()` | The game closed the menu. |
| `game.reopen()` | The page comes up again with a fresh `show`, as after a menu above it closed. |
| `game.messageBox(text, buttons)` | The game opens a message box above the page, which steps aside. A promise of the chosen button's index. Call `reopen()` or `close()` after. |
| `game.readKey()` | `MenuShell::LendKeys`: the game reads the next press itself. A promise of `'KeyG'` or `'pad:south'`. |
| `game.show(channel, payload)` | `HudView::Show`: sends and shows the view. |
| `game.hide(channel)` | `HudView::Hide`: sends an empty message and hides the view. |
| `game.takeKeys()`, `game.giveKeys()` | A view of a HUD page that asks the host for the keys and the mouse while it is up (the map's location search): the page gets the keys, the pad and the mouse until it gives them back. `__harness.hasKeys()` says whether it has them. |
| `game.send(channel, payload)` | Any other message to the page. |
| `game.note(text)` | A line in the log for what the harness cannot show: a sound, a menu the game would open. |
| `game.scene(picture, rect)` | A picture the game draws itself under the page, at `rect` = `{left, top, width, height}` in CSS pixels, fitted and centred; `null` takes it away. `'head'` is skee's sculpt head: what the character menu's plugin does with `img://headMesh` where the page's `view` says. |

Rules for a stand-in:

- Follow the plugin's code for the menu (`src/surfaces/<menu>/`) exactly in what it sends and understands:
  channel names, field names, types. The stand-in is the contract in runnable form.
- Keep state and answer from it, so the page can be used and not only looked at: equip the item, track the
  quest, save the setting, then send what the plugin would send.
- Game events are what happens without the player asking: a quest moves on, an item is added, a setting
  changes outside the page.
- No page code, no styling, no dependence on how the page draws.

## Driving it from a test

`tests/stage.js` has `openStage(page, menu, scenario)`, which returns `{ errors, frame, harness }`, and
`said(stage)`, the page's messages to its menu's code. `window.__harness` in the stage has `log`, `sent`,
`received`, `event(id)`, `open()`, `close()`, `state()`, `box()`, `answer(index)` and
`input.press/release/tap(control)`.

Assert on what the page sends and on text the player reads. Avoid class names and structure: the pages are
about to be redesigned, and the messages are not.
