// One menu on a stand-in for the screen: stage.html?menu=<id>&scenario=<id>
//   &backdrop=dungeon|snow|tundra|title|worldmap|loading|black   what stands in for the game behind the page (default: the menu's own, or dungeon)
//   &input=pad                            start with the keyboard standing in for the pad
//   &theme=<id>                           the theme Core names (default skyrim)
//   &shift=<json>                         the HUD parts the player has moved, as Core sends them with the theme:
//                                         { "<part>": [dx, dy] } in full units (docs/contracts/widgets.md, "Parts")
// The browser window is the screen: size it to the resolution wanted.
//
// What the stage does is what the plugin's shared code does around a page (src/core in the plugin):
//   every page   answers 'core' 'ready' with 'theme'
//   a menu       the menu shell (MenuShell.h): 'show' with the keys and the state each time the page comes
//                up, 'update' while it is up, and from the page on 'menu': 'painted|<n>', 'close', and
//                anything else for the menu's own code
//   a HUD view   its own channels, shown and hidden by its code (HudView.h)
// The menu's own code is its stand-in in src/menus, fed from its fixture. README.md says how to write one.
//
// window.__harness is how the switcher and the tests drive it.
import { mount } from 'svelte';
import { createFakeBridge } from './fake/bridge.js';
import { createInput } from './fake/input.js';
import { menus } from './menus/index.js';

const params = new URLSearchParams(location.search);
const menuId = params.get('menu');
const menu = menus[menuId];
const inner = params.has('inner');
const root = document.getElementById('app');

// The game's default menu keys, as the plugin reads them from the control map (InputMap::MenuKeys).
const defaultKeys = {
  up: ['KeyW'],
  down: ['KeyS'],
  left: ['KeyA'],
  right: ['KeyD'],
  accept: ['KeyE'],
  cancel: ['Tab'],
};

function fail(text) {
  const note = document.createElement('pre');
  note.className = 'harness-fail';
  note.textContent = text;
  document.body.replaceChildren(note);
  throw new Error(text);
}

if (!menu) fail(`No menu "${menuId}". There is: ${Object.keys(menus).join(', ') || 'none'}`);
const fixture = await menu.loadFixture();
const scenarioId = params.get('scenario') ?? Object.keys(fixture.scenarios)[0];
const scenario = fixture.scenarios[scenarioId];
if (!scenario) fail(`"${menuId}" has no scenario "${scenarioId}". There is: ${Object.keys(fixture.scenarios).join(', ')}`);

if (!inner) document.body.dataset.backdrop = params.get('backdrop') ?? menu.backdrop ?? 'dungeon';

const view = menu.view ?? { fullscreen: true };
if (!view.fullscreen && !inner) {
  // A view smaller than the screen is a window of its own in the game: its page measures itself against the
  // view, not the screen. So it gets a frame of the view's size, where the game puts it.
  const frame = document.createElement('iframe');
  frame.className = 'harness-view';
  frame.src = `${location.pathname}?${params}&inner=1`;
  const [vertical, horizontal] = { topLeft: ['top', 'left'], topRight: ['top', 'right'], bottomLeft: ['bottom', 'left'], bottomRight: ['bottom', 'right'] }[
    view.anchor ?? 'topLeft'
  ];
  Object.assign(frame.style, { [vertical]: `${view.y}px`, [horizontal]: `${view.x}px`, width: `${view.w}px`, height: `${view.h}px` });
  root.replaceWith(frame);
  // The frame's stage is this one's: read each time, as it is there only once the frame has its fixture.
  Object.defineProperty(window, '__harness', { get: () => frame.contentWindow?.__harness });
} else {
  run();
}

function run() {
  const isMenu = menu.kind === 'menu';
  const log = [];
  // A menu, as the menu shell has it: 'closed'; 'page', up with the keyboard; 'aside', down with the menu still
  // open under it (a message box is above); 'lent', up without the keyboard (the game is reading a press).
  // A HUD view is 'page' while shown and 'closed' while hidden.
  let state = 'closed';
  let opens = 0;
  let shownAt = 0;
  let escapeHeld = false;
  let keysTaken = false; // a HUD view that has asked the host for the keys and the mouse (game.takeKeys)
  let box = null; // the message box above the page: { text, buttons, answer(index) }
  let scene = null; // what the game draws under the page (game.scene)
  const scenes = { head: new URL('./backdrops/head.svg', import.meta.url).href };
  let painted;
  const ready = new Promise((resolve) => (painted = resolve));

  const tell = (message) => window.top.postMessage({ harness: true, ...message }, location.origin);
  const visible = () => state === 'page' || state === 'lent';

  function record(entry) {
    log.push(entry);
    tell({ log: entry });
  }

  function become(next) {
    state = next;
    root.style.visibility = visible() ? 'visible' : 'hidden';
    tell({ up: visible(), state });
  }

  const fake = createFakeBridge({ viewName: menuId, onSend, log: record });

  const input = createInput({
    style: isMenu ? menu.pad : (menu.pad ?? 'none'),
    padAction: fake.padAction,
    isUp: () => state === 'page' && (isMenu || keysTaken),
    escapeHeld: () => escapeHeld,
    hostEscape() {
      if (!isMenu) {
        fake.note('Escape or B ended UI mode in the host: the view has no keys');
        giveKeys();
        sim.keysLost?.();
        return;
      }
      fake.note('Escape or B ended the menu in the host: the game closes it');
      close();
    },
    // F4 opens the menu. A number answers the message box that is up, as a click on its button does.
    onHarnessKey(code) {
      const index = Number(/^(?:Digit|Numpad)(\d)$/.exec(code)?.[1]) - 1;
      if (code === 'F4') open();
      else if (box && index >= 0 && index < box.buttons.length) box.answer(index);
    },
    note: fake.note,
  });

  // What the menu's stand-in is given to answer the page with.
  const game = {
    // A menu: something more for the page while it is up (MenuShell::Update). Dropped when it is not.
    update(message) {
      if (state === 'page') fake.deliver('update', message);
    },

    // A menu: the game closed it.
    close,

    // A menu: the page comes up again with the state as it is now, as after a message box above it closed.
    reopen: open,

    // A menu: the game opens a message box above the page, which steps aside for it. Resolves with the index
    // of the button the player chose. The page stays down afterwards: call reopen() or close().
    messageBox(text, buttons = ['OK']) {
      if (state === 'closed') return Promise.resolve(-1);
      input.releaseAll();
      become('aside');
      fake.note(`the game opens a message box above the page: "${text}" [${buttons.join('] [')}]`);
      return new Promise((resolve) => {
        const dialog = document.createElement('div');
        dialog.className = 'harness-box';
        const words = document.createElement('p');
        words.textContent = text;
        dialog.append(words);
        const answer = (index) => {
          if (box?.dialog !== dialog) return;
          dialog.remove();
          box = null;
          fake.note(`message box: "${buttons[index]}"`);
          resolve(index);
        };
        buttons.forEach((label, index) => {
          const button = document.createElement('button');
          button.textContent = `${index + 1}  ${label}`;
          button.addEventListener('click', () => answer(index));
          dialog.append(button);
        });
        const tag = document.createElement('small');
        tag.textContent = "the harness's stand-in for the game's message box";
        dialog.append(tag);
        document.body.append(dialog);
        box = { text, buttons, answer, dialog };
        tell({ box: { text, buttons } });
      });
    },

    // A menu: the game reads the next press itself (a key to bind). The page stays up without the keyboard
    // (MenuShell::LendKeys) until the press comes, which this resolves with: a key's code ('KeyG'), or
    // 'pad:<control>'. Nothing the page says is heard meanwhile.
    readKey() {
      if (state !== 'page') return Promise.resolve('');
      input.releaseAll();
      become('lent');
      fake.note('the game is reading the next press itself: the page has no keys');
      return new Promise((resolve) => {
        input.grab((press) => {
          if (state === 'lent') become('page');
          fake.note(`the game read "${press}": the page has the keys back`);
          resolve(press);
        });
      });
    },

    // A HUD view: this on a channel, and the view is shown (HudView::Show).
    show(channel, payload) {
      fake.deliver(channel, payload);
      if (state !== 'page') become('page');
    },

    // A HUD view: an empty message on the channel, and the view is hidden (HudView::Hide).
    hide(channel) {
      if (state !== 'page') return;
      if (channel) fake.deliver(channel, '');
      giveKeys();
      become('closed');
    },

    // A view of the page that takes input while it is up (the map's location search): it asks the host for
    // UI mode, and has the keys, the pad (as the stand-in's pad style) and the mouse until giveKeys. Escape and
    // B end it in the host unless the page holds Escape: the stand-in hears that as keysLost().
    takeKeys() {
      if (isMenu || keysTaken) return;
      keysTaken = true;
      root.style.pointerEvents = '';
      fake.note('the view has the keys and the mouse (UI mode)');
    },

    // It gives them back.
    giveKeys,

    // Anything else to the page, on any channel.
    send: fake.deliver,

    // A line in the log: what the game would do that the harness cannot show (a sound, a menu opening).
    note: fake.note,

    // A picture the game draws itself under the page, at rect = { left, top, width, height } in CSS pixels, fitted
    // and centred: 'head', skee's sculpt head (the plugin draws img://headMesh there). null takes it away.
    scene(picture, rect) {
      scene?.remove();
      scene = null;
      if (!picture || !rect) return;
      const url = scenes[picture];
      if (!url) throw new Error(`game.scene: no picture "${picture}". There is: ${Object.keys(scenes).join(', ')}`);
      scene = document.createElement('div');
      scene.className = 'harness-scene';
      Object.assign(scene.style, {
        left: `${rect.left}px`,
        top: `${rect.top}px`,
        width: `${rect.width}px`,
        height: `${rect.height}px`,
        backgroundImage: `url("${url}")`,
      });
      root.before(scene);
    },
  };

  const sim = menu.start(structuredClone(scenario.data ?? {}), game) ?? {};

  function giveKeys() {
    if (!keysTaken) return;
    input.releaseAll();
    keysTaken = false;
    escapeHeld = false;
    root.style.pointerEvents = 'none';
    fake.note('the view gave up the keys and the mouse');
  }

  function open() {
    if (!isMenu || visible() || box) return;
    escapeHeld = false;
    shownAt = performance.now();
    become('page');
    fake.deliver('show', { open: ++opens, keys: { ...defaultKeys, ...scenario.keys }, state: sim.state?.() ?? {} });
  }

  function close() {
    if (!isMenu || state === 'closed') return;
    input.releaseAll();
    input.grab(null);
    box?.dialog.remove();
    box = null;
    become('closed');
    // As the menu shell does when the engine's menu closes.
    fake.deliver('hide', '');
    sim.closed?.();
    fake.note('the menu is closed (F4 opens it again)');
  }

  function onSend(channel, text) {
    if (channel === '__escapecapture') {
      escapeHeld = text === '1';
    } else if (channel === 'core') {
      if (text !== 'ready') return;
      // The plugin's UI scale (Core::kUiScale); ?scale= tries another.
      fake.deliver('theme', { theme: params.get('theme') ?? 'skyrim', scale: Number(params.get('scale') ?? 0.8), shift: JSON.parse(params.get('shift') ?? '{}') });
      if (isMenu) open();
      else {
        sim.ready?.();
        painted();
      }
    } else if (isMenu && channel === 'menu') {
      if (text.startsWith('painted|')) {
        fake.note(`open #${text.slice(8)} painted ${Math.round(performance.now() - shownAt)} ms after it was shown`);
        painted();
      } else if (state !== 'page') {
        fake.note(`not heard, as in the game while the page is down or its keys are lent: ${text}`);
      } else if (text === 'close') {
        fake.note('the page asked to close: the game closes the menu');
        close();
      } else {
        sim.onPage?.(text);
      }
    } else {
      sim.onSend?.(channel, text);
    }
  }

  window.__harness = {
    menu: menuId,
    scenario: scenarioId,
    kind: menu.kind,
    pad: isMenu ? menu.pad : 'none',
    log,
    ready,
    // The page is on screen.
    isUp: visible,
    state: () => state,
    // A HUD view has the keys and the mouse (game.takeKeys).
    hasKeys: () => keysTaken,
    open,
    close,
    input,
    // Core sends another theme, as when the player picks one in Lodestar's settings: the page switches in place.
    theme(id) {
      fake.deliver('theme', { theme: id, scale: Number(params.get('scale') ?? 0.8), shift: JSON.parse(params.get('shift') ?? '{}') });
    },
    deliver: fake.deliver,
    // The message box above the page, if one is: { text, buttons }. answer(index) presses a button.
    box: () => (box ? { text: box.text, buttons: box.buttons } : null),
    answer: (index) => box?.answer(index),
    events: () => (sim.events ?? []).map(({ id, label }) => ({ id, label })),
    // Has the game do something, as it would on its own: a quest moves on, an item arrives.
    event(id) {
      const event = (sim.events ?? []).find((e) => e.id === id);
      if (!event) throw new Error(`"${menuId}" has no event "${id}"`);
      fake.note(`game event: ${event.label}`);
      event.run();
    },
    // What the page has sent, oldest first: every message, or those on one channel as their text.
    sent: (channel) =>
      log.filter((e) => e.way === 'toGame' && (!channel || e.channel === channel)).map((e) => (channel ? e.text : { channel: e.channel, text: e.text })),
    // What the page was sent on a channel, oldest first, as text.
    received: (channel) => log.filter((e) => e.way === 'toPage' && e.channel === channel).map((e) => e.text),
  };

  if (params.get('input') === 'pad') input.setKeyboardAsPad(true);
  if (!isMenu) root.style.pointerEvents = 'none'; // click-through, as every HUD view is
  root.style.visibility = 'hidden'; // a view is hidden until its code shows it

  // Ultralight (WebKit 615) has no HTMLMediaElement, which Svelte 5 reads when it starts: as each page's main.js.
  globalThis.HTMLMediaElement ??= class HTMLMediaElement {};

  menu.loadPage().then((App) => {
    mount(App, { target: root });
    tell({ mounted: { menu: menuId, scenario: scenarioId, events: window.__harness.events() } });
  });
}
