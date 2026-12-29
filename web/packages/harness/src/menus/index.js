// Every menu the harness can open: its stand-in for the plugin (./<menu>.js), its fixture
// (../../fixtures/<menu>.json) and the page it draws with (../../../<page>/src/App.svelte).
// Adding a menu is adding the two files: nothing is listed by hand.
// A fixture is loaded when it is asked for: some are megabytes, and a stage needs only its own.
const games = import.meta.glob(['./*.js', '!./index.js'], { eager: true, import: 'default' });
const fixtures = import.meta.glob('../../fixtures/*.json', { import: 'default' });
const pages = import.meta.glob('../../../*/src/App.svelte', { import: 'default' });

const nameOf = (path) => path.split('/').pop().replace(/\.\w+$/, '');

export const menus = {};
for (const [path, game] of Object.entries(games)) {
  const id = nameOf(path);
  const fixture = Object.entries(fixtures).find(([file]) => nameOf(file) === id)?.[1];
  const page = Object.entries(pages).find(([file]) => file.split('/').at(-3) === game.page)?.[1];
  if (!fixture) console.error(`[harness] no fixtures/${id}.json for menus/${id}.js`);
  if (!page) console.error(`[harness] menus/${id}.js names the page "${game.page}", which no package has`);
  if (fixture && page) menus[id] = { id, ...game, loadFixture: fixture, loadPage: page };
}

// What the switcher lists: no code, only names.
export async function catalogue() {
  const listed = await Promise.all(
    Object.values(menus).map(async (menu) => {
      const fixture = await menu.loadFixture();
      return {
        id: menu.id,
        title: menu.title,
        kind: menu.kind,
        pad: menu.kind === 'menu' ? menu.pad : 'none',
        invented: fixture.invented !== false,
        scenarios: Object.entries(fixture.scenarios).map(([id, scenario]) => ({ id, label: scenario.label ?? id })),
      };
    }),
  );
  return listed.sort((a, b) => (a.kind === b.kind ? a.title.localeCompare(b.title) : a.kind === 'menu' ? -1 : 1));
}
