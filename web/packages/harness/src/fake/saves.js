// What the stand-ins that list saved games share (the Journal's, the main menu's): what the name of a save's
// file tells, and a picture for a save.

// What the name of a save's file tells (Saves.h, FromName): { kind, number, character, name, level, minutes,
// made }, or null for a name of another shape.
//   Save22_F1AE59CF_0_56756C6B7573_WhiterunBreezehome_000009_20261121201327_1_1
export function fromName(file) {
  const parts = String(file ?? '').replace(/\.ess$/, '').split('_');
  if (parts.length < 9) return null;
  const [kindAndNumber, character, , nameHex] = parts;
  const [played, made, level] = parts.slice(-4);
  const kind = /^(Autosave|Quicksave|Save)(\d+)$/.exec(kindAndNumber);
  if (!kind || !/^\d{3,}$/.test(played) || Number(played.slice(-2)) > 59 || !/^\d{14}$/.test(made) || !/^\d+$/.test(level)) return null;
  if (character.length !== 8 || nameHex.length % 2 || /[^0-9a-f]/i.test(nameHex) || !parts.slice(4, -4).join('_')) return null;
  const bytes = Uint8Array.from(nameHex.match(/../g) ?? [], (pair) => parseInt(pair, 16));
  return {
    kind: { Autosave: 'auto', Quicksave: 'quick', Save: 'save' }[kind[1]],
    number: Number(kind[2]),
    character,
    name: new TextDecoder().decode(bytes),
    level: Number(level),
    minutes: Number(played.slice(0, -2)) * 60 + Number(played.slice(-2)),
    made,
  };
}

// "YYYYMMDDhhmmss" as "YYYY-MM-DD hh:mm". The plugin puts it on the machine's clock; here it stays as it is,
// so a screenshot is the same wherever it is taken.
export const local = (made) => `${made.slice(0, 4)}-${made.slice(4, 6)}-${made.slice(6, 8)} ${made.slice(8, 10)}:${made.slice(10, 12)}`;

// A save's screenshot, as the plugin sends one: a data: URL of a PNG, the game's 320 by 192. No two saves'
// are alike: the sky is the colour of the file's name.
const pictures = new Map();
export function picture(file) {
  if (pictures.has(file)) return pictures.get(file);
  let hue = 0;
  for (const letter of file) hue = (hue * 31 + letter.charCodeAt(0)) % 360;
  const canvas = Object.assign(document.createElement('canvas'), { width: 320, height: 192 });
  const pen = canvas.getContext('2d');
  const sky = pen.createLinearGradient(0, 0, 0, 192);
  sky.addColorStop(0, `hsl(${hue}, 35%, 22%)`);
  sky.addColorStop(0.62, `hsl(${(hue + 40) % 360}, 45%, 58%)`);
  sky.addColorStop(0.63, `hsl(${(hue + 150) % 360}, 18%, 24%)`);
  sky.addColorStop(1, `hsl(${(hue + 150) % 360}, 22%, 9%)`);
  pen.fillStyle = sky;
  pen.fillRect(0, 0, 320, 192);
  pen.fillStyle = `hsl(${(hue + 150) % 360}, 16%, 17%)`;
  pen.beginPath();
  pen.moveTo(0, 122);
  for (let x = 0; x <= 320; x += 40) pen.lineTo(x, 122 - ((hue * (x + 7)) % 53));
  pen.lineTo(320, 122);
  pen.fill();
  pictures.set(file, canvas.toDataURL('image/png'));
  return pictures.get(file);
}
