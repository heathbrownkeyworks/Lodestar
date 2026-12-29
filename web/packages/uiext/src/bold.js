// A mod's text with <b> and </b> in it, as pieces to draw: [{ text, bold }]. The mods that write <b> (Biggie Traits'
// descriptions, from its script) mean bold and nothing else; every other tag stays as the text it is, and an
// unclosed <b> bolds to the end. No markup is ever run.
export function parts(text) {
  const pieces = [];
  let bold = false;
  for (const piece of String(text ?? '').split(/(<\/?b>)/i)) {
    if (/^<b>$/i.test(piece)) bold = true;
    else if (/^<\/b>$/i.test(piece)) bold = false;
    else if (piece) pieces.push({ text: piece, bold });
  }
  return pieces;
}
