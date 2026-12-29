// The fake window.magelight: what the harness puts where Magelight's page core is in the game, so a page
// runs in a browser with nothing changed (web/packages/ui/src/bridge.js is the only thing that reads it).
// It keeps to the host's behaviour where a page can tell the difference:
//   - a message for a channel nobody listens on yet waits, and is handed over when somebody does
//   - what the page sends reaches the game once the page's own call has returned, in the order sent
//   - messages are text both ways; an object the page sends is turned to JSON
//   - a channel named as a function of the window (find, prompt) goes to that function, never to the page
//   - a channel name goes one way only: the fake delivers both ways, and says so in the log, where the game
//     would deliver nothing
// Every message, both ways, goes to `log` as { at, way: 'toGame' | 'toPage', channel, text }.

export function createFakeBridge({ viewName, onSend, log }) {
  const listeners = {}; // channel: [fn]
  const waiting = {}; // channel: [text], until somebody listens
  const sentOn = new Set();
  const deliveredOn = new Set();
  const padListeners = [];
  const started = performance.now();

  const entry = (way, channel, text) => log({ at: Math.round(performance.now() - started), way, channel, text });
  const note = (text) => log({ at: Math.round(performance.now() - started), way: 'note', channel: '', text });

  function bothWays(channel) {
    if (sentOn.has(channel) && deliveredOn.has(channel)) {
      note(`"${channel}" is used both ways: in the game the page would never hear it`);
    }
  }

  const core = {
    send(channel, payload) {
      const text = payload == null ? '' : typeof payload === 'string' ? payload : JSON.stringify(payload);
      if (!sentOn.has(channel)) {
        sentOn.add(channel);
        bothWays(channel);
      }
      entry('toGame', channel, text);
      // The game hears a page on its own thread, so never inside the page's own call: a page that is answered
      // before its send has returned is a page that throws here and works in the game. As soon as that call
      // has returned is late enough, and leaves nothing for a test to wait for.
      queueMicrotask(() => onSend(channel, text));
    },

    on(channel, heard) {
      (listeners[channel] ??= []).push(heard);
      const held = waiting[channel];
      if (held) {
        delete waiting[channel];
        for (const text of held) call(heard, channel, text);
      }
      return () => core.off(channel, heard);
    },

    off(channel, heard) {
      const at = listeners[channel]?.indexOf(heard) ?? -1;
      if (at >= 0) listeners[channel].splice(at, 1);
    },

    pending(channel) {
      return waiting[channel]?.length ?? 0;
    },

    // The host plays these through the game's audio. Here they are only logged.
    sound(name) {
      note(`sound: ${name}`);
    },

    hostTheme() {},

    gamepad: {
      onAction(heard) {
        padListeners.push(heard);
        return () => {
          const at = padListeners.indexOf(heard);
          if (at >= 0) padListeners.splice(at, 1);
        };
      },
      getPrompt(action) {
        const control = padBindings[action] ?? 'none';
        return Object.freeze({ action, control, family: 'xbox', label: padLabels[control] ?? '' });
      },
      onStateChange() {
        return () => {};
      },
      setMode() {},
    },
  };

  function call(heard, channel, text) {
    try {
      heard(text);
    } catch (error) {
      console.error(`[harness] the page's handler for "${channel}" threw`, error);
      note(`the page's handler for "${channel}" threw: ${error.message}`);
    }
  }

  // Game to page: the host's InteropCall.
  function deliver(channel, payload) {
    const text = payload == null ? '' : typeof payload === 'string' ? payload : JSON.stringify(payload);
    if (!deliveredOn.has(channel)) {
      deliveredOn.add(channel);
      bothWays(channel);
    }
    entry('toPage', channel, text);
    // The host calls window[channel] when that is a function, and the page's listeners only when it is not:
    // a channel named as one of the browser's own (find, prompt, print, open, close, stop, focus, alert...)
    // never reaches the page in the game. The fake drops it too, so a page's tests fail as the game would.
    if (typeof window[channel] === 'function') {
      note(`"${channel}" is the name of a function of the window: in the game it goes to window.${channel} and the page never hears it`);
      console.error(`[harness] "${channel}" shadows window.${channel}: the page would never hear it in the game`);
      return;
    }
    const heard = listeners[channel];
    if (!heard?.length) (waiting[channel] ??= []).push(text);
    else for (const fn of [...heard]) call(fn, channel, text);
  }

  // A pad input for a view that gets the pad as actions. True when a listener used it.
  function padAction(input) {
    let used = false;
    for (const heard of [...padListeners]) {
      try {
        if (heard(input)) {
          used = true;
          break;
        }
      } catch (error) {
        console.error('[harness] the page\'s pad handler threw', error);
      }
    }
    return used;
  }

  window.__MAGELIGHT__ = {
    version: '1.9.3-harness',
    versionNumber: 10903,
    viewId: 1,
    modId: 'Lodestar',
    viewName,
    capabilities: { gamepad: 1, sound: 1, escapeCapture: 1, pagebridge: 1, harness: 1 },
    dev: true,
    runtimeUrl: '',
  };
  window.magelight = core;

  return { deliver, padAction, note };
}

// The host's default bindings and its Xbox labels (Magelight's GamepadCore.h and GamepadScript.h).
export const padBindings = {
  up: 'dpadUp',
  down: 'dpadDown',
  left: 'dpadLeft',
  right: 'dpadRight',
  accept: 'south',
  cancel: 'east',
  secondary: 'west',
  tertiary: 'north',
  previousTab: 'leftShoulder',
  nextTab: 'rightShoulder',
};

const padLabels = {
  south: 'A',
  east: 'B',
  west: 'X',
  north: 'Y',
  leftShoulder: 'LB',
  rightShoulder: 'RB',
  leftTrigger: 'LT',
  rightTrigger: 'RT',
  dpadUp: 'D-pad Up',
  dpadDown: 'D-pad Down',
  dpadLeft: 'D-pad Left',
  dpadRight: 'D-pad Right',
};
