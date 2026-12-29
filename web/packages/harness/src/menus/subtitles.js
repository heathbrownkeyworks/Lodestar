// The plugin's side of the subtitles view (src/surfaces/subtitles/Subtitles.cpp), for the harness.
// The game's own text comes on 'subtitle' when a line comes up, and the view is shown. When the line is over
// the page is sent an empty text and the view stays up while the page lets the line go. The page says 'idle'
// with the last text it was sent once it draws nothing; the view is hidden then, if that is still the last
// text sent (a line that came in the meantime keeps it up).
// The scenario's data: "lines", the game's text for each line as its movie is given it, speaker markup and
// all; "holdMs", how long each stays in the 'conversation' event (default 3500); "quickMs", how long each
// stays in the 'quick' event (default 300); "first" false starts with no line up.
import { layoutHeard } from './shared/layout.js';

export default {
  title: 'Subtitles',
  page: 'subtitles',
  kind: 'hud',

  start(data, game) {
    const lines = data.lines ?? [];
    const hold = data.holdMs ?? 3500;
    const quick = data.quickMs ?? 300;
    let at = -1;
    let timer = 0;
    let ours = false; // the line on screen is the page's
    let last = ''; // what was sent last on 'subtitle'

    // ShowSubtitle(text) for a line, HideSubtitle() for an index past the lines.
    function say(index) {
      clearTimeout(timer);
      at = index;
      if (at >= 0 && at < lines.length) {
        ours = true;
        last = lines[at];
        game.show('subtitle', last);
      } else if (ours) {
        ours = false;
        last = '';
        game.send('subtitle', '');
        game.note('the line is over: the view stays up until the page says idle');
      }
    }

    // Every line in turn, each up for ms, and then the last one is over.
    function run(ms) {
      const step = (index) => {
        say(index);
        if (index < lines.length) timer = setTimeout(() => step(index + 1), ms);
      };
      step(0);
    }

    return {
      // The first line stays up, so a screenshot has it. The events move on from there.
      ready() {
        if (data.first !== false) say(0);
      },

      // The page draws nothing now. An answer about a text that is no longer the last does not hide the view.
      onSend(channel, text) {
        if (channel === 'layout') return layoutHeard(game, 'subtitles', text);
        if (channel !== 'idle' || text !== last) return;
        ours = false;
        game.hide('subtitle');
      },

      events: [
        { id: 'next', label: 'The next line is spoken', run: () => say((at + 1) % Math.max(lines.length, 1)) },
        { id: 'over', label: 'The line is over', run: () => say(-1) },
        { id: 'conversation', label: 'Every line in turn', run: () => run(hold) },
        { id: 'quick', label: 'Every line in turn, each cut short by the next', run: () => run(quick) },
        { id: 'letterbox12', label: 'Cinematic letterbox bars (12%)', run: () => game.send('letterbox', '0.1200') },
        { id: 'letterbox18', label: 'Cinematic letterbox bars (18%)', run: () => game.send('letterbox', '0.1800') },
        { id: 'letterbox0', label: 'Letterbox bars off', run: () => game.send('letterbox', '0.0000') },
      ],
    };
  },
};
