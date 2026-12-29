// Harness stand-in for Lodestar's Console surface (src/surfaces/console/Console.cpp).
const quickCommands = [
  { id: 'tgm', category: 'Player', label: 'Toggle God Mode', command: 'tgm', desc: 'Invulnerability, infinite magicka, stamina, and carry weight.', needsRef: false, fillOnly: false },
  { id: 'tcl', category: 'Player', label: 'Toggle Collision', command: 'tcl', desc: 'Walk and fly freely through walls and terrain.', needsRef: false, fillOnly: false },
  { id: 'gold', category: 'Player', label: 'Add 10,000 Gold', command: 'player.additem f 10000', desc: 'Give yourself 10,000 Septims.', needsRef: false, fillOnly: false },
  { id: 'resurrect', category: 'Target', label: 'Resurrect Target', command: 'resurrect', desc: 'Revive the selected dead actor.', needsRef: true, fillOnly: false },
  { id: 'unlock', category: 'Target', label: 'Unlock Door / Chest', command: 'unlock', desc: 'Unlock the selected locked door or container.', needsRef: true, fillOnly: false },
  { id: 'movetoplayer', category: 'Target', label: 'Summon Target Here', command: 'moveto player', desc: 'Teleport the selected reference to the player.', needsRef: true, fillOnly: false },
  { id: 'tfc', category: 'World', label: 'Toggle Free Camera', command: 'tfc', desc: 'Detach camera to fly freely around the scene.', needsRef: false, fillOnly: false },
  { id: 'fwclear', category: 'World', label: 'Clear Weather', command: 'fw 81a', desc: 'Force clear Skyrim weather immediately.', needsRef: false, fillOnly: false },
  { id: 'help', category: 'Debug', label: 'Search Forms (help)...', command: 'help "" 0', desc: 'Search all game forms, items, spells, and NPCs.', needsRef: false, fillOnly: true },
];

const commandTable = [
  { name: 'ToggleGodMode', shortName: 'tgm', help: 'Toggle God mode', params: '', isRef: false },
  { name: 'ToggleCollision', shortName: 'tcl', help: 'Toggle collision', params: '', isRef: false },
  { name: 'ToggleFreeCamera', shortName: 'tfc', help: 'Toggle free camera', params: '[FreezeTime]', isRef: false },
  { name: 'AddItem', shortName: '', help: 'Add item to container or actor', params: 'ObjectID Count [Flag]', isRef: true },
  { name: 'AddSpell', shortName: '', help: 'Teach a spell to actor', params: 'SpellID', isRef: true },
  { name: 'MoveTo', shortName: '', help: 'Move reference to target', params: 'TargetRef', isRef: true },
  { name: 'Help', shortName: '', help: 'Search forms and commands', params: 'MatchString [Filter]', isRef: false },
];

const mockForms = {
  '000139B9': {
    isRef: false,
    id: '000139B9',
    baseId: '000139B9',
    name: 'Ebony Sword',
    editorId: 'EbonySword',
    baseEditorId: 'EbonySword',
    formType: 'WEAP',
    definedIn: 'Skyrim.esm',
    lastModifiedBy: 'NordicSouls_Balance.esp',
    modChain: ['Skyrim.esm', 'NordicSouls_Balance.esp'],
    dynamic: false,
    model: { path: 'Weapons\\Ebony\\EbonySword.nif', swaps: [] },
    keywords: [
      { id: '0001E711', editorId: 'WeapTypeSword', mod: 'Skyrim.esm' },
      { id: '0001E71E', editorId: 'WeapMaterialEbony', mod: 'Skyrim.esm' },
    ],
    details: [
      { key: 'Damage', value: '13', link: null },
      { key: 'Crit Damage', value: '6', link: null },
      { key: 'Speed', value: '1.00', link: null },
      { key: 'Weight', value: '15.00', link: null },
      { key: 'Value', value: '720', link: null },
    ],
  },
  '00013746': {
    isRef: false,
    id: '00013746',
    baseId: '00013746',
    name: 'Nord',
    editorId: 'NordRace',
    baseEditorId: 'NordRace',
    formType: 'RACE',
    definedIn: 'Skyrim.esm',
    lastModifiedBy: 'Skyrim.esm',
    modChain: ['Skyrim.esm'],
    dynamic: false,
    model: null,
    keywords: [{ id: '00013794', editorId: 'ActorTypeNPC', mod: 'Skyrim.esm' }],
    details: [],
  },
};

const mockNearby = [
  { id: '000A2C94', baseId: '000A2C8E', name: 'Lydia', category: 'Crosshair', type: 'NPC_', distance: 2.1, mod: 'NordicSouls_Followers.esp' },
  { id: '00000014', baseId: '00000007', name: 'Vulkus', category: 'Player', type: 'NPC_', distance: 0.0, mod: 'Skyrim.esm' },
  { id: '0001A697', baseId: '00013BBF', name: 'Adrianne Avenicci', category: 'Actor', type: 'NPC_', distance: 6.4, mod: 'Skyrim.esm' },
  { id: '00068D73', baseId: '0003AC21', name: 'Warmaiden Strongbox', category: 'Container', type: 'CONT', distance: 7.8, mod: 'Skyrim.esm' },
  { id: '000161ED', baseId: '00031897', name: 'Warmaiden\'s Door', category: 'Door', type: 'DOOR', distance: 8.2, mod: 'Skyrim.esm' },
];

export default {
  title: 'Console',
  page: 'console',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const initial = structuredClone(data.state);
    const history = [...(initial.history ?? [])];
    let selected = initial.selected ?? null;
    let pickIndex = initial.pick?.index ?? 1;
    const pickTotal = initial.pick?.total ?? 3;

    const alternateRef = {
      isRef: true,
      id: '00068D73',
      baseId: '0003AC21',
      name: 'Warmaiden Strongbox',
      editorId: 'WarmaidenStrongboxRef',
      baseEditorId: 'TreasBanditChest',
      formType: 'CONT',
      refFormType: 'REFR',
      isActor: false,
      isContainer: true,
      isPlayer: false,
      disabled: false,
      deleted: false,
      dynamic: false,
      definedIn: 'Skyrim.esm',
      lastModifiedBy: 'Skyrim.esm',
      baseDefinedIn: 'Skyrim.esm',
      baseLastModifiedBy: 'Skyrim.esm',
      modChain: ['Skyrim.esm'],
      baseModChain: ['Skyrim.esm'],
      position: { x: 1850.0, y: -6402.0, z: -3198.0 },
      rotation: { x: 0, y: 0, z: 90 },
      scale: 1.0,
      lock: { locked: true, level: 'Adept', key: null },
      keywords: [],
      inventory: [
        { id: '0000000F', name: 'Gold', type: 'MISC', count: 420, value: 1, weight: 0, equipped: false, enchanted: false, mod: 'Skyrim.esm' },
      ],
    };

    const playerRef = {
      ...structuredClone(initial.selected ?? alternateRef),
      id: '00000014',
      baseId: '00000007',
      name: 'Vulkus',
      editorId: 'PlayerRef',
      baseEditorId: 'Player',
      isPlayer: true,
      isActor: true,
      lastModifiedBy: 'Skyrim.esm',
    };

    return {
      state: () => ({
        ...initial,
        selected,
        history: [...history],
        quick: quickCommands,
      }),

      onPage(message) {
        const bar = message.indexOf('|');
        const cmd = bar < 0 ? message : message.slice(0, bar);
        const rest = bar < 0 ? '' : message.slice(bar + 1);

        if (cmd === 'exec') {
          const text = rest.trim();
          if (!text) return;
          const idx = history.indexOf(text);
          if (idx >= 0) history.splice(idx, 1);
          history.push(text);
          const append = [{ text, kind: 'cmd', formId: '' }];
          if (text.toLowerCase() === 'tgm') {
            append.push({ text: 'Degree of godliness: God mode enabled', kind: 'out', formId: '' });
          } else if (text.toLowerCase().startsWith('help')) {
            append.push({ text: '----WEAPONS----', kind: 'header', formId: '' });
            append.push({ text: "WEAP: (000139B9) 'Ebony Sword'", kind: 'out', formId: '000139B9' });
          } else {
            append.push({ text: `Executed: ${text}`, kind: 'out', formId: '' });
          }
          game.update({ append, history: [...history], selected });
          return;
        }

        if (cmd === 'complete') {
          const dot = rest.indexOf('.');
          const tokenStart = dot >= 0 ? dot + 1 : 0;
          const needle = rest.slice(tokenStart).toLowerCase();
          const hasDot = dot >= 0;
          const matches = commandTable
            .filter((c) => (!hasDot || c.isRef) && (c.name.toLowerCase().startsWith(needle) || c.shortName.toLowerCase().startsWith(needle)))
            .map((c) => ({ ...c, replaceStart: tokenStart, replaceEnd: rest.length }));
          game.update({ completions: matches, completeQuery: rest });
          return;
        }

        if (cmd === 'pick') {
          pickIndex = 1;
          selected = initial.selected ?? alternateRef;
          game.update({ selected, pick: { index: pickIndex, total: pickTotal } });
          return;
        }

        if (cmd === 'pickcycle') {
          const delta = rest === '-1' ? -1 : 1;
          pickIndex = ((pickIndex - 1 + pickTotal + delta) % pickTotal) + 1;
          selected = pickIndex === 2 ? alternateRef : initial.selected ?? alternateRef;
          game.update({ selected, pick: { index: pickIndex, total: pickTotal } });
          return;
        }

        if (cmd === 'select') {
          if (rest === 'clear') {
            selected = null;
            game.update({ selected: null, pick: null });
          } else if (rest === 'player' || rest === '00000014') {
            selected = playerRef;
            game.update({ selected, pick: null });
          } else if (rest === '00068D73') {
            selected = alternateRef;
            game.update({ selected, pick: null });
          } else {
            selected = initial.selected ?? playerRef;
            game.update({ selected, pick: null });
          }
          return;
        }

        if (cmd === 'inspect') {
          const [kind, id] = rest.split('|');
          if (kind === 'form') {
            const found = mockForms[id] ?? {
              isRef: false,
              id,
              baseId: id,
              name: `Form ${id}`,
              editorId: `EDID_${id}`,
              formType: 'MISC',
              definedIn: 'Skyrim.esm',
              lastModifiedBy: 'Skyrim.esm',
              modChain: ['Skyrim.esm'],
              details: [],
              keywords: [],
            };
            game.update({ inspectedForm: found });
          } else if (kind === 'scripts') {
            game.update({
              scriptsData: {
                formId: id,
                scripts: [
                  {
                    name: 'HordeFollowerScript',
                    state: 'Following',
                    source: 'Reference',
                    vars: [
                      { name: 'bIsFollowing', type: 'Bool', value: 'true', formId: '' },
                      { name: 'kHomeMarker', type: 'ObjectReference', value: 'Whiterun (000139B9)', formId: '000139B9' },
                    ],
                  },
                ],
                aliases: [
                  {
                    questId: '000750BA',
                    questName: 'DialogueFollower',
                    questEditorId: 'DialogueFollower',
                    questStage: 10,
                    aliasId: 0,
                    aliasName: 'Follower',
                    mod: 'Skyrim.esm',
                  },
                ],
              },
            });
          }
          return;
        }

        if (cmd === 'nearby') {
          game.update({ nearby: mockNearby });
          return;
        }

        if (cmd === 'clear') {
          game.update({ cleared: true });
          return;
        }

        if (cmd === 'copy') {
          game.update({ toast: `Copied: ${rest}` });
          return;
        }

        if (cmd === 'paste') {
          game.update({ pasted: 'player.additem 000139B9 1' });
        }
      },
    };
  },
};
