# The character menu: Compare and OBody, set aside

Lodestar's character menu (`docs/contracts/racemenu.md`) has every feature of Lifecast's (the reference
model), except two deferred items recorded here.
whether he wants them: "I'm not sure I want to use them." This document keeps what is known, so the work can
start from here without researching again. Nothing below is built.

Hold still, the third feature that was left out, is being built (2026-11-25).

## Compare

**What the player gets.** A second figure beside the character, as the character was when the menu opened: the
"before" next to the "after" being edited. A switch on the stage strip turns it on and off; the camera frames
both.

**What the contract already has.** `stage.compare` in the model (present only where the plugin can make the
figure; the page shows the switch only then), and `compare|<0 or 1>` from the page. The page needs nothing
else for a first version. Turning and moving the copy (Lifecast has both) would need two more messages.

**How Lifecast does it, and what it measured in the game** (its `plugin-skse/src/Edit/Compare.h` and `.cpp`,
2,365 lines; GPL, so the facts are reused and not its code):

- The copy is a duplicate of the player's own actor base (`CreateDuplicateForm`), placed beside the player, its
  face copied with skee's preset functions: the player's look saved with `SavePreset` to a temporary `.jslot`
  and loaded on the copy with `LoadPreset`.
- **It must be made while the RaceSex Menu and the console are closed.** A copy made with the menu open does not
  draw. So it is made on a tick before the menu is first opened in a session, and kept, culled (not drawn and
  not animated) until the switch is on.
- **It is never deleted and never moved to another cell.** Deleting it broke the next duplicate and crashed the
  game; one moved to another cell and back never drew again. One copy per game session, in the player's cell;
  a menu opened in another cell has no copy, and the switch says so.
- **Clothes are not copied by the duplicate**: what the player wears is equipped on the copy by hand, and again
  after Undress.
- The copy does not animate (it takes no idle from its behavior graph), so it stands still.
- It is removed before a save, and not written to the save.
- The cost is about two percent of a frame while it is shown, nothing while culled.
- With HDT-SMP, the preset load onto the copy crashed inside skee for some players; Lifecast points them to the
  SMP-NPC crash fix.

**Size.** Large: the copy's life across the session, its clothes, framing two figures with the camera (the
centring Lodestar has today aims at one pair of eyes), and the crash risk above. Most of the risk is in-game
behaviour that can only be found by testing.

**Open questions.** Whether "before" should be the look at the opening, or a look the player pins
("compare with this"), and whether the copy is worth the crash risk with SMP hair.

## OBody presets

**What the player gets.** In the Body tab, OBody NG's body presets as a list; choosing one applies it to the
character at once, as OBody's own menu does.

**What the contract already has.** `bodyPresets` in the model (`{names, current}`, present only when OBody is
installed) and `body|<name>` from the page. The page does not draw `bodyPresets` yet: a list in the Body tab, or
a row that opens a picker like the head parts, is what it needs.

**How Lifecast does it** (`plugin-skse/src/Core/ObodyLink.h` and `.cpp`, `Edit/Body.cpp`):

- OBody NG has a C++ plugin interface. It is asked for with SKSE messaging at `kPostPostLoad`: a
  `RequestPluginInterface` message sent to "OBody"; OBody writes the interface pointer back. The pointer may come
  minutes before OBody is ready (Lifecast measured 63 s and almost 4 min), so it is used only after OBody sends
  its `OBodyIsReady` event and until `OBodyIsNoLongerReady`.
- Check that `OBody.dll` is loaded before sending the message, so a player without OBody gets no warning in
  Lodestar's log.
- The calls: `GetPresetNames` (the list, sorted by name for the page), `GetPresetAssignedToActor` (the current
  one), and `AssignPresetToActor` with `ForceImmediateApplicationOfMorphs`.
- OBody's API header is MIT-licensed in OBody NG's repository; Lodestar would vendor it under `extern/`.

**Size.** Small to medium: the interface handshake, three calls, and a list on the page. No crash risk is known.

**Open questions.** Whether to defer to OBody's own menu for this, and whether a body preset
chosen here should be saved in RaceMenu presets (OBody keeps its own assignments; a `.jslot` does not hold them).
