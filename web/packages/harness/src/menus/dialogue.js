// The plugin's side of the dialogue menu (src/surfaces/dialogue/Dialogue.cpp), for the harness.
// The plugin passes on what the game tells its own movie. Here the scenario's data is a conversation to play:
//   speaker   who the player talks to
//   greeting  the line, or the lines, the conversation opens with
//   forced    the NPC began it: the greeting is said out before the topics come up
//   exit      false when the game shows no way out
//   start     the list of topics that comes up first (default "top")
//   lists     { name: [topic id] }, each in the order the game shows it
//   selects   { name: topic id }: the topic the game has selected in a list (default none, -1)
//   topics    { id: { text, index, said, says, then, adds, ends, opens } }
//               text    what the player reads
//               index   the game's number for the topic (default: its place in the list)
//               said    it has been said before
//               says    the NPC's answer: a line, or lines
//               then    the list that comes up after the answer (default: the one it was picked from)
//               adds    topics the answer brings, put at the head of that list
//               ends    the game ends the conversation after the answer
//               opens   the menu the game opens above the conversation after the answer ("Barter")
//   arriving  the topics the 'topic' event brings, one each time
//   voiceMs   how long after a line starts its voice is ready (default 120)

// How long after a line's voice is ready the movie takes the next answer (kProgressDelay).
const progressDelayMs = 750;

export default {
  title: 'Dialogue',
  page: 'dialogue',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const topics = data.topics ?? {};
    const lists = data.lists ?? {};
    const arriving = data.arriving ?? [];
    const voiceMs = data.voiceMs ?? 120;
    const nothing = () => ({
      speaker: '',
      text: '',
      topics: [],
      selected: -1,
      lists: 0,
      list: false,
      exit: true,
      closing: false,
      ...(data.letterbox > 0 ? { letterbox: data.letterbox } : {}),
    });

    let said = nothing(); // what the game has told the movie since the menu was built (Conversation)
    let begun = false; // the conversation is on
    let quiet = false; // the page is not told: it is about to be shown the whole state
    let current = ''; // the list of topics that is up, or was last
    let up = []; // its topics: { id, index }
    let lines = []; // the lines still to be said
    let after = null; // what the game does once they have been
    let greeting = false; // no topics have come up yet: the movie's Cancel skips the line being said
    let allowed = false; // the movie takes an answer
    let arrived = 0;
    const timers = { line: 0, voice: 0, allow: 0, end: 0 };

    function stop() {
      for (const name of Object.keys(timers)) clearTimeout(timers[name]);
    }

    // One word to the page for all the game says in a frame (Tell).
    function tell() {
      if (!quiet) game.update(structuredClone(said));
    }

    // NotifyVoiceReady: no answer is taken until a moment later.
    function voiceReady() {
      allowed = false;
      game.note(`NotifyVoiceReady: the movie takes an answer in ${progressDelayMs} ms`);
      clearTimeout(timers.allow);
      timers.allow = setTimeout(() => {
        allowed = true;
        game.note('the movie takes an answer from now');
      }, progressDelayMs);
    }

    // ShowDialogueText with the next line. After the last, HideDialogueText and whatever the answer leads to.
    function say() {
      clearTimeout(timers.line);
      clearTimeout(timers.voice);
      const line = lines.shift();
      if (line === undefined) {
        said.text = '';
        const then = after;
        after = null;
        if (then) then();
        else tell();
        return;
      }
      said.text = line;
      tell();
      timers.voice = setTimeout(voiceReady, voiceMs);
      timers.line = setTimeout(say, Math.min(1200 + 45 * line.length, 9000));
    }

    // PopulateDialogueList, then ShowDialogueList.
    function putUp(name) {
      current = name;
      up = (lists[name] ?? []).filter((id) => topics[id]).map((id, at) => ({ id, index: topics[id].index ?? at }));
      const shown = up.map(({ id, index }) => ({ text: topics[id].text ?? '', isNew: !topics[id].said, index }));
      const selected = up.find(({ id }) => id === data.selects?.[name])?.index ?? -1;
      if (JSON.stringify(shown) !== JSON.stringify(said.topics) || selected !== said.selected) {
        said.topics = shown;
        said.selected = selected;
        said.lists += 1;
      }
      said.list = shown.length > 0;
      said.exit = data.exit ?? true;
      greeting = false;
      tell();
      voiceReady();
    }

    // StartHideMenu: the game's movie fades out, and the game closes the menu.
    function hide() {
      stop();
      said.closing = true;
      tell();
      game.note('the conversation is over: the game closes the menu once its own has faded');
      timers.end = setTimeout(() => game.close(), 300);
    }

    // The game opens a menu above the conversation: the page steps aside, and comes back to the topics when
    // that menu closes. The harness has only its message box to put above a page.
    function above(menu, next) {
      quiet = true;
      putUp(next);
      quiet = false;
      game.note(`the game opens the ${menu} menu above the conversation`);
      game.messageBox(`The ${menu} menu is open above the conversation.`, ['Leave it']).then((button) => {
        if (button >= 0) game.reopen();
      });
    }

    // The menu has just been built: who speaks, the greeting, and the topics unless the greeting comes first.
    function begin() {
      stop();
      begun = true;
      said = nothing();
      said.speaker = data.speaker ?? '';
      allowed = false;
      greeting = true;
      lines = [].concat(data.greeting ?? []);
      after = null;
      const first = data.start ?? 'top';
      if (data.forced) after = () => putUp(first);
      if (lines.length || data.forced) say();
      if (!data.forced && lists[first]) putUp(first);
    }

    // TopicClicked: the topic has been said, and the NPC answers.
    function pick(index) {
      const id = up.find((topic) => topic.index === index).id;
      const topic = topics[id];
      const next = topic.then ?? current;
      game.note(`TopicClicked ${index}: "${topic.text ?? ''}"`);
      said.list = false;
      tell();
      topic.said = true;
      for (const added of [].concat(topic.adds ?? []).reverse()) {
        if (!(lists[next] ??= []).includes(added)) lists[next].unshift(added);
      }
      lines = [].concat(topic.says ?? []);
      after = topic.ends ? hide : topic.opens ? () => above(topic.opens, next) : () => putUp(next);
      clearTimeout(timers.voice);
      clearTimeout(timers.line);
      timers.line = setTimeout(say, 60);
    }

    // The movie's Cancel: a greeting is skipped, anything else ends the conversation.
    function cancel() {
      if (said.closing) return;
      if (greeting && said.text) {
        if (allowed) {
          allowed = false;
          game.note('Cancel: SkipText, the greeting is cut short');
          say();
        }
      } else if (!said.exit) {
        game.note('Cancel: the game shows no way out, and nothing happens');
      } else {
        hide();
      }
    }

    return {
      state() {
        if (!begun) {
          quiet = true;
          begin();
          quiet = false;
        }
        return structuredClone(said);
      },

      // "pick|<the game's number for a topic>", "skip", "cancel"
      onPage(message) {
        if (message === 'cancel') {
          cancel();
          return;
        }
        const skip = message === 'skip';
        const topic = Number(message.match(/^pick\|(-?\d+)/)?.[1] ?? NaN);
        if (!skip && Number.isNaN(topic)) return;
        // A line is skipped while the topics are down, a topic picked while they are up.
        if (said.closing || skip === said.list || (!skip && !said.topics.some((t) => t.index === topic))) return;
        if (!allowed) {
          game.note('not yet: the movie takes no answer until the voice has been ready a moment');
          return;
        }
        allowed = false;
        clearTimeout(timers.allow);
        if (skip) {
          game.note('SkipText: the line is cut short');
          say();
        } else {
          pick(topic);
        }
      },

      // The topics said stay said, and the next time the menu opens the conversation starts over.
      closed() {
        stop();
        begun = false;
      },

      events: [
        {
          id: 'topic',
          label: 'A new topic comes up',
          run() {
            const id = arriving.length ? arriving[arrived++ % arriving.length] : undefined;
            if (!begun || !topics[id]) return;
            const list = (lists[current || (data.start ?? 'top')] ??= []);
            if (list.includes(id)) return;
            list.unshift(id);
            if (said.list) putUp(current);
          },
        },
        {
          id: 'ends',
          label: 'The game ends the conversation',
          run() {
            if (begun && !said.closing) hide();
          },
        },
        {
          id: 'letterbox12',
          label: 'Cinematic letterbox bars (12%)',
          run() {
            if (!begun) return;
            said.letterbox = 0.12;
            tell();
          },
        },
        {
          id: 'letterbox18',
          label: 'Cinematic letterbox bars (18%)',
          run() {
            if (!begun) return;
            said.letterbox = 0.18;
            tell();
          },
        },
        {
          id: 'letterbox0',
          label: 'Letterbox bars off',
          run() {
            if (!begun) return;
            delete said.letterbox;
            tell();
          },
        },
      ],
    };
  },
};
