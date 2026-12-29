# Magic: message contract

The magic menu is the view `magic`, drawn by the page `web/packages/items`, which it shares with four other
menus. It stands in front of the engine's `MagicMenu`: the spells, powers and shouts the player knows and the
effects on the player, and what can be done with one: ready it, put it in a hand, make it a favorite. It is a
menu-shell page with the pad given to the page as actions. The game's own menu stays open behind the page,
unseen, with the Tab menu behind that.

Most of the contract is the same for all five menus and is in [items-shared.md](items-shared.md): `theme`,
`show`, a card, `items`, `select`, `use`, `favorite`, `close`, and how the page behaves. Only what is the
magic menu's own is here.

Plugin: `src/surfaces/magic/Magic.cpp`, over `src/surfaces/items/ItemMenu.cpp`; what it sends of the game's
list, `src/surfaces/magic/Rules.h` (tested in `tests/MagicTests.cpp`).
Stand-in: `web/packages/harness/src/menus/magic.js`, over `shared/items.js`.
Fixture: `web/packages/harness/fixtures/magic.json`.
Tests: `web/packages/harness/tests/magic.spec.js`.

## Game to page

### `show`

`state` is the same every time but for `closeKeys`.

| Field | Type | Meaning |
|---|---|---|
| `menu` | string | `"magic"`. |
| `title` | string | `"Magic"`. |
| `hands` | boolean | True. |
| `favorite` | boolean | True. |
| `unlock` | boolean | True: the player can spend dragon souls to unlock known shout words. |
| `closeKeys` | array of strings | The keys bound to Quick Magic, then those bound to the Tab menu, in the gameplay controls. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":["KeyP","Tab"],"favorite":true,"hands":true,"menu":"magic","title":"Magic","unlock":true}}
```

### `update`: the list

Sent when the shared contract says. `items` and `dragonSouls` (the player's whole unspent dragon souls from
`ActorValue::kDragonSouls`); each entry has fewer fields than an item of the other menus: no `count`, `value`,
`weight` or `mine`.

Only the entries the game's own menu shows are sent (`MagicRules::Listed`). The game lists every spell the
player has, the abilities too: the race's, and the hidden ones quests and mods give the player. It lists an
ability under no category (`filter` 0), and its own movie shows an entry only under a category whose flag it
has, "All" included, so an ability is never seen there. The plugin leaves out every entry with `filter` 0, and
every entry with no name. `index` stays the entry's place in the game's list, so the indexes sent skip those
left out.

| Field | Type | Meaning |
|---|---|---|
| `index` | unsigned integer | Its place in the game's list. |
| `text` | string | Its name. Never empty: an entry with no name is not sent. |
| `equipState` | unsigned integer | 0 not in use, 1 in use, 2 in the left hand, 3 in the right hand, 4 in both hands. |
| `favorite` | boolean | It is a favorite. |
| `enabled` | boolean | The game lets the player use it. A shout with no word unlocked is not. |
| `filter` | unsigned integer | The game's flags for the categories it is listed under. Never 0. |
| `type` | unsigned integer | The form type of the entry's form: 22 a spell or power, 119 a shout, and so on. 0 when the entry has no form. |

```json
{"dragonSouls":2,"items":[{"enabled":true,"equipState":2,"favorite":true,"filter":9,"index":0,"text":"Flames","type":22},{"enabled":true,"equipState":1,"favorite":true,"filter":65,"index":33,"text":"Unrelenting Force","type":119},{"enabled":true,"equipState":0,"favorite":false,"filter":256,"index":39,"text":"Resist Frost","type":18}]}
```

### `update`: a card

As in the shared contract. The game fills its own card for the entry's form (`ItemCard::SetForm`), and every
plain value of it is sent. `{}` for an entry with no form.

```json
{"card":{"castLevel":0,"castTime":0,"effects":"A gout of fire that does <font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>8</font> points per second. Targets on fire take extra damage.","magicSchoolName":"Destruction","name":"Flames","spellCost":14,"type":7},"of":0}
```

```json
{"card":{"dragonWord0":"Fus","dragonWord1":"Ro","dragonWord2":"Dah","effects":"Your Voice is raw power, pushing aside anything - or anyone - who stands in your path.","name":"Unrelenting Force","spellCost":"15, 20, 45","type":10,"unlocked0":true,"unlocked1":true,"unlocked2":true,"word0":"Force","word1":"Balance","word2":"Push"},"of":33}
```

### The categories

The page shows the list a category at a time, from `filter` (`web/packages/items/src/kinds.js`), as the game's
own menu does:

| Category | Flag | What is in it |
|---|---|---|
| All | every flag but 256 | Every spell, power and shout the player knows: not the active effects. The game's own "All" has the flag 0xFFFFFEFF. |
| Favorites | 1 | The favorite spells, powers and shouts. |
| Alteration, Illusion, Destruction, Conjuration, Restoration | 2, 4, 8, 16, 32 | The spells of the school. |
| Shouts | 64 | The shouts, those with no word unlocked too. |
| Powers | 128 | The powers and lesser powers: the race's, the DLC's and the mods'. |
| Effects | 256 | The active effects the game lists. |

## Page to game

`core` `ready`, and on `menu`: `painted`, `items`, `select`, `use`, `favorite` and `close`, as in the shared
contract. For this menu:

- `select|<index>` shows no 3D model: the game's magic menu has none.
- `use|<index>|-1` calls the movie's `ItemSelect` with no argument; `use|<index>|0` and `use|<index>|1` call
  it with the hand. The page does not send `use` for an entry that is not `enabled`.
- `favorite|<index>` works for a spell and a shout (form types 22 and 119): the plugin adds the form to the
  game's magic favorites or takes it out, and has the game list its entries again. For anything else nothing
  happens and no list is sent.
- `unlock|<index>` spends one dragon soul (`ModActorValue(kPermanent, kDragonSouls, -1.0f)`), unlocks the
  shout's next known-but-locked word (`PlayerCharacter::UnlockWord`), plays `UISkillNewShoutLearned`, and has
  the game list its entries again (updating `enabled`, `dragonSouls`, and the shout's card). For anything other
  than a shout with a known locked word, or with 0 dragon souls, nothing happens.
- `close` calls `CloseTweenMenu`, then `CloseMenu`: the Tab menu goes too.

`drop`, `transfer` and `takeall` do nothing, and the page does not send them. R and the pad's X unlock the next
locked word when a shout has one (after confirming, or warning when the player has no dragon souls), and do
nothing on spells, powers, effects, or fully-unlocked shouts.

```text
use|0|-1
use|12|1
favorite|12
unlock|33
```

## Game events

Those of the shared contract. What they look like here:

| What happens in the game | What the plugin does |
|---|---|
| A spell is learned or forgotten while the menu is open (a script). | Sends the list, once the game has listed its entries again. |
| An active effect begins or ends. | The same, if the game lists its entries again for it. |
| A spell, power or shout is readied or put away outside the page (a hotkey, a script). | The same: the entries' `equipState` in the new list. |
| The player presses the Quick Magic key or the Tab menu's. | The page sends `close` (the key is one of `closeKeys`). |

## Notes for phase 2

Besides the notes of the shared contract:

- **What the game lists**, seen in a game's log (2026-11-23): one list of 107 entries, the spells, powers and
  abilities the player has and the active effects, sorted by name. 90 of them had `filter` 0: abilities
  ("Nord Ancestry", "Combat Heal Rate", "Hunger Controller Spell", "XP Controller Ability" and the like), the
  first three with no name. These were all on the page's "All" until the plugin left them out. The rest were
  powers (128, a favorite one 129), one Illusion spell (4) and one active effect (256, form type 18, so an
  active effect is the magic effect). In the fixtures a power is a spell (form type 22) the stand-in knows to
  be spoken, a shout is 119, and an active effect is a magic effect (18). The `typical` scenario has abilities
  and nameless entries among the spells, as the game does.
- **The `filter` flags** are those of SkyUI's `Inventory.as` (`FILTERFLAG_MAGIC_*`): 1 favorites,
  2 alteration, 4 illusion, 8 destruction, 16 conjuration, 32 restoration, 64 shouts, 128 powers, 256 active
  effects, and "All" 0xFFFFFEFF. The game's log agrees for 1, 4, 128 and 256; the others, shouts among them,
  are not yet seen in a log.
- **Hidden active effects** (a magic effect flagged to be hidden in the UI): the game appears to leave them
  out of its list itself. In the log above the player had some ninety abilities and one active effect was
  listed. The plugin does not look at the effect's flags. To check in the game: that the Effects category
  holds what the game's own Active Effects category does, and no more.
- **`equipState`**: the stand-in puts a spell in the right hand on a plain press, or out of use when it was in
  use; in the hand asked for; and in both (4) when the other hand has it already. A power or a shout is 1,
  and the one that was in use before is 0. Whether the game says 1 for the voice is a guess.
- **A shout with no word unlocked** has `enabled` false, as the plugin's comment says. The page then does
  not send `use` for it. What the game does with `ItemSelect` on one is not known.
- **An active effect** can be selected like any entry. The page cannot tell it from a spell (it does not read
  `type`), so accept and F send `use` and `favorite` for it. The stand-in does nothing, as the plugin does
  nothing for `favorite`; that the game does nothing on `ItemSelect` for an effect is a guess. The page then
  asks for the list itself after 400 ms.
- **Whether the game lists its entries again when an effect begins or ends** with the menu open is not known.
  The stand-in's `effectGained` and `effectEnded` take it that it does.
- **`closeKeys`** is `["KeyP","Tab"]` in the fixtures: the game's default bindings, by memory.
- **The stand-in's events** besides the shared four: `effectGained`, `effectEnded`, and `equipChanged` (the
  first entry in use is no longer, or with none in use the first usable shout is).
- **Seen in the page**:
  - Tab is both the cancel key and one of `closeKeys`, so one press of it sends `close` twice.
  - On the pad there is no way to put a spell in a hand: the hints for 1 and 2 are the keyboard's only, and
    A always readies it the game's own way.
  - `spellCost` of a shout is a text of three numbers (`"15, 20, 45"`) in the fixtures and is drawn as
    written.
