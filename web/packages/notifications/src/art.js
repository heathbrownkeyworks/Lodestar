// Which painted icon a notification is drawn with. The game hands over a line as text and nothing else, so the
// plugin tells what it can without reading the language: the line ends in the game's own word for an item
// added ("added"), or for an item removed ("removed"). There is no icon for an item removed, so that line
// and every other are drawn with the lantern.
const byKind = {
  added: 'item-added',
};

// kind: the word the plugin sends before the line on 'notify', or nothing.
export const artOf = (kind) => byKind[kind] ?? 'info';

// Every icon artOf can answer with, for the test that each is one there is a file for.
export const used = ['info', ...Object.values(byKind)];
