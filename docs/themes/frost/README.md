# Frost

One of Lodestar's four themes (id `frost`, shipped 2026-12-02). The lightest glass, with a faint cool tint and
Lodestar's ice as its one accent: a plate is an open frame (a top hairline lit at the left, a left hairline fading as it
falls), slim upright bars wherever Lodestar sets a diamond, and a slow light travelling along the top of a plate with a
list.

- The theme: `data/Magelight/Lodestar/shared/themes/frost.css`, imported in `shared/tokens.css` and listed in
  `kThemes` (src/core/Theme.cpp), the kit's `themes.js` and the harness's theme row.
- `NOTES.md`: the designer's notes, with the hooks it draws through and the risks left.
- `shots/`: how it looked as a candidate, before it was moved onto the hooks.

Its travelling light runs on every plate with a list, since CSS cannot tell which one has the keys (a `data-keys` mark
on the active Panel would make it exact).
