# Lodestar: browser-first UI phase

This document changes how we work on Lodestar. Read all of it before doing anything.

## What changes and why

Until now, every UI change needed Heath to launch Skyrim and test it. That loop is too slow, and it has kept the UI at basic-structure level.

From now on, the UI is designed and built in a normal browser against a fake game bridge. You check your own work with screenshots. Skyrim is not needed in this phase.

The goal of this phase is a beautiful, rich, complete replacement UI. Game hookup comes after, as a separate phase.

## Goals

- Every menu looks finished: real layout, typography, colour, motion, icons, empty and loading states.
- Every menu runs in the browser with realistic data and full mouse, keyboard and gamepad navigation.
- Each menu has a written message contract that the in-game side will later implement.

## Not in this phase

- No C++, SKSE, Papyrus or SWF interception work. Leave the existing code for this in place and do not extend it.
- No asking Heath to launch Skyrim.

## What would make this a failure

- Heath is asked to test individual changes.
- Menus that only look right with tidy fake data (short names, five items, no long quest text).
- UI code that calls `window.magelight` directly from components, so it cannot run outside the game.

## Step 0: take stock (do this first, then report)

1. Read the repo. List what exists: views, the frontend framework and build setup, the Journal and main menu code, and any game-side code.
2. Keep the frontend framework and build tooling the repo already uses.
3. Report to Heath in under 200 words: what exists, what you will reuse, and anything in this document that conflicts with the repo. Then continue with Step 1 without waiting, unless there is a conflict.

## Step 1: the harness

Build a dev harness that runs every menu in a browser.

- **Bridge module.** One module wraps `window.magelight.send` and `window.magelight.on`. All UI code goes through it. In the game it uses the real bridge. In the browser it uses a fake one.
- **Fake bridge.** It replays fixture data into each menu and logs every message the UI sends. It can also simulate game events on demand (quest updated, item added, setting changed).
- **Fixtures.** One JSON file per menu, with several scenarios each: typical, empty, and stress (hundreds of items, very long names, missing fields). Mark every fixture as invented until Heath replaces it with data captured from the game.
- **Menu switcher.** A dev-only page that opens any menu with any scenario, at 1920x1080, 2560x1440 and 3440x1440.
- **Input.** Keyboard and gamepad navigation must work in the harness. Use the browser Gamepad API, plus keyboard keys mapped to the same actions so it can be tested without a controller.

## Step 2: design foundation

Before building menus, build the shared design system: colour, type scale, spacing, borders, focus states, motion, icons, and the core components (list, tab bar, panel, button hint bar, slider, toggle, dialog, tooltip).

Show Heath one screenshot sheet of the foundation and get his approval. This is the main review point, because every menu inherits it. Heath has roughly 30 years of UI/UX experience and will direct the look. Ask him for the visual direction if the repo does not already define one.

## Step 3: menus

Order: Journal (quests, stats, system and settings), then main menu, then the remaining menus in an order Heath confirms.

For each menu:

1. Write the contract in `docs/contracts/<menu>.md`: every message the game sends to the UI and every message the UI sends back, with field names, types and an example. Base it on what the original SWF menu exchanges with the game, using the SkyUI source and the existing interception code as references.
2. Build the menu to full visual quality against the fixtures.
3. Verify it yourself (see below).
4. Give Heath one review per finished menu: screenshots of each scenario and resolution, plus a short list of the decisions you made.

## How you verify your own work

- Use Playwright against the harness. Take screenshots and look at them before saying anything is done.
- Write Playwright tests for navigation: focus order, tab switching, scrolling long lists, opening and closing dialogs, and the messages sent to the bridge.
- Check every scenario, including empty and stress.
- Never claim a menu is done without having looked at fresh screenshots of it.

## Rendering constraint

The game renders with Ultralight (WebKit-based), not Chrome. Prefer conservative, well-supported CSS. Keep a file, `docs/ultralight-risks.md`, listing anything you used that might render differently in game (newer CSS features, backdrop filters, heavy animation), so it can be checked in one in-game pass later. If Playwright's WebKit engine is available, run the screenshot checks in it as well as Chromium.

## Working rules for this phase

- Do not stop to ask Heath to test. Ask only when a decision is his to make: visual direction, menu order, or scope.
- Batch reviews at the milestones above: the Step 0 report, the design foundation, and each finished menu.
- If a process skill tells you to pause for approval between small steps, this document is the approved design for this phase. Its review points are the ones listed here.
- Commit after each working milestone.

## What comes after (for context only)

Phase 2 connects the game: capture real fixture data in one in-game session, implement each contract on the C++ side, turn on Magelight's `devMode` reload, and do one in-game pass per menu to fix Ultralight differences.
