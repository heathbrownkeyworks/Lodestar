// The plugin's side of the skills menu, for the harness: what src/surfaces/skills/Skills.cpp does, as
// docs/contracts/skills.md has it. Two things here the plugin does not do yet, and the page is built for:
// it never says a skill can be made legendary (so "legendary|" never comes to it), and as a Vampire Lord or a
// werewolf it leaves the game's own menu up (the "beast" scenario).
//
// The scenario's data is the game's state:
//   player   { name, race, level, progress, levelUp, pending, perkPoints, dragonSouls, health, magicka,
//            stamina }: "pending" is how many levels are waiting when levelUp is true. Left out when the
//            game has no player.
//   at       the id of the skill the game's menu was last on
//   skills   the skills the game lists: { id, name, group, level, mod, progress, legendary, description,
//            tree }. "level" has the effects in it, "mod" is how much of it they are.
//            tree: [{ id, x, y, parents, ranks: [{ name, description, level, taken, locked }] }], a node for
//            each perk with all its ranks. "locked" is a condition other than the skill's level that fails.
//   closeKeys   the keys that close the menu besides cancel, when they are not Tab and the skills' own
const LEGENDARY_FROM = 100; // the level a skill is made legendary from
const LEGENDARY_TO = 15; // and the level it goes back to
const GAIN = 10; // what a level adds to the chosen attribute

const list = (value) => (Array.isArray(value) ? value : []);
const number = (value) => (typeof value === 'number' ? value : 0);

// An object without the fields the game has nothing for.
const told = (object) => Object.fromEntries(Object.entries(object).filter(([, value]) => value !== undefined));

export default {
  title: 'Skills',
  page: 'skills',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const skills = list(data.skills).filter((skill) => skill && typeof skill === 'object');
    const player = data.player;
    let at = data.at;
    let resumed = false;
    let opened = 0; // changes whenever the page comes up or the menu closes: what was asked before is dropped

    // Everything the plugin does for the page it does a moment later, on the game thread.
    const later = (work) => {
      const then = opened;
      setTimeout(() => then === opened && work(), 0);
    };

    const skillOf = (id) => skills.find((skill) => skill.id === id);
    const nodesOf = (skill) => list(skill.tree).filter((node) => node && typeof node === 'object');
    const ranksOf = (node) => list(node.ranks).filter((rank) => rank && typeof rank === 'object');
    const ranksIn = (skill) => nodesOf(skill).flatMap(ranksOf);
    const has = (node) => ranksOf(node).some((rank) => rank.taken);
    // The level a perk's condition is held against: the skill's own, without effects.
    const base = (skill) => (typeof skill.level === 'number' ? skill.level - number(skill.mod) : undefined);
    const canLegendary = (skill) => base(skill) >= LEGENDARY_FROM;

    // The way to a perk is open when it needs no other, or when one of those it needs is taken.
    function open(skill, node) {
      const parents = list(node.parents);
      return !parents.length || nodesOf(skill).some((other) => parents.includes(other.id) && has(other));
    }

    const met = (skill, rank) => !rank.locked && (base(skill) === undefined || number(rank.level) <= base(skill));

    // What the page is told of a rank's conditions. The game's perks ask for the perk before them in their
    // own conditions too, so a rank whose way is shut is told as not met, as the plugin tells it.
    const passes = (skill, node, rank) => open(skill, node) && met(skill, rank);

    function sendSkills() {
      game.update(
        told({
          player: player && told({ ...player, pending: undefined }),
          skills: skills.map((skill) =>
            told({
              id: skill.id,
              name: skill.name,
              group: skill.group,
              level: skill.level,
              mod: skill.mod || undefined,
              progress: skill.progress,
              legendary: skill.legendary,
              canLegendary: canLegendary(skill),
              description: skill.description,
              perks: { taken: ranksIn(skill).filter((rank) => rank.taken).length, of: ranksIn(skill).length },
            }),
          ),
        }),
      );
    }

    function sendTree(skill) {
      game.update({
        of: skill.id,
        tree: nodesOf(skill).map((node) =>
          told({
            id: node.id,
            x: node.x,
            y: node.y,
            parents: list(node.parents),
            open: open(skill, node),
            ranks: ranksOf(node).map((rank) => told({ name: rank.name, description: rank.description, level: number(rank.level), taken: !!rank.taken, met: passes(skill, node, rank) })),
          }),
        ),
      });
    }

    function select(id) {
      const skill = skillOf(id);
      if (!skill) return;
      at = id;
      game.note(`the page is on "${skill.name}"; the game's own sky, hidden behind it, does not turn`);
      sendTree(skill);
    }

    function take(id, nodeId) {
      const skill = skillOf(id);
      const node = skill && nodesOf(skill).find((each) => String(each.id) === nodeId);
      const rank = node && ranksOf(node).find((each) => !each.taken);
      if (!rank || !player || !(player.perkPoints > 0) || !open(skill, node) || !met(skill, rank)) return game.note(`refused: "${id}" perk ${nodeId} cannot be taken`);
      rank.taken = true;
      player.perkPoints -= 1;
      game.note(`sound: UISkillsPerkSelect2D. The player has "${rank.name}"`);
      sendSkills();
      sendTree(skill);
    }

    function legendary(id) {
      const skill = skillOf(id);
      if (!skill || !player || !canLegendary(skill)) return game.note(`refused: "${id}" cannot be made legendary`);
      const back = ranksIn(skill).filter((rank) => rank.taken);
      for (const rank of back) rank.taken = false;
      player.perkPoints = number(player.perkPoints) + back.length;
      skill.level = LEGENDARY_TO + number(skill.mod);
      skill.progress = 0;
      skill.legendary = number(skill.legendary) + 1;
      game.note(`"${skill.name}" is legendary: back to ${LEGENDARY_TO}, ${back.length} perks given back`);
      sendSkills();
      sendTree(skill);
    }

    // The game's level-up menu above the page (levelup.md), as a message box of the stage's.
    function levelUp() {
      if (!player?.levelUp) return game.note('refused: no level is waiting');
      const names = ['magicka', 'health', 'stamina'];
      game.messageBox(`The game's level-up menu: level ${number(player.level) + 1}`, ['Magicka', 'Health', 'Stamina']).then((chosen) => {
        if (chosen < 0) return;
        player[names[chosen]] = number(player[names[chosen]]) + GAIN;
        player.level = number(player.level) + 1;
        player.perkPoints = number(player.perkPoints) + 1;
        player.pending = Math.max(0, (player.pending ?? 1) - 1);
        player.levelUp = player.pending > 0;
        player.progress = player.levelUp ? 1 : 0.07;
        resumed = true;
        game.reopen();
      });
    }

    function onMessage(message) {
      const [name, id, nodeId, ...more] = message.split('|');
      if (name === 'skills' && id === undefined) sendSkills();
      else if (name === 'select' && id !== undefined && nodeId === undefined) select(id);
      else if (name === 'take' && nodeId !== undefined && !more.length) take(id, nodeId);
      else if (name === 'legendary' && id !== undefined && nodeId === undefined) legendary(id);
      else if (name === 'levelup' && id === undefined) levelUp();
    }

    return {
      state() {
        opened += 1;
        const state = told({ player: player && told({ ...player, pending: undefined }), at, resumed, closeKeys: data.closeKeys ?? ['Tab', 'Slash'] });
        resumed = false;
        return state;
      },
      onPage: (message) => later(() => onMessage(message)),
      closed() {
        opened += 1;
      },
    };
  },
};
