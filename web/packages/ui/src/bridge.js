// The one way between a Lodestar page and the game. Every page and every helper goes through this module and
// nothing else reads window.magelight, so a page runs unchanged wherever something stands behind it:
//   in the game             Magelight's own window.magelight
//   in the dev harness      the fake the harness puts on window.magelight before the page mounts
//                           (web/packages/harness/src/fake/bridge.js)
//   in a bare browser       the SDK's mock, which only logs
// Messages are text both ways. A channel name goes one way only: a name the page sends on never delivers what
// the plugin sends on it.
import { bridge as host } from '@magelight/sdk';

export const bridge = {
  // Page to game. An object is sent as JSON, a string as it is.
  send(channel, payload) {
    host.send(channel, payload);
  },

  // Game to page, as the text that was sent. What arrived before this call is handed over at once.
  // Returns a function that stops listening.
  onRaw(channel, heard) {
    return host.onRaw(channel, heard);
  },

  // The pad, for a view that gets it as actions: heard({ control, action, phase }) for every input, and it
  // returns true when it used the input. Nothing comes for a view that gets the pad as keys.
  onPad(heard) {
    window.magelight?.gamepad?.onAction?.(heard);
  },

  // The label of the pad control on an action, in the player's glyph family ('A', 'Cross'), or undefined
  // where there is no pad layer.
  padPrompt(action) {
    const label = window.magelight?.gamepad?.getPrompt?.(action)?.label;
    return label ? label : undefined;
  },
};
