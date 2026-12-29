// The plugin's side of the level-up menu (src/surfaces/levelup/LevelUp.cpp), for the harness.
// The plugin tells the page nothing today: its state is empty. The contract (docs/contracts/levelup.md) lists
// what the page wants of it, and the stand-in hands the page those of them the scenario's data has. A scenario
// with no data is the plugin as it is. The data is the player:
//   level                     the level being taken
//   health, magicka, stamina  the three attributes as they are
//   gain                      what a choice adds to its attribute (the game's 10)
//   carry                     what stamina also adds to the weight carried (the game's 5)
//   perks                     the perk points the level brings (the game's 1)

const told = ['level', 'health', 'magicka', 'stamina', 'gain', 'carry', 'perks'];

export default {
  title: 'Level up',
  page: 'levelup',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    // addHealth, addMagicka and addStamina, as the movie calls them.
    const names = { health: 'Health', magicka: 'Magicka', stamina: 'Stamina' };
    const gain = data.gain ?? 10;
    let asking = false;

    return {
      state: () => Object.fromEntries(told.filter((field) => data[field] !== undefined).map((field) => [field, data[field]])),

      // "add|health", "add|magicka" or "add|stamina"
      onPage(message) {
        const what = message.startsWith('add|') ? message.slice(4) : '';
        if (!names[what] || asking) return;
        asking = true;
        // The game asks in a message box whether the player is sure, and closes the menu on a yes.
        game.messageBox(`Increase ${names[what]}?`, ['Yes', 'No']).then((button) => {
          asking = false;
          if (button === 0) {
            if (data[what] !== undefined) data[what] += gain;
            const now = data[what] === undefined ? '' : ` to ${data[what]}`;
            const level = data.level === undefined ? '' : `, and the player is level ${data.level}`;
            game.note(`${names[what]} goes up${now}${level}: the game closes the menu`);
            game.close();
          } else if (button > 0) {
            game.reopen();
          }
        });
      },

      closed() {
        asking = false;
      },
    };
  },
};
