// The plugin's side of the training menu (src/surfaces/training/Training.cpp), for the harness.
// The plugin reads what the game wrote into its own movie, all of it text. Here the scenario's data is what
// the game counts with, and the text is written from it as the game would:
//   skill     the skill's name
//   level     the player's level in it
//   progress  the percent of the way to its next level (left out when the game gives none)
//   trainer   the trainer's rank
//   limit     the level the trainer teaches up to
//   trained   the lessons taken this level
//   allowed   the lessons a level allows (the game's 5)
//   gold      the player's gold
//   costBase, costMult   a lesson costs costBase + costMult x level
//   windfall  what the 'gold' event adds (default 500)
// Anything left out is text the plugin could not read: the page gets it empty.
//   texts     { field: text }: what the movie holds in a field whatever the game counts, for a text that is
//             not what the page expects ("twice", "Free")
//   wanted    true sends what the page would like and the plugin does not send today (docs/contracts/
//             training.md): 'id' and 'trainerName' from the data, and 'limit'
export default {
  title: 'Training',
  page: 'training',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const stats = { costBase: 0, costMult: 10, allowed: 5, ...data };
    const text = (value) => (value === undefined ? '' : String(value));
    const cost = () => (stats.level === undefined ? undefined : Math.round(stats.costBase + stats.costMult * stats.level));

    // What the page draws from, as the game wrote it into its movie (Read).
    function state() {
      const state = {
        skill: stats.skill === undefined ? '' : stats.level === undefined ? stats.skill : `${stats.skill} ${stats.level}`,
        trainer: text(stats.trainer),
        trained: stats.trained === undefined ? '' : `${stats.trained}/${stats.allowed}`,
        cost: text(cost()),
        gold: text(stats.gold),
        ...stats.texts,
      };
      if (stats.progress !== undefined) state.progress = stats.progress;
      if (stats.wanted) {
        for (const field of ['id', 'trainerName', 'limit']) {
          if (stats[field] !== undefined) state[field] = stats[field];
        }
      }
      return state;
    }

    // The game says in a message box of its own why there is no lesson. The page steps aside for it and comes
    // back when it is answered.
    function refuse(why) {
      game.messageBox(why, ['OK']).then((button) => {
        if (button >= 0) game.reopen();
      });
    }

    return {
      state,

      // "train": Train, as the movie calls it.
      onPage(message) {
        if (message !== 'train') return;
        const price = cost();
        if (price === undefined || stats.trained === undefined || stats.gold === undefined) {
          game.note('Train: the game has nothing to count with, and nothing changes');
        } else if (stats.trained >= stats.allowed) {
          refuse('You cannot train any more at this level.');
        } else if (stats.limit !== undefined && stats.level >= stats.limit) {
          refuse('Your skill is too high for this trainer to teach you anything more.');
        } else if (stats.gold < price) {
          refuse("You don't have enough gold to train.");
        } else {
          stats.gold -= price;
          stats.level += 1;
          stats.trained += 1;
          if (stats.progress !== undefined) stats.progress = 0;
          game.note(`Train: ${stats.skill} is now ${stats.level}, for ${price} gold`);
        }
        // The page hears what the game's movie says now, unless a message box has it aside (Tell).
        game.update(state());
      },

      events: [
        {
          id: 'gold',
          label: "The player's gold changes (the page hears with the next lesson, or when it next comes up)",
          run() {
            if (stats.gold !== undefined) stats.gold += data.windfall ?? 500;
          },
        },
        {
          id: 'shut',
          label: 'The game closes the menu',
          run() {
            game.close();
          },
        },
      ],
    };
  },
};
