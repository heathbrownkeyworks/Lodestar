# Subtitles: message contract

The subtitle is the view `subtitles`, drawn by the page `web/packages/subtitles`: the line an actor speaks.
It is a fullscreen, click-through view on the HUD layer. The page draws the line centred, 132 full units up
from the foot of the screen (a unit is a 1080th of the screen's height; the line itself is drawn at the UI
scale), in the dialogue menu's manner: the speaker's name in silver capitals between two fine wings, the
words under it, on a band of shade with no edge (soft at its top and foot, thinning out over a long way to
each side). A line with no speaker has a point of light in place of the name. The plugin shows
the view when the game hands its HUD movie a line and the page takes it.

When the game hides the subtitle or switches subtitles off, the plugin sends an empty text and leaves the
view up: the page lets the line go (the words lift away, then the name dims and its wings draw in, then the
shade goes, about 0.6 s) and says `idle` when it draws nothing. The plugin hides the view then. When the
surface is switched off, the view is hidden at once.

How the page moves from line to line:

| What comes | What the page does |
|---|---|
| A line from the speaker whose line is up | The name and its wings stay; the words lift away (0.16 s) and the new ones rise in. |
| A line from another speaker, or with no speaker | The line that was up leaves while the new one comes in, in the same place; the new words wait 0.2 s for the old to clear. |
| A line while the last is still leaving | The same: the leaving line goes on leaving under the new one. |
| An empty text | The line leaves; then `idle`. |

A line that is leaving is never the page's live line. Leaving lines are taken out by a timer, and one whose
time is long past is dropped at once when the next text comes (the view may have been hidden with the page's
timers held), so nothing of an old line is drawn when the view comes up again. With "reduce motion" asked of
the browser, everything fades where it stands.

Plugin: `src/surfaces/subtitles/Subtitles.cpp`.
Stand-in: `web/packages/harness/src/menus/subtitles.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `subtitle`

One line, or an empty text when the plugin hides the view. Not JSON: the text exactly as the game gave it to
its HUD movie's `ShowSubtitle`, marked up for that movie.

| Part | Type | Meaning |
|---|---|---|
| the whole text | string | The speaker's name in a `<font>` tag, then the line. A line with no speaker has no tag. The text may hold other markup and entities (`<b>`, `&nbsp;`, `&amp;`). |

```text
<font color='#BDBDBD'>Lydia</font>: I am sworn to carry your burdens.
```

The view is shown with a line. A new line may come while another is up: it takes its place. An empty text
does not hide the view: the page answers it with `idle`. What was sent last is sent again if the host
replaces the page while the view is shown.

The page reads the speaker from the first `<font>` tag at the start of the text and takes the rest as the
line. It draws text only: tags are dropped, and `&nbsp;`, `&lt;`, `&gt;` and `&amp;` are turned into their
characters. A line that is empty once that is done draws nothing, and is let go like an empty text. The
words wrap inside 860 units at the UI scale (about seventy-five letters to a line, at any scale); a line of
more than 260 characters is set a size smaller (22 units, from 25, at the UI scale). A word longer than the
line is broken. A name too long for one line ends in an ellipsis.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`.

### `idle`

The page draws nothing: the last line it had has left, after an empty text (or a line that reads as
nothing). The text is the last text the page was sent on `subtitle`, exactly as it came: an empty text
after the plugin's empty text, or the game's text of a line that read as nothing (`<font color='#BDBDBD'>Lydia</font>: `).

The plugin hides the view if that is still the last text it sent. If it has sent a line since, the answer is
late and the view stays up. The page sends nothing else.

### `letterbox` (optional, game to page)

Sent while Cinematic Conversation Camera (`SceneDirector.dll`) is loaded with letterbox bars enabled and actively
framing a filmed NPC-to-NPC conversation (`PhotoMode_IsActive >= 1`) or an open `Dialogue Menu`: the bar height as
a fraction of screen height (e.g. `"0.12"`), or `"0.0000"` once the bars retract. The page lifts `.speech` clear of
the bottom bar (`max(132, bar + 24)` full units) and leaves it at `132` otherwise.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The game shows a subtitle (`ShowSubtitle(text)`). | If the movie's own switch for subtitles is not off, sends `subtitle` and shows the view. The game's movie does not draw the line. |
| The game hides the subtitle (`HideSubtitle()`). | If the line on screen is the page's, sends an empty text on `subtitle` and leaves the view up. The movie's own function runs as well. |
| The page says `idle` with the last text it was sent. | Hides the view. |
| The game switches subtitles off (`SetSubtitlesEnabled(false)`). | Fades out any visible page card while remembering the active line until `HideSubtitle()`. Lines that arrive while subtitles are off are also held by the plugin and kept out of the HUD movie's `SubtitleText` so vanilla text cannot flash later. |
| The game switches subtitles back on (`SetSubtitlesEnabled(true)`). | Updates `SubtitleText.enabled = true` while keeping vanilla `SubtitleText` empty and hidden. If a line is still active (e.g. exiting `Dialogue Menu` before an NPC finishes speaking), shows it on Lodestar's view. |
| The player switches the surface off. | Hides the view at once. The game's movie draws the lines from then on. |
| The page is not ready when a line comes. | Leaves the line to the game's movie. |

Hiding the view (on `idle`, or when the surface is switched off) also sends an empty text on `subtitle`; the
page answers it with `idle` again, which changes nothing. The plugin plays no sound for this view. How long a line
stays is the game's: the page has no timer.

## Notes for phase 2

- **The markup is guessed.** The fixture writes a line as `<font color='#BDBDBD'>Name</font>: line`. The
  plugin passes the game's text on untouched, so the code does not say what the tag looks like, whether a
  colon follows it, or what a line with no speaker looks like. The page's reading of the speaker depends on
  this and wants a capture.
- **The game's switch is not on the stage.** The stand-in has no event for subtitles being switched off in
  the game's options, nor for the surface being switched off: its `over` event is `HideSubtitle`.
- **Timing is the stand-in's.** In the game a line stays until the game hides it or shows the next. The
  stand-in's `conversation` event shows each line for `holdMs` (3500 unless the scenario says otherwise), a
  number of its own; its `quick` event cuts each line short after `quickMs` (300).
- **A page that never says `idle`** leaves the view up and empty (click-through, so nothing is lost but the
  cost of an idle view) until the surface is switched off. The plugin has no timer for it.
- **A late `idle`.** If a line comes and is over again while the page is still letting the one before go,
  the first `idle` carries an empty text that matches the plugin's last, and the view is hidden before the
  second line has finished leaving. Its fade is cut short; nothing stale is left.
- **General and dialogue subtitles.** Whether a line is shown at all is the game's choice, from its two
  subtitle options. The plugin sees only the lines the game decides to show.
