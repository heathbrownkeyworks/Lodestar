// The plugin's side of the message box (src/surfaces/message/Message.cpp), for the harness.
// The scenario's data is the game's messages that wait for an answer, by the engine's own names:
//   messages  [ { bodyText, buttonText, cancelButtonIndex, isCancellable, useHtml, verticalButtons, warningType,
//                 answers } ]: the last is the one the box shows. answers: { "<button>": message }, a message
//               the game shows when that button is pressed (an "are you sure?").
//   arriving  the messages the 'another' event brings, one each time
//   html      the message the 'html' event brings: one the page does not draw

// What the game's own box takes for a button that backs out, in English (ReadBackLabels).
const backLabels = ['Done', 'No', 'Cancel', 'Exit', 'Back'];

export default {
  title: 'Message box',
  page: 'message',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const first = data.messages ?? [];
    const arriving = data.arriving ?? [];
    let waiting = structuredClone(first);
    let sent = null; // the message as the page last got it, as text
    let serial = 0; // changes with it: a press carries it back
    let arrived = 0;

    // The message the game's box shows, as the page is told of it. Null when no message waits.
    function shown() {
      const message = waiting.at(-1);
      if (!message) return null;
      const buttons = (message.buttonText ?? []).map((label) => label ?? '');
      const named = message.cancelButtonIndex ?? -1;
      let cancel = named >= 0 && named < buttons.length ? named : -1;
      if (cancel < 0) cancel = buttons.findIndex((label) => backLabels.includes(label));
      return {
        text: message.bodyText ?? '',
        cancel,
        cancellable: message.isCancellable ?? true,
        html: message.useHtml ?? false,
        vertical: message.verticalButtons ?? false,
        kind: message.warningType ?? 0,
        buttons,
      };
    }

    // HTML the page does not draw, a message with no button it could not answer, and "$$...$$" is the game's
    // own movie's to load.
    const ours = (message) => !!message && !message.html && message.buttons.length > 0 && !message.text.startsWith('$$');

    // The game told its movie of a message: another came while the box was up, or the one under the message
    // just answered shows again (Changed).
    function changed() {
      const message = shown();
      if (!message || JSON.stringify(message) === sent) return;
      if (!ours(message)) {
        game.note("the next message is the game's own: the page goes and the game's box comes into view");
        game.close();
        return;
      }
      sent = JSON.stringify(message);
      game.update({ ...message, serial: ++serial });
    }

    return {
      // The message with its "serial".
      state() {
        const message = shown();
        sent = message ? JSON.stringify(message) : null;
        return { ...message, serial: ++serial };
      },

      // "press|<serial>|<button>"
      onPage(text) {
        const press = text.match(/^press\|(\d+)\|(\d+)/);
        if (!press) return;
        const button = Number(press[2]);
        const message = shown();
        if (Number(press[1]) !== serial || !message || button >= message.buttons.length) {
          game.note('a press for a message that has gone');
          return;
        }
        game.note(`buttonPress ${button}: "${message.buttons[button]}"`);
        // Nothing more is taken for this message, and whatever shows next is new to the page.
        serial += 1;
        sent = null;
        const next = waiting.pop().answers?.[button];
        if (next) waiting.push(next);
        if (waiting.length) changed();
        else game.close();
      },

      // The messages come back, so the box can be opened again.
      closed() {
        waiting = structuredClone(first);
        sent = null;
      },

      events: [
        {
          id: 'another',
          label: 'Another message comes while this one is up',
          run() {
            if (!arriving.length) return;
            waiting.push(structuredClone(arriving[arrived++ % arriving.length]));
            changed();
          },
        },
        {
          id: 'html',
          label: "A message the page does not draw comes: the game's own box takes it",
          run() {
            waiting.push(structuredClone(data.html ?? { bodyText: '<b>Mod Configuration</b>', buttonText: ['OK'], useHtml: true }));
            changed();
          },
        },
      ],
    };
  },
};
