# Lodestar — launch design (00)

Status: reviewed once; decisions from that review are folded in and listed below. No code has been written.
Date: 2026-11-19

Decided in review:

- **Colours.** The brief's obsidian/amber/violet is withdrawn. Lodestar uses the game-themes kit, and the default theme is Skyrim (section 7).
- **Module 1 is the notifications replacement.** It intercepts and hides the game's notifications and shows them in a window in the upper right that animates open, lists messages until none are left, then fades out, and opens again when more arrive (section 2.5).
- **Notification history** is wanted as a nice-to-have (section 2.6, milestone M6).
- **Centre banners stay vanilla.** Quest, objective, skill, shout and discovery banners are not part of module 1.
- **One DLL.** Lodestar is a single SKSE plugin, and each SkyUI surface is added to it piece by piece (section 3). This replaces the brief's "independently installable modules on their own schedules": a surface is switched on or off in settings, and new surfaces arrive with Lodestar releases.

Sources read for this document, all cloned under `external/` (reference only, to be gitignored):

- Magelight UI at tag `v1.9.3` (commit `0cbe86a`): README, `docs/` (MANIFEST, CPP, SDK, DISTRIBUTION), `api/MagelightUI_API.h`, the CHANGELOG feature table, `packages/*`, and the repo's own invariants.
- MinLL/CommonLibVR at `550cc4f` (v4.39.5, branch `ng`), the exact commit Magelight's overlay port pins.
- Ultralight's current licence terms at `ultralig.ht/terms` and `/pricing` (read through a fetch agent, so second-hand).
- Romantasy's `view/css/tokens.css` and the `skyrim-se` block of the game-themes kit, for the look.

Where a claim below is from memory or inference and not from one of those sources, it says so.

---

## 1. What Magelight gives us, and where it constrains a modular design

### 1.1 What we get

| Area | What the host does |
|---|---|
| Rendering | Ultralight 2.0.0-beta.3 (WebKit 615) on the game's D3D11 device, transparent compositing, CPU fallback. Four layers `hud < panel < popup < system`; within a layer creation order, `RaiseView` / `SetViewOrder`. |
| Views | Declared in a manifest or created from C++ (`CreateViewEx`). Anchor to a corner, pixel offset and size, or `fullscreen`. `clickThrough`, `startVisible`, `loadOnShow`, `prepaint`, `hibernateMs`, `hitTest: content`, per-view cursor, sounds, VR placement. |
| Bridge | Page to native: `magelight.send(channel, payload)` reaches listeners registered for that view (`RegisterJSListenerEx`). Native to page: `InteropCall(view, channel, text)`, which buffers until the page subscribes, so nothing is lost to a late mount. `EvalJS` reads values back. |
| Input | UI mode (cursor, suspended controls, keyboard to the page), Escape handling, IME, hotkeys, a gamepad layer, focus sharing between views, content hit testing. |
| Lifecycle | Staggered page loads after a save loads, load-on-show, prepaint, hibernation, a low-memory guard, `ViewReloaded` / `RenderDead` events. |
| Dev loop | `devMode` in `Magelight.json` (hot reload, JS error banner, console to log), per-mod `"dev": true`, Web Inspector through `ShowInspector` (DevTools zip, C++ only). A desktop harness runs pages without the game. |
| Sound | Pages cannot play audio (no media stack). The host plays vanilla `UI*`/`ITM*` descriptors or any SNDR by `Plugin.esp|0xFormID` through the game's audio. |
| Frontend packages | `@magelight/sdk`, `@magelight/react`, `@magelight/vite-plugin`, `create-magelight-view`. |

### 1.2 Corrections to the brief

1. **A mod is not only a folder.** The folder plus `manifest.json` is the manifest tier. A C++ mod can skip the manifest and create views from absolute paths, and pages can live outside `Data/Magelight/` (`AddPageRoot`, 1.9.2). When a DLL registers a `modId` that a manifest already declared, it *adopts* that mod and its views. The `modId` must equal the folder name: slug `[A-Za-z0-9_.-]`, at most 32 characters.
2. **Controller navigation is no longer only the mod's job.** Since 1.6.0 the host has a gamepad layer (the README credits it to you, PR #8). A view opts in with `"gamepad"`: the `keys` style types the pad as Enter/Escape/arrows, the `navigation` style gives the page `window.magelight.gamepad` with focus scopes and prompts. Flat only.
3. **UI mode has more than "one owner".** Still one holder across all mods, but: `kUIModeFlagQueue` waits in FIFO order instead of returning `Busy`; the holder hears `FocusDenied`; a mod that already holds UI mode switches between its own views in place; `CancelUIModeRequest` and `kUIModeFlagReclaim` cover a fast close and reopen; from 1.9.0 a click can lend the keyboard to another view while the holder keeps the mode. Much of the arbitration the brief assigns to Core already exists in the host.
4. **Hotkeys**: one binding per key, first binder keeps it, as you said. Also: `PageUp` is the host's own toggle key and is refused, a `hud` view's key can only toggle visibility, no hotkey fires over an engine menu, the console or text entry, and players can rebind any view's key in `Magelight.json` (`"hotkeys": { "ModId/viewName": "Insert" }`).
5. **The Ultralight DLLs are not shipped unmodified.** They are renamed, and the module-name strings inside them are rewritten in place so they import each other under the private names. No code is changed, and this is done with Ultralight Inc.'s written permission to Magelight's author. That permission does not pass to us (see section 6).
6. **"Network is off" is stricter than it sounds.** Since 0.31.5 the policy is a Content-Security-Policy written into every page, and a page cannot `fetch()` even its own files. Settings and data must reach a page over the bridge or as script/style/image subresources, never by fetching a JSON file.
7. **Listener callbacks run on the render thread**, which on flat is Magelight's own page thread by default since 1.7.0, running beside the game. No `RE::` access from a JS listener; post with `PostGameTask`, never `SKSE::GetTaskInterface()->AddTask` from inside a host callback.
8. **Version.** The repo is at 1.9.3 with tags `v1.7.0` to `v1.9.3`, while the CHANGELOG still titles 1.5.0 and later "Unreleased". I could not tell which version is the public Nexus file. That decides our `minHost` (question 4).

Everything else in the brief matched the source: the layers, the three tiers, a page's `send` reaching only its own view, cross-mod file reads, the dev mode features, the MIT host.

### 1.3 Constraints that shape a modular design

**Identity is per mod, and a mod is the unit of everything.** One `modId` has one storage jar, one event sink, one network policy and one UI-mode identity. If each Lodestar module registers its own `modId`, the host treats them as strangers: UI mode between two module panels goes through `Busy`/queue, not the in-place switch. That is acceptable but Core has to define the hand-over.

**Pages cannot talk to each other.** A page's `send` reaches only its own view's listeners. Anything module-to-module goes through native code. Shared state on the page side is limited to a storage jar shared by name (`sessionName`), which I would not build on.

**Every view is its own Ultralight View and texture.** A HUD made of several modules is several views. Small anchored views are cheap; a fullscreen view at 2560x1440 is about 15 MB plus its composited layers. This argues for views sized to their content, not one fullscreen HUD canvas per module.

**The host does not follow the game's HUD visibility.** I found nothing in the docs or in `Magelight.cpp` that hides `hud` views when the vanilla HUD hides (menus, `tm`, cinematics, HUD-fade mods). A `hud` view shows until its owner hides it. Lodestar needs one shared answer to "is the HUD showing right now", and that belongs in Core. (Inferred from absence; confirm in the M1 spike.)

**Native is the source of truth.** A hidden page can be unloaded under memory pressure and reloaded later (`ViewReloaded`). Pages must be able to rebuild from one state message; nothing important lives only in the DOM or in `localStorage`.

**Idle cost.** A hidden view is never painted, and its `requestAnimationFrame`, CSS animations and transitions stop. A visible view that changes nothing still costs a composite. So "zero cost when idle" means hiding the view when it has nothing to show, and `prepaint` so the first show does not paint the whole page in one frame.

**Animation is capped at 60 fps** (Ultralight Free edition), whatever the game's frame rate.

**CSS limits.** From Magelight's notes and from the rules Romantasy enforces in its page tests: no `backdrop-filter`, no `color-mix()`, WOFF only (no WOFF2), no inset box-shadow, no polygon `clip-path`, keyframes on `transform`/`opacity` only. A rounded box whose border sides differ and that is not fully opaque draws wedge artifacts. "Glass" therefore means a tinted, nearly opaque plate with a light edge; a real blur of the game behind the panel is not available from CSS.

**VR is a different product.** In VR a `hud` view is a head-locked overlay, the game's own HUD is a world-space menu (`HUDMenu` derives from `WorldSpaceMenu` there), and the gamepad layer, IME, main-menu pages and the page thread are flat only.

### 1.4 Svelte: do the SDK and the Vite plugin need React?

No. Verified in `packages/`:

- `@magelight/sdk` has no runtime dependencies and no React import. It is typed access to the two globals plus `channel<T>()`, pre-mount replay and a browser mock.
- `@magelight/vite-plugin` has one peer dependency, `vite >= 5`. It sets `base: './'`, target `es2022`, strips `crossorigin`, turns off the module-preload polyfill and writes one pruned folder per view. Nothing in it is framework specific.
- `@magelight/react` is the only package that needs React. It is eight thin hooks (`useChannel`, `useChannelEvent`, `useUIMode`, `useCapability`, `useHost`, `useSend`, `useSound`, `<HostGate>`).

Cost of choosing Svelte: we write those eight helpers ourselves as stores or runes (about a hundred lines, in a shared `@lodestar/ui` package), and we scaffold by hand because `create-magelight-view` only emits a React template. One thing to test early: Svelte's built-in transitions generate CSS animations at runtime; they should work on WebKit 615 but I have not run them in Ultralight. The M1 page spike covers it.

---

## 2. How vanilla notifications flow, and where to intercept

### 2.1 What CommonLib shows

| Fact | Source |
|---|---|
| The C++ entry point for a plain notification is `RE::SendHUDMessage::ShowHUDMessage(const char* text, const char* sound = nullptr, bool cancelIfAlreadyQueued = true)`, Address Library ID 52050 (SE) / 52933 (AE). This fork has no `RE::DebugNotification`; this function is it. | `include/RE/S/SendHUDMessage.h`, `src/RE/S/SendHUDMessage.cpp` |
| Item added/removed is that same call: `ShowInventoryChangeMessage` formats `"<name> <sAddItemtoInventory>"` (or `sRemoveItemfromInventory`, with a count) from game settings and calls `ShowHUDMessage`. | same file (CommonLib's reimplementation of the engine routine) |
| HUD messages travel as `HUDData` (`type`, `text`, `quest`, `wordOfPower`, `show`, `discovery`, `crosshairRef`) posted with `UIMessageQueue::AddMessage(HUDMenu::MENU_NAME, UI_MESSAGE_TYPE::kUpdate, data)`. | `HUDData.h`, the `SetHUDMode` body in `SendHUDMessage.cpp` |
| `HUD_MESSAGE_TYPE`: `kNotification = 1`. The typed family is separate: `kQuestStarted..kObjectiveFailed = 14..19`, `kSkillIncrease = 20`, `kWordOfPowerLearned = 21`, `kDragonSoulAbsorbed = 22`, `kLocationDiscovery = 26`, `kShowLocationName = 29`, `kShowHintText = 30`. In VR every value from 5 up is shifted by 3 (`GetHUDMessageType`); `kNotification` is not shifted. | `HUDMessageTypes.h` |
| `HUDMenu` (IMenu vfunc 04 `ProcessMessage`) owns `BSTArray<HUDObject*> objects`. `HUDObject` has `Update()` (vfunc 01) and `ProcessMessage(UIMessage*)` (vfunc 02). | `HUDMenu.h`, `HUDObject.h` |
| `HUDNotifications : HUDObject` overrides both, holds `BSTArray<Notification> queue`, and its `root` is `HUDMovieBaseInstance.QuestUpdateBaseInstance`. A `Notification` carries `text`, `status`, `sound`, `objectives`, `type`, `quest`, `word`, `time`. Its vtable has IDs for all three runtimes: `VariantID(268820, 215370, 0x1736c20)`. | `HUDNotifications.h`, `Offsets_VTABLE.h` |

So the path is: producer → `ShowHUDMessage` (or a typed producer) → `HUDData` on the UI message queue → `HUDMenu::ProcessMessage` on the main thread → a `HUDObject` → ActionScript in `hudmenu.swf`.

### 2.2 What CommonLib does not show (to settle in the M1 spike)

- **Which object consumes type 1.** `HUDNotifications` is shaped for the typed family (its root is the quest-update clip and its entries carry quest, word and objectives). Whether plain text also passes through its `ProcessMessage` or is handled in `HUDMenu::ProcessMessage` directly is not visible in headers. My recollection of the decompiled SWF is that plain text ends at `HUDMovieBaseInstance.ShowMessage` (the `MessagesBlock` stack) and the typed family at `QuestUpdateBaseInstance.ShowNotification`. Recollection, not verified.
- **That Papyrus `Debug.Notification` calls `ShowHUDMessage`.** Near-certain, but it is game code, not CommonLib.
- **Whether `ShowHUDMessage` has inlined copies on AE.** AE builds inline aggressively; a function-entry hook misses inlined call sites.
- **The return-value contract of `HUDObject::ProcessMessage`** (base returns false) and whether swallowing a message there has side effects.
- **Whether ID 52050 resolves in the VR address library.**

One correction to the brief follows from the enum: **skill increases are not corner messages.** They are type 20 in the centre banner family with quests, objectives, words of power and dragon souls. "Notifications" is therefore two vanilla surfaces, and question 1 asks which one module 1 owns.

### 2.3 Candidate intercept points

| | Point | Catches | Misses | Risk |
|---|---|---|---|---|
| A | Detour `ShowHUDMessage` at its entry (52050 / 52933) | Every caller of the function: Papyrus, engine item messages, other SKSE plugins through CommonLib. Has the sound and the dedupe flag as arguments. | Inlined call sites, if any. The typed family. Mods that call the SWF directly. | Prologue hook on three runtimes; inlining unknown. May run on a Papyrus VM thread. |
| B | Swap vtable slot 02 of `HUDNotifications` (`ProcessMessage`) | Everything routed to that object, whoever built the `HUDData`, with its type. Main thread. | Type 1, if 2.2 turns out that way. Direct SWF calls. | Lowest: a vtable write with shipped IDs for SE/AE/VR, no trampoline. |
| C | Swap `HUDMenu::ProcessMessage` (IMenu slot 04) | Every HUD message of every type before any object sees it. | Direct SWF calls. | Hot path (crosshair updates), so the filter must be one integer compare. VR vtable layout differs (`WorldSpaceMenu`). |
| D | Scaleform level: at HUD menu creation, replace the SWF's `ShowMessage` (and optionally `ShowNotification`) with a native function handler and hide the stock clip | Everything, including mods that call `UI.Invoke("HUD Menu", ...ShowMessage)`. No file replaced. | Nothing in principle. | Depends on member names inside `hudmenu.swf`. HUD replacers usually keep them; not guaranteed. VR's HUD movie differs. Only a string arrives for the corner stack: no type, no sound. |
| E | Ship a replacement `hudmenu.swf` | Everything. | n/a | Conflicts with every HUD mod. Breaks the coexistence rule. Rejected. |

**Recommendation.** Tap the message pipeline, not the producer and not the SWF: B if the spike shows type 1 reaches `HUDNotifications`, otherwise C with a type filter. Reasons: it is the one place every engine-side producer converges, it runs on the main thread, it carries the type (which gives per-category filtering for free for the typed family), and suppression is "do not forward this message", which leaves the SWF and every HUD mod untouched. Add D later as an optional catch-all for mods that write to the SWF directly, once we know from the compatibility pass whether any matter.

**Failure rule.** The tap forwards to the original whenever Lodestar cannot draw: Magelight absent or too old, the view failed to load, `RenderDead`, module disabled, HUD message type we do not own. Vanilla display is the fallback in every failure mode, so a broken Lodestar never costs the player a message.

**Categories for plain text.** Type 1 arrives as a bare string. Two ways to classify without any mod author changing anything: match against the localized game-setting strings the engine formats with (`sAddItemtoInventory`, `sRemoveItemfromInventory` and the rest of a small table), which is locale-safe because we read the same GMST at runtime; and, later, tag origin at the Papyrus native so script-sent messages can be filtered per source mod.

**Behaviours to carry over.** Sounds (the entry point takes a sound descriptor; if we swallow the message we play it), the already-queued dedupe, and holding the queue while the HUD is hidden so messages appear when the player can see them.

### 2.4 Performance shape

- Native side: classify and enqueue on the main thread, one batched `InteropCall` per frame at most.
- The view is a small click-through `hud` view sized to the stack region and anchored to the configured corner, not fullscreen.
- The view is hidden whenever the stack is empty (the page reports idle after its last exit animation; native calls `ShowView(false)`). Hidden means no paint, no composite, no rAF.
- `prepaint` on, so the first message after a load does not pay for layout, fonts and worker start-up in one frame.
- Page: pooled rows, `transform`/`opacity` animation only, no layout thrash on arrival.
- Budgets to measure in M1 and hold in M6: 0 ms page work while hidden; first-show frame and message-arrival frame within the frame budget at 60 fps on the test rig.

### 2.5 The notification window (decided)

One framed window, not loose toasts. Default position is the upper right; position stays a setting.

| State | What the player sees | What runs |
|---|---|---|
| Closed | Nothing. | View hidden: no paint, no composite, no timers. |
| Opening | A small star crosses the top of the window from the screen edge, drawing the top hairline behind it. The plate unrolls downward from that line, its lit lower edge uncovering the rows, and the star settles into the far corner as the brackets appear. | Native shows the view and sends the batch; the page plays the open animation. |
| Open | Rows list newest last, each leaving after its duration; the rest reflow. Up to "max visible" rows show; the overflow waits its turn. | Page timers per row. New messages join without replaying the open animation. |
| Closing | The opening run back: the plate rolls up with its last rows still on it, so it is never seen empty, then the star carries the hairline back to the screen edge and goes out. Rows due to leave within a moment of each other leave together this way. | Page reports idle when the closing ends; native hides the view. |
| Reopen | A message that arrives during the closing reverses it; one that arrives after it opens the window again. | Same path as Opening. |

While the game HUD is hidden (a menu is open, `tm`, a cinematic) the window is hidden and row timers are paused, so nothing expires unseen.

Every timing of the window is a notification setting, changed on Lodestar's settings screen (M5): how long a row stays, the opening duration, the closing duration, a row's enter and leave durations, the reflow duration, and the most rows shown at once. The M1 page already keeps them in one `settings` object for that reason.

One conflict to design around: SkyUI's active-effects widget sits in the upper right by default. Until Lodestar owns that surface, the default offset has to clear it, and the position setting has to be easy to reach.

### 2.6 Notification history (nice-to-have)

- Native keeps a ring buffer of what was shown (text, category, real time and game time), because pages can be unloaded and native is the source of truth anyway. The live window and the history read the same buffer.
- History is a second view of the same module on the `panel` layer, opened by a hotkey into UI mode: scrollable, filterable by category, closed by the same key or Escape, driven by the gamepad in the host's `keys` style. A click-through `hud` view cannot scroll, so the live window cannot double as the history.
- It is the module's first UI-mode view, so it also exercises Core's hotkey and UI-mode broker before the settings panel needs them.
- To decide later: session-only, or saved with the game through the SKSE cosave; how many entries; the default key (one binding per key process-wide, and players can rebind in `Magelight.json`).

---

## 3. Core and module split

### Option A — Core DLL plus one DLL per module

Each module is its own SKSE plugin with its own Magelight `modId` (`Lodestar.Notifications`) and its own `Data/Magelight/<modId>/` folder. Core exposes a versioned C ABI, resolved by `GetProcAddress` the way Magelight's is.

- For: real independence. A module ships a native fix without touching Core. A crash or a bad hook is confined to users of that module. Per-module early access is possible. Third parties could write modules later.
- Against: an ABI to design and keep append-only from day one. More DLLs. Each module is a separate Magelight mod, so UI-mode hand-over between module panels is cross-mod.

### Option B — one Lodestar DLL, modules as data (chosen)

A single DLL holds Core and every module's native half. A module is a folder of pages plus a descriptor; its native half switches on when the folder is present.

- For: no ABI, one build, one `modId`, in-place UI-mode switching, simplest for one developer.
- Against: "independent schedule" is only true for page-only changes. Every native change is a Core release for everyone. The DLL carries engine hooks for surfaces a user did not install. Native features cannot be released per module.

### Option C — A, with the ABI kept deliberately small

Separate DLLs as in A, built from one monorepo, with a header-only client wrapper (`Lodestar_Module.h`, in the role `MagelightUI_Mod.h` plays) so module code never touches the raw table. Two rules keep Core small:

1. **Core never hooks the game.** Engine hooks live in the module that owns the surface. Core only observes (menu open/close events) and serves.
2. **Core owns only what must be shared**, which from section 1.3 is:
   - module registry (who is installed, versions, health);
   - settings store: one JSON file per module namespace, schema and defaults declared by the module, change notifications, so one settings panel can render every module's settings without module-specific code;
   - theme: the design tokens as a CSS file modules link at runtime, plus overrides pushed over the bridge;
   - HUD visibility: the single answer to "is the HUD showing";
   - a UI-mode and hotkey broker for Lodestar panels, thin, layered on the host's queue and events;
   - the settings panel itself (the first UI-mode view).

I recommended C. The decision in review is B, and the rest of this document follows it.

### Decision: one DLL, surfaces added piece by piece

`Lodestar.dll` holds the shared layer and every surface. What that settles:

- **One Magelight mod.** One `modId` (`Lodestar`), one folder `Data/Magelight/Lodestar/`, one storage jar, one event sink. Moving UI mode between Lodestar views is the host's in-place switch, so the UI-mode broker of section 1.3 shrinks to "which Lodestar view is open".
- **No public ABI.** The shared services of option C (settings store, theme, HUD visibility, the settings panel, hotkeys) are ordinary internal code. Nothing has to stay append-only.
- **A surface is a unit inside the DLL**, each in its own folder behind one small interface: its settings schema, `Enable()` (install hooks, create views) and `Disable()` (remove hooks, hide views, hand the surface back). Notifications is the first.
- **"Install only what you want" becomes a per-surface switch** in settings. A surface that is off installs no hooks, so vanilla or SkyUI keeps that surface exactly as today. This is what the coexistence rule now rests on.
- **Release cadence is Lodestar's.** A new surface or a native fix is a Lodestar release for everyone. Patreon access is therefore all of Lodestar, not per surface.

The cost to manage: a hook bug in a newly added surface ships to every user, including those who only want notifications. Three rules keep that contained: the per-surface switch really removes the hooks; a surface whose hooks fail to install disables itself and logs why; and a new surface can ship switched off by default for its first release.

Without Magelight (absent, too old, or `RenderDead`), every surface stays off and the game looks as it does without Lodestar.

---

## 4. Repo layout and milestones

### 4.1 Layout

```
lodestar/
  CMakeLists.txt  CMakePresets.json  vcpkg.json  vcpkg-configuration.json
  ports/commonlibsse-ng/          overlay port, same pin as Magelight (MinLL/CommonLibVR 550cc4f, v4.39.5)
  extern/magelight/               vendored MagelightUI_API.h + MagelightUI_Mod.h at a pinned tag, with LICENSE
  src/                            Lodestar.dll
    core/                         settings store, theme, HUD visibility, surface registry, Magelight glue
    surfaces/
      notifications/              hook, classifier, queue, history buffer, its settings schema
  data/Magelight/Lodestar/        manifest.json, shared/tokens.css, shared/fonts/, views/ (build output)
  web/                            npm workspace
    packages/ui/                  @lodestar/ui: tokens, Svelte primitives, bridge stores
    packages/notifications/       the notification window and the history view
    packages/settings/            the settings panel
  tests/                          native unit tests (classifier, queue); page lint for the Ultralight CSS rules
  tools/                          deploy.ps1 (to the MO2 mod folder), package.ps1, harness pages
  docs/design/
  external/                       reference clones, gitignored
```

Decisions folded in: CMake + vcpkg as required; the same CommonLib fork and commit as Magelight (it is the only MIT line with 1.7.x format-5 address library support, and matching the host removes a variable); one DLL covering SE, AE and VR; built pages are generated into `data/Magelight/Lodestar/views/` by `@magelight/vite-plugin`; each later SkyUI surface adds one folder under `src/surfaces/` and one package under `web/packages/`.

### 4.2 Milestones

| # | Milestone | Done when |
|---|---|---|
| M0 | Skeleton and toolchain | `Lodestar.dll` builds, loads on SE 1.5.97 and AE 1.6.1170, logs its version, and acquires Magelight. `deploy.ps1` puts a working install in the MO2 mod folder. |
| M1 | Spikes that can kill the plan | (a) Hook spike: a log line per HUD message with type and text, on SE and AE, for Debug.Notification, item add/remove, console `additem`, skill up, quest update, shout, location discovery. This settles B versus C and the open items in 2.2. Swallowing type 1 leaves the rest of the HUD working. (b) Page spike: a Svelte page in a click-through `hud` view; hidden cost, first-show frame and arrival frame measured; Svelte transitions and the glass plate checked in the desktop harness. (c) A view's page links the shared `tokens.css` from a sibling folder of the same mod. (d) Nothing in the host hides `hud` views with the game HUD (confirm). |
| M2 | Core v0 | Surface registry with a working on/off switch per surface, settings store with file-watch reload, theme tokens, HUD-visibility service. Internal interfaces only. Unit tests for the store. |
| M3 | Notifications end to end | Every type-1 message appears in the Lodestar view and not in vanilla; queue held while the HUD is hidden; sounds and dedupe match vanilla; every failure path falls back to vanilla display. |
| M4 | Design pass | The window of section 2.5 in the Skyrim theme (section 7): open, row enter/exit/reflow, fade-out and reopen; category styling; reduced-motion setting. Page lint passes. |
| M5 | Settings | Position (default upper right), row duration, open and fade-out durations and the other timings of section 2.5, max visible, scale, opacity, per-category filter and style, theme, applied live. First through the JSON file, then through Core's settings panel (with gamepad navigation). |
| M6 | History | The history view of section 2.6: hotkey opens it in UI mode, scroll and category filter work with mouse, keyboard and gamepad, and it closes cleanly on Escape, the hotkey and load boundaries. |
| M7 | Compatibility, performance, packaging | Test matrix passes: SkyUI (including its upper-right active-effects widget), a `hudmenu.swf` replacer, TrueHUD, moreHUD, a HUD-fade mod, a notification-heavy mod list, save/load and cell-load boundaries. Budgets from 2.4 hold. FOMOD and mod page done. **The notifications module works in game.** |
| Later | VR; the centre banner family as its own module (if question 1 goes that way); more themes from the kit; per-source-mod filtering; a Papyrus API for rich notifications. | |

M6 is a nice-to-have: if it slips, M7 still ships the module without it.

---

## 5. Distribution: bundle Magelight or require it?

**Require it. Do not bundle.**

- `docs/DISTRIBUTION.md` calls requiring "the conservative choice for a third-party author, because requiring a separately-installed Magelight puts the redistribution on the Magelight project, not on you."
- Bundling makes Lodestar a distributor of Ultralight's runtime. Under the current terms a non-licensee may redistribute it only as authorized by the licensee and only as part of the licensed product (§2.6, §4.7), and a licence covers one application. Magelight's own file documents bundling as allowed, but a paid Lodestar carrying a runtime licensed to someone else under the Free tier is the least clear arrangement available, and the renamed-DLL permission is explicitly not ours.
- Requiring keeps Lodestar's download to its own files, and the MO2 two-copies problem DISTRIBUTION.md describes never involves us.
- I found no clause that puts an obligation on a product that requires an Ultralight-based host without including it. The terms bind the licensee and its authorized distributors.
- Our own obligations when requiring: keep Magelight's MIT notice with the vendored API headers, and set `minHost` to the lowest version we actually need.

Caveats. I am not a lawyer. The licence text that governs Magelight's own distribution is the "Free License Agreement v2" inside its release zip, which is not in the repository and which I have not read; the website now publishes "SDK License Agreement 2026-08". If Lodestar is paywalled, a short note to Severause before launch is cheap insurance, since Lodestar would be a paid product whose function depends on their free-tier-licensed host.

---

## 6. Open questions, most important first

1. ~~Does module 1 also take over the centre banners?~~ Decided: no. Module 1 owns the corner text stack only (type 1: Debug.Notification, item added/removed, engine status lines). The centre banner family (quests, objectives, skill increases, words of power, dragon souls, discoveries) stays vanilla and becomes its own module later. The tap is still built to see both.
2. ~~One DLL per module, or one DLL?~~ Decided: one DLL (section 3).
3. ~~Colour direction.~~ Decided: the game-themes kit, default Skyrim (section 7).
4. **Which Magelight version is public**, and what `minHost` are you willing to require? GitHub has tags through `v1.9.3` but no published releases, so the Nexus page is the only place to read it. Working value until you say otherwise: `minHost` 1.9.2, one floor for every Lodestar view. The notification window needs nothing newer than 1.7.0; the history view and the settings panel want 1.9.2 (content hit testing).
5. **VR**: in the first release or after? It needs its own hook verification (shifted message types, world-space HUD) and its own placement design.
6. **Settings UI**: Lodestar's own Magelight panel (my assumption), with JSON as the interim. Confirm no MCM, since MCM means SkyUI and an ESP.
7. **No-ESP rule**: may a module ship an ESP or Papyrus scripts at all? Module 1 needs neither.
8. **Vanilla behaviours**: keep the already-queued dedupe and the hold-while-HUD-hidden queue? (History is now planned: section 2.6.)
9. **Themes**: this document reads "use the kit, default Skyrim" as selectable themes with Skyrim shipped first and others added one at a time, as in Romantasy. Say so if you meant Skyrim only. Also: is history session-only or saved with the game?
10. **Names**: `Lodestar` as the modId and folder name, `Lodestar.dll`.

---

## 7. Visual direction: the game-themes kit, default Skyrim

Decided in review: Lodestar's look comes from the game-themes kit, and Skyrim is the default theme.

Same method as Romantasy: a kit theme is restated by hand as plain custom properties, because Ultralight reads no WOFF2, no `color-mix()` and no inner shadows, so the kit's own CSS and runtime cannot be vendored as they are.

- **Theme is a Core service.** Core stores the chosen theme, ships every converted theme's tokens in `shared/tokens.css` (default on `:root`, others under `html[data-theme="<id>"]`) with their fonts as WOFF, and tells each module page which theme is active over the bridge. Modules use the tokens and never hard-code a colour.
- **Skyrim first.** "Skyrim" here is the kit's `skyrim-se` entry, the one Romantasy calls Skyrim (the kit also has a separate classic `skyrim` entry). Other kit themes are added one at a time, each checked in game, as Romantasy does.
- **What a HUD window takes from a theme:** colours, type, corner radius, the frame (brackets, rules) and the motion curve. It does not take the kit's ambient scene (aurora drift, snow): a looping background on the HUD works against the idle budget and competes with the game.

The Skyrim tokens:

| Role | Value | Note |
|---|---|---|
| Canvas / surface / raised | `#07080a` / `#0e1013` / `#15181d` | |
| Plate (the "glass") | `rgba(8, 9, 11, .82)` | tinted and nearly opaque; no blur |
| Ink / secondary / muted | `#ffffff` / `#cfcfcf` / `#aeaeae` | |
| Hairline / bracket metal | `rgba(255,255,255,.14)` / `rgba(255,255,255,.48)` | 1px lines, 14px corner brackets drawn as background layers, not borders (avoids the wedge defect) |
| Rule | `linear-gradient(90deg, transparent, metal 15%, metal 85%, transparent)` | fades at both ends |
| Ice accent / deep ice | `#a9d4f5` / `#6fa8d6` | |
| Aurora | `#3fd6b0`, `#6a7dff` | the theme's two aura colours |
| Warm glint / loss | `#cfae74` / `#d26d62` | warning and failure |
| Type | Jost 300/400/500/600, WOFF, Latin subset, OFL | tracking `.025em`, heading weight 500, radius 2px |

Proposed use on the notification window: one charcoal plate with bracket corners, white type, and a fading rule between rows. Categories are marked with the theme's own roles (ice accent, warm glint, red), so they follow whichever theme is active. Motion is on `transform`/`opacity` only, with a reduced-motion setting. Text contrast is held to Romantasy's rule: 7:1 for body, 4.5:1 for muted.

A notification sits over the lit game world, not over a page background, so every colour above must be checked against bright snow and dark dungeons in M4. That is the main reason the plate is 82% opaque and not lighter.
