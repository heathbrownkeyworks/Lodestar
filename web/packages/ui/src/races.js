// The painted icon of a race, by its editor ID (NordRace), as the loading screen and the HUD draw it.
// Art names are in art.js.
const races = {
  NordRace: 'race-nord',
  ImperialRace: 'race-imperial',
  BretonRace: 'race-breton',
  RedguardRace: 'race-redguard',
  HighElfRace: 'race-high-elf',
  WoodElfRace: 'race-wood-elf',
  DarkElfRace: 'race-dark-elf',
  OrcRace: 'race-orc',
  KhajiitRace: 'race-khajiit',
  ArgonianRace: 'race-argonian',
};

// A vampire's race is its own record (NordRaceVampire): it has the race's icon. A mod's race has a person.
export const raceArt = (id = '', sex = 0) => {
  const base = races[String(id).replace(/Vampire$/, '')];
  if (!base) return 'person';
  const female = sex === 1 || sex === 'female' || sex === true;
  return female ? `${base}-f` : base;
};
