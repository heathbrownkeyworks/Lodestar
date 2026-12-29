// Harness stand-in for Lodestar's Lockpicking surface (src/surfaces/lockpicking/Lockpicking.cpp).
export default {
  title: 'Lockpicking',
  page: 'lockpicking',
  kind: 'hud',
  backdrop: 'dungeon',

  start(data, game) {
    const state = structuredClone(data.state);

    const push = () => game.show('lockpicking', state);

    return {
      ready() {
        push();
      },
      events: [
        {
          id: 'strain',
          label: 'Push lockpick into critical strain',
          run() {
            state.stress = 0.88;
            state.straining = true;
            state.stressLabel = 'Critical — Pick Bending!';
            state.lockAngle = 36;
            push();
          },
        },
        {
          id: 'release',
          label: 'Release turn key (worn pick, steady)',
          run() {
            state.stress = 0.52;
            state.straining = false;
            state.stressLabel = 'Worn';
            state.lockAngle = 0;
            push();
          },
        },
        {
          id: 'snap',
          label: 'Snap a lockpick',
          run() {
            state.broken += 1;
            state.picks = Math.max(0, state.picks - 1);
            state.stress = 0;
            state.straining = false;
            state.lockAngle = 0;
            state.stressLabel = 'Steady';
            push();
          },
        },
        {
          id: 'unlock',
          label: 'Turn cylinder to 90° and unlock',
          run() {
            state.lockAngle = 90;
            state.stress = 0;
            state.straining = false;
            state.unlocked = true;
            state.stressLabel = 'Lock Opened';
            push();
          },
        },
        {
          id: 'toggleDegrees',
          label: 'Toggle degree markings',
          run() {
            state.showDegrees = !state.showDegrees;
            push();
          },
        },
      ],
    };
  },
};
