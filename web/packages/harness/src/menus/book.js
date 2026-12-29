// Harness stand-in for Lodestar's Book & Note surface (src/surfaces/book/Book.cpp).
export default {
  title: 'Book',
  page: 'book',
  kind: 'menu',
  pad: 'actions',
  backdrop: 'dungeon',

  start(data, game) {
    const state = structuredClone(data.state);

    return {
      state: () => structuredClone(state),

      onPage(msg) {
        if (msg === 'take') {
          state.canTake = false;
          game.update({ canTake: false });
        } else if (msg.startsWith('size|')) {
          state.textSize = msg.slice(5);
        } else if (msg.startsWith('paper|')) {
          state.paperTone = msg.slice(6);
        }
      },

      events: [
        {
          id: 'night',
          label: 'Switch Paper Tone (Parchment / Night)',
          run() {
            state.paperTone = state.paperTone === 'night' ? 'warm' : 'night';
            game.update({ paperTone: state.paperTone });
          },
        },
        {
          id: 'largeText',
          label: 'Cycle Text Size',
          run() {
            const order = ['sm', 'md', 'lg'];
            state.textSize = order[(order.indexOf(state.textSize ?? 'md') + 1) % order.length];
            game.update({ textSize: state.textSize });
          },
        },
      ],
    };
  },
};
