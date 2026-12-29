// Harness stand-in for Lodestar's Tutorial Menu (src/surfaces/tutorial/).
export default {
  title: 'Tutorial',
  page: 'tutorial',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    let serial = data.serial ?? 1;
    const current = () => ({
      title: data.title ?? 'Tutorial',
      lines: data.lines ?? [],
      text: data.text ?? '',
      button: data.button ?? 'OK',
      serial,
    });

    return {
      state: () => current(),
      onPage(message) {
        if (message.startsWith('dismiss|')) {
          game.note(`tutorial dismissed (${message})`);
          game.close();
        }
      },
    };
  },
};
