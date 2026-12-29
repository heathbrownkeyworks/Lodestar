// The host's input rules, for a page in a browser.
//
// The keyboard reaches the page as it is, but for Escape: the host ends the menu on Escape and the page
// never sees it, unless the page holds Escape (it sent '__escapecapture' '1').
//
// The pad comes from the browser's Gamepad API, or from the keyboard standing in for it (F2 turns that on
// and off) so everything can be tried with no controller:
//   arrows  d-pad          W A S D  left stick      Enter, Space  A       Backspace, Escape  B
//   X  X    Y  Y           Q  LB    E  RB           Z  LT         C  RT
// How it reaches the page is the view's pad style, as in the game (MenuShell::Pad):
//   'keys'     the host types it: the d-pad and left stick are the arrow keys, A is Enter, B is Escape
//   'actions'  the page's pad listeners get { control, action, phase }; B follows Escape's rule
//   'none'     a HUD view: no keys and no pad
// <html data-ml-input> says which was used last: 'gamepad' or 'keyboardMouse'.
import { padBindings } from './bridge.js';

// The host's timing for a held direction (GamepadCore.h).
const repeatDelayMs = 350;
const repeatIntervalMs = 90;

const actionOf = Object.fromEntries(Object.entries(padBindings).map(([action, control]) => [control, action]));
const stickAction = { stickUp: 'up', stickDown: 'down', stickLeft: 'left', stickRight: 'right' };
const directions = new Set(['dpadUp', 'dpadDown', 'dpadLeft', 'dpadRight', ...Object.keys(stickAction)]);

// 'keys' style: what the host types for a control.
const typed = {
  dpadUp: 'ArrowUp',
  dpadDown: 'ArrowDown',
  dpadLeft: 'ArrowLeft',
  dpadRight: 'ArrowRight',
  stickUp: 'ArrowUp',
  stickDown: 'ArrowDown',
  stickLeft: 'ArrowLeft',
  stickRight: 'ArrowRight',
  south: 'Enter',
  east: 'Escape',
};

// The keyboard standing in for the pad.
const standIn = {
  ArrowUp: 'dpadUp',
  ArrowDown: 'dpadDown',
  ArrowLeft: 'dpadLeft',
  ArrowRight: 'dpadRight',
  KeyW: 'stickUp',
  KeyS: 'stickDown',
  KeyA: 'stickLeft',
  KeyD: 'stickRight',
  Enter: 'south',
  Space: 'south',
  Backspace: 'east',
  Escape: 'east',
  KeyX: 'west',
  KeyY: 'north',
  KeyQ: 'leftShoulder',
  KeyE: 'rightShoulder',
  KeyZ: 'leftTrigger',
  KeyC: 'rightTrigger',
};

// The standard mapping of the Gamepad API.
const buttons = [
  'south', 'east', 'west', 'north', 'leftShoulder', 'rightShoulder', 'leftTrigger', 'rightTrigger',
  'back', 'start', 'leftThumb', 'rightThumb', 'dpadUp', 'dpadDown', 'dpadLeft', 'dpadRight',
];

// style: 'keys' | 'actions' | 'none'
// padAction(input): hands a pad input to the page's listeners
// isUp(): the page has the keyboard (the menu is open)
// escapeHeld(): the page holds Escape
// hostEscape(): Escape or B ended the menu in the host
// onHarnessKey(code): a key that is the harness's own: F4, and any key pressed while the page is not up
export function createInput({ style, padAction, isUp, escapeHeld, hostEscape, onHarnessKey, note }) {
  const html = document.documentElement;
  const own = new WeakSet(); // the key events this module typed
  const down = new Map(); // control: its repeat timer, while held
  let keyboardAsPad = false;
  let grabbed = null; // the game reads the next press itself: it goes here and nowhere else

  const device = (name) => {
    if (html.dataset.mlInput !== name) html.dataset.mlInput = name;
  };
  device('keyboardMouse');

  function type(kind, code, repeat = false) {
    const event = new KeyboardEvent(kind, { code, key: code, bubbles: true, cancelable: true, repeat });
    own.add(event);
    (document.activeElement ?? document.body).dispatchEvent(event);
  }

  function emit(control, phase) {
    if (style === 'keys') {
      const code = typed[control];
      if (!code) return;
      if (phase === 'release') type('keyup', code);
      else if (code === 'Escape' && !escapeHeld()) hostEscape();
      else type('keydown', code, phase === 'repeat');
    } else if (style === 'actions') {
      const action = stickAction[control] ?? actionOf[control] ?? 'none';
      if (action === 'cancel' && !escapeHeld()) {
        if (phase === 'press') hostEscape();
        return;
      }
      const name = control in stickAction ? 'leftStick' : control;
      padAction({ control: name, action, phase, value: phase === 'release' ? 0 : 1, x: 0, y: 0, dt: 0 });
    }
  }

  function press(control) {
    if (grabbed) {
      take(`pad:${control.replace(/^stick/, 'dpad')}`);
      return;
    }
    if (down.has(control) || !isUp()) return;
    device('gamepad');
    emit(control, 'press');
    let timer = 0;
    if (directions.has(control)) {
      const again = () => {
        emit(control, 'repeat');
        down.set(control, setTimeout(again, repeatIntervalMs));
      };
      timer = setTimeout(again, repeatDelayMs);
    }
    down.set(control, timer);
  }

  function release(control) {
    if (!down.has(control)) return;
    clearTimeout(down.get(control));
    down.delete(control);
    if (isUp()) emit(control, 'release');
  }

  function take(press) {
    const heard = grabbed;
    grabbed = null;
    heard(press);
  }

  function releaseAll() {
    for (const control of [...down.keys()]) release(control);
  }

  // Before the page's own listeners: this one is added first, and in the capture phase.
  function onKey(event) {
    if (own.has(event)) return;
    const isDown = event.type === 'keydown';

    if (event.code === 'F2' || event.code === 'F4') {
      event.preventDefault();
      event.stopImmediatePropagation();
      if (!isDown || event.repeat) return;
      if (event.code === 'F2') setKeyboardAsPad(!keyboardAsPad);
      else onHarnessKey?.(event.code);
      return;
    }

    if (grabbed) {
      event.preventDefault();
      event.stopImmediatePropagation();
      if (!isDown || event.repeat) return;
      const control = keyboardAsPad ? standIn[event.code] : undefined;
      if (control) press(control);
      else take(event.code);
      return;
    }

    if (style === 'none' || !isUp()) {
      event.stopImmediatePropagation();
      if (isDown && !event.repeat) onHarnessKey?.(event.code);
      return;
    }

    const control = keyboardAsPad ? standIn[event.code] : undefined;
    if (control) {
      event.preventDefault();
      event.stopImmediatePropagation();
      if (!isDown) release(control);
      else if (!event.repeat) press(control);
      return;
    }

    device('keyboardMouse');
    if (event.code === 'Escape' && !escapeHeld()) {
      event.preventDefault();
      event.stopImmediatePropagation();
      if (isDown && !event.repeat) hostEscape();
    }
  }

  window.addEventListener('keydown', onKey, true);
  window.addEventListener('keyup', onKey, true);
  window.addEventListener('mousemove', () => device('keyboardMouse'), true);
  window.addEventListener('mousedown', () => device('keyboardMouse'), true);
  window.addEventListener('blur', releaseAll);

  // A real controller.
  const held = new Set();
  function poll() {
    const pad = navigator.getGamepads?.().find((p) => p && p.mapping === 'standard');
    if (pad) {
      const now = new Set();
      pad.buttons.forEach((button, at) => {
        if (buttons[at] && (button.pressed || button.value > 0.5)) now.add(buttons[at]);
      });
      const [x = 0, y = 0] = pad.axes;
      if (y < -0.5) now.add('stickUp');
      if (y > 0.5) now.add('stickDown');
      if (x < -0.5) now.add('stickLeft');
      if (x > 0.5) now.add('stickRight');
      for (const control of now) if (!held.has(control)) press(control);
      for (const control of held) if (!now.has(control)) release(control);
      held.clear();
      for (const control of now) held.add(control);
    }
    requestAnimationFrame(poll);
  }
  if (style !== 'none') requestAnimationFrame(poll);

  function setKeyboardAsPad(on) {
    releaseAll();
    keyboardAsPad = !!on;
    html.dataset.harnessPad = keyboardAsPad ? 'on' : 'off';
    note(keyboardAsPad ? 'the keyboard stands in for the pad (F2 to end)' : 'the keyboard is the keyboard again');
  }

  return {
    press,
    release,
    // A press and its release.
    tap(control) {
      press(control);
      release(control);
    },
    releaseAll,
    // The game reads the next press itself: heard('KeyG') or heard('pad:south'), once. null calls it off.
    grab(heard) {
      grabbed = heard;
    },
    setKeyboardAsPad,
    keyboardAsPad: () => keyboardAsPad,
  };
}
