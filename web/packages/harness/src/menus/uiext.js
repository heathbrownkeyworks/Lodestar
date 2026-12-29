// The plugin's side of the menus mods open in SKSE's CustomMenu (src/surfaces/uiext/), for the harness: what the
// plugin does with the calls a mod's script makes to the mod's movie, and the mod events it sends back for the
// page's answer (docs/contracts/uiext.md, docs/design/07-uiextensions.md, docs/design/13-custom-menus.md).
//
// The scenario's data is the mod's side, as the movie would have been called:
//   translations   { "$KEY": "text" }: the game's translator, for entries that are a $ key
//   menus          [ menu ]: the first is the one the mod opens; an answer may open another (then)
//   menu           { mod, movie, calls, more, paid, then }
//     mod          who opens it, for the log
//     movie        the file the mod's script opens CustomMenu with (listmenu, textentrymenu, wheelmenu,
//                  uilib_1_listmenu, uilib_1_textinputmenu, mfc_menu, quickitemmenu, b612_traitsmenut,
//                  homeowner, homeownerpapers)
//     calls        [ [function, ...arguments] ]: the movie's functions as the script called them after its
//                  load event:
//                    listmenu: LM_AddTreeEntries ("text;;parent;;id;;callback;;hasChildren", ...),
//                      LM_SetSortingEnabled (bool); textentrymenu: setTextEntryMenuText (text);
//                    wheelmenu: setWheelOptions, setWheelOptionLabels, setWheelOptionIcons,
//                      setWheelOptionIconColors, setWheelOptionTextColors, setWheelOptionsEnabled (8 each),
//                      setWheelSelection (index, silent), setWheelForm ({ name, actors } for an actor,
//                      { list: true, actors } for a form list, or null);
//                    uilib_1_listmenu: initListData (options...), initListParams (title, start, default);
//                      uilib_1_textinputmenu: initData (title, text);
//                    mfc_menu: getFollowersFromString (all, switchedOff);
//                    quickitemmenu: PushEntry (text, localId, modName, equip), SetSenderID (formId), Ready;
//                    b612_traitsmenut: addItem (title, description, image), setMaxSelection, setMinSelection,
//                      render; homeowner: setData ("|price,weekly|...");
//                    homeownerpapers: setData (seven numbers)
//     more         calls the mod makes while the menu is up, which the 'more' event sends
//     paid         the calls the mod's script makes after a mortgage's Pay (it sends the figures again)
//     then         { "<answer>": <index in menus> }: the menu the mod's script opens next after that answer
//                  (a list's place, a wheel's place, "1" or "0" for the text entry's Accept or Cancel, "*" any)
//
// A page's pictures (a trait's image) are answered as the plugin does, with a picture an `update`: a drawn one for
// an image the scenario names in `pictures`, else null.

const movies = {
  listmenu: 'list',
  textentrymenu: 'text',
  wheelmenu: 'wheel',
  uilib_1_listmenu: 'list',
  uilib_1_textinputmenu: 'text',
  mfc_menu: 'squad',
  quickitemmenu: 'items',
  b612_traitsmenut: 'traits',
  homeowner: 'homeowner',
  homeownerpapers: 'mortgage',
};


// The menu the movie's functions build, as the plugin keeps it.
function build(menu, translations) {
  const kind = movies[menu.movie];
  const said = (text) => (String(text).startsWith('$') && translations[text] !== undefined ? translations[text] : String(text));
  const state = { kind };
  const uilib = menu.movie.startsWith('uilib');
  if (kind === 'list') Object.assign(state, { entries: [], sort: false }, uilib ? { title: '', start: -1, default: -1 } : {});
  if (kind === 'text') Object.assign(state, { text: '' }, uilib ? { title: '', empty: true } : {});
  if (kind === 'squad') state.followers = [];
  if (kind === 'items') {
    state.items = [];
    state.sender = 0; // the plugin keeps these; the page is not sent them
  }
  if (kind === 'traits') Object.assign(state, { traits: [], min: 0, max: 1 });
  if (kind === 'homeowner') Object.assign(state, { houses: [] });
  if (kind === 'mortgage') Object.assign(state, { installments: 0, installmentAmount: 0, totalDebt: 0, amountPaid: 0, remaining: 0, canPay: false });
  if (kind === 'wheel') {
    // The movie's own defaults, before the mod's calls: nothing in any place, and no place chosen.
    state.options = Array.from({ length: 8 }, () => ({ text: '', label: '', icon: '', iconColor: 0xffffff, textColor: 0xffffff, enabled: false }));
    state.selected = -1;
    state.form = null;
  }
  apply(state, menu.calls ?? [], said);
  return { state, said };
}

// The movie lost a name's last space (setWheelOptions and the rest).
const trimmed = (text) => (String(text ?? '').endsWith(' ') ? String(text).slice(0, -1) : String(text ?? ''));
// Papyrus writes its ints in full; anything else is read as 0.
const whole = (text) => (/^-?\d+$/.test(String(text ?? '')) ? Number(text) : 0);
// JavaScript's parseInt, as the movie read the homeowner's prices.
const leading = (text) => {
  const n = parseInt(text, 10);
  return Number.isNaN(n) ? 0 : n;
};

// "Name,Id,Name,Id,...": the movie cleaned one trailing comma and split on every comma.
const pieces = (text) => String(text ?? '').replace(/,$/, '').split(',');

function apply(state, calls, said) {
  for (const [name, ...args] of calls) {
    if (name === 'LM_AddTreeEntries') {
      for (const raw of args) {
        const [text = '', parent, id, callback] = String(raw).split(';;');
        if (text === '') continue; // the movie left these out
        state.entries.push({ id: whole(id), parent: whole(parent), callback: whole(callback), text: said(text) });
      }
    } else if (name === 'LM_SetSortingEnabled') state.sort = !!args[0];
    else if (name === 'setTextEntryMenuText') state.text = String(args[0] ?? '');
    else if (name === 'setWheelOptions') args.slice(0, 8).forEach((text, i) => (state.options[i].text = said(trimmed(text))));
    else if (name === 'setWheelOptionLabels') args.slice(0, 8).forEach((text, i) => (state.options[i].label = said(trimmed(text))));
    else if (name === 'setWheelOptionIcons') args.slice(0, 8).forEach((text, i) => (state.options[i].icon = trimmed(text)));
    else if (name === 'setWheelOptionIconColors') args.slice(0, 8).forEach((color, i) => (state.options[i].iconColor = Number(color)));
    else if (name === 'setWheelOptionTextColors') args.slice(0, 8).forEach((color, i) => (state.options[i].textColor = Number(color)));
    else if (name === 'setWheelOptionsEnabled') args.slice(0, 8).forEach((on, i) => (state.options[i].enabled = !!on && Number(on) >= 1));
    else if (name === 'setWheelSelection') state.selected = Number(args[0]);
    else if (name === 'setWheelForm') {
      const form = args[0];
      state.form = form ? { name: form.list ? said('$Group') : String(form.name ?? ''), actors: (form.actors ?? []).map((actor) => ({ ...actor })) } : null;
    } else if (name === 'initListData') {
      // An empty option or "None" ends the list; the movie translated each.
      state.entries = [];
      for (const option of args) {
        if (option === '' || String(option).toLowerCase() === 'none') break;
        state.entries.push({ id: state.entries.length, parent: -1, callback: -1, text: said(option) });
      }
    } else if (name === 'initListParams') {
      [state.title, state.start, state.default] = [said(args[0] ?? ''), Number(args[1] ?? -1), Number(args[2] ?? -1)];
    } else if (name === 'initData') {
      [state.title, state.text] = [said(args[0] ?? ''), said(args[1] ?? '')];
    } else if (name === 'getFollowersFromString') {
      state.followers = [];
      const all = String(args[0] ?? '');
      if (all === '') continue;
      const list = pieces(all);
      for (let i = 0; i + 1 < list.length; i += 2) if (list[i] && list[i + 1]) state.followers.push({ name: list[i], enabled: true, id: list[i + 1] });
      const off = pieces(args[1]);
      for (let i = 0; i + 1 < off.length; i += 2) for (const follower of state.followers) if (follower.id === off[i + 1]) follower.enabled = false;
    } else if (name === 'PushEntry') {
      state.items.push({ text: said(args[0] ?? ''), equip: Math.min(4, Math.max(0, Number(args[3]) || 0)), mod: String(args[2] ?? ''), id: Number(args[1]) || 0 });
    } else if (name === 'SetSenderID') state.sender = Number(args[0]) >>> 0;
    else if (name === 'addItem') state.traits.push({ title: said(args[0] ?? ''), description: said(args[1] ?? ''), image: String(args[2] ?? '') });
    else if (name === 'setMaxSelection') state.max = Number(args[0]);
    else if (name === 'setMinSelection') state.min = Number(args[0]);
    else if (name === 'setData' && state.kind === 'homeowner') {
      const parts = String(args[0] ?? '').split('|');
      state.houses = parts.slice(1).map((part, i) => {
        const [price, weekly] = part.split(',');
        return { title: said(`$BIGTRAIT_HOME${i + 1}`), text: said(`$BIGTRAIT_HOME${i + 1}_DESC`), price: leading(price), weekly: leading(weekly) };
      });
    } else if (name === 'setData' && state.kind === 'mortgage') {
      const [installments, installmentAmount, totalDebt, amountPaid, remaining, payKey] = args.map((n) => Math.trunc(Number(n)) || 0);
      Object.assign(state, { installments: installments ?? 0, installmentAmount: installmentAmount ?? 0, totalDebt: totalDebt ?? 0, amountPaid: amountPaid ?? 0, remaining: remaining ?? 0 });
      state.canPay = (payKey ?? 0) !== 0;
    }
  }
}

// What the page is sent: the plugin's fields only (the item list's mods and ids and the sender stay with the plugin).
const forPage = (state) => {
  const page = { ...state };
  delete page.sender;
  if (page.items) page.items = page.items.map(({ text, equip }) => ({ text, equip }));
  if (page.followers) page.followers = page.followers.map(({ name, enabled }) => ({ name, enabled }));
  return page;
};

// The picture a trait's image stands for: drawn from its name, so that every trait looks different.
function drawn(key) {
  let hash = 7;
  for (const c of key) hash = (hash * 31 + c.charCodeAt(0)) >>> 0;
  const hue = hash % 360;
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="hsl(${hue},45%,30%)"/><stop offset="1" stop-color="hsl(${(hue + 60) % 360},55%,12%)"/></linearGradient></defs><rect width="512" height="512" fill="url(#g)"/><circle cx="256" cy="230" r="${70 + (hash % 50)}" fill="none" stroke="hsl(${hue},70%,70%)" stroke-width="6" opacity=".7"/><path d="M256 140 L300 240 L256 330 L212 240 Z" fill="hsl(${(hue + 30) % 360},60%,65%)" opacity=".55"/></svg>`;
  return `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}`;
}

export default {
  title: 'CustomMenu screens (UIExtensions and the Papyrus mods)',
  page: 'uiext',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const translations = data.translations ?? {};
    const menus = data.menus ?? [];
    let current = 0; // the menu the mod has open, in menus
    let built = null; // { state, said } of the menu up
    let serial = 0;
    let taken = -1; // the serial an answer was taken for
    let next = -1; // the menu the mod's script opens once this one has closed

    const menuOf = () => menus[current];
    const named = () => `${menuOf()?.mod ?? 'The mod'}'s ${menuOf()?.movie ?? 'menu'}`;

    // The mod's script answered: the mod events go, as the movie sent them, and CustomMenu closes.
    function finish(events, answer) {
      for (const event of events) game.note(event);
      game.note('CustomMenu closes');
      const then = menuOf()?.then ?? {};
      next = then[answer] ?? then['*'] ?? -1;
      game.close();
    }

    // A mod event the plugin sends: name, text, number, and the sender form's id when there is one.
    const event = (name, text = '', number = 0, form = 0) => `${name} ("${text}", ${number}${form ? `, sender ${form}` : ''})`;

    return {
      // The menu, with its serial, once the mod's data has come.
      state() {
        if (!menuOf()) return { serial: ++serial };
        built = build(menuOf(), translations);
        game.note(`${named()} opens in CustomMenu: the page stands in front of it`);
        return { ...forPage(built.state), serial: ++serial };
      },

      onPage(text) {
        const [kind, number, ...rest] = text.split('|');
        const state = built?.state;
        if (kind === 'picture') {
          const key = [number, ...rest].join('|');
          const has = state?.kind === 'traits' && state.traits.some((trait) => trait.image === key);
          if (!has) return game.note(`the page asked for a picture the menu has not: ${key}`);
          game.note(`picture ${key} read`);
          const missing = (menuOf().missing ?? []).includes(key);
          setTimeout(() => game.update({ picture: { key, url: missing ? null : drawn(key) } }), 120);
          return;
        }
        if (!state || Number(number) !== serial) return game.note(`an answer for a menu that has gone: ${text}`);
        if (kind === 'wheelfocus') {
          const place = Number(rest[0]);
          if (state.kind === 'wheel' && place >= 0 && place < 8) game.note(`UIWheelMenu_SetOption (${place})`);
          return;
        }

        // The answers that do not end the menu.
        if (kind === 'squad' && (rest[0] === 'toggle' || rest[0] === 'hide')) {
          const place = Number(rest[1]);
          const follower = state.followers[place];
          if (state.kind !== 'squad' || !follower) return game.note(`no follower at ${place}`);
          if (rest[0] === 'hide') {
            game.note(event('QuickFollowerMenu_Delete', 'follower to remove', 1, follower.id));
            state.followers.splice(place, 1);
          } else {
            const on = rest[2] === '1';
            game.note(event('QuickFollowerMenu_Toggle', on ? 'false to true' : 'true to false', on ? 1 : 0, follower.id));
            follower.enabled = on;
          }
          return;
        }
        if (kind === 'mortgage' && rest[0] === 'pay') {
          if (state.kind !== 'mortgage' || !state.canPay) return game.note('Pay with no pay key: not taken');
          game.note(event('Traits_MortgagePapersPay'));
          const paid = menuOf().paid;
          if (paid) {
            // The script pays and sends the figures again.
            apply(state, paid, built.said);
            game.update({ ...forPage(state), serial: ++serial });
          }
          return;
        }
        if (taken === serial) return game.note(`a second answer for the same menu, not taken: ${text}`);
        if (kind !== state.kind && !(kind === 'text' && state.kind === 'text')) return game.note(`an answer for another kind of menu: ${text}`);

        if (kind === 'list') {
          const place = Number(rest[0]);
          const entry = state.entries[place];
          if (state.title !== undefined) {
            // UILib: one event, the entry chosen or the one active as the menu opened.
            if (place !== -1 && !entry) return game.note(`no entry at ${place}`);
            taken = serial;
            return finish([event('UILIB_1_listMenuClose', '', place === -1 ? state.start : place)], String(place));
          }
          if (place === -1) {
            taken = serial;
            return finish(['UIListMenu_SelectItemText ("", -1)', 'UIListMenu_SelectItem ("-1", -1)', 'UIListMenu_CloseMenu'], '-1');
          }
          if (!entry) return game.note(`no entry at ${place}`);
          if (state.entries.some((other) => other.parent === entry.id)) return game.note(`entry ${place} has children: the page opens them`);
          taken = serial;
          return finish([`UIListMenu_SelectItemText ("${entry.text}", ${entry.callback})`, `UIListMenu_SelectItem ("${entry.id}", ${entry.callback})`, 'UIListMenu_CloseMenu'], String(place));
        }

        if (kind === 'text') {
          const accepted = rest[0] === '1';
          const typed = rest.slice(1).join('|');
          if (state.title !== undefined) {
            taken = serial;
            return finish([event('UILIB_1_textInputClose', typed, accepted ? 0 : 1), 'text input off'], accepted ? '1' : '0');
          }
          if (accepted && !typed) return game.note('Accept with no text: not taken, as the movie took none');
          taken = serial;
          return finish([`UITextEntryMenu_TextChanged ("${accepted ? typed : ''}")`, 'UITextEntryMenu_CloseMenu', 'text input off'], accepted ? '1' : '0');
        }

        if (kind === 'wheel') {
          const place = Number(rest[0]);
          if (place !== -1 && !state.options[place]?.enabled) return game.note(`place ${place} cannot be chosen`);
          taken = serial;
          return finish(['UIWheelMenu_CloseMenu', `UIWheelMenu_ChooseOption (${place})`], String(place));
        }

        if (kind === 'squad') {
          if (rest[0] === 'close') {
            taken = serial;
            return finish([event('QuickFollowerMenu', 'CloseMenuNoChoice')], 'close');
          }
          if (rest[0] === 'command' && ['StopWaiting', 'StartWaiting', 'Teleport', 'Inventory'].includes(rest[1])) {
            taken = serial;
            return finish([event('QuickFollowerMenu', rest[1]), event('QuickFollowerMenu', 'CloseMenuNoChoice'), 'sound UISkillsFocus'], rest[1]);
          }
          return game.note(`not a squad answer: ${text}`);
        }

        if (kind === 'items') {
          const place = Number(rest[0]);
          if (place === -1) {
            taken = serial;
            return finish([event('QuickItemMenu_CloseMenu')], '-1');
          }
          const item = state.items[place];
          if (!item) return game.note(`no item at ${place}`);
          taken = serial;
          return finish([event('QuickItemMenu_SelectItem', item.mod, item.id, state.sender), event('QuickItemMenu_CloseMenu')], String(place));
        }

        if (kind === 'traits') {
          const chosen = (rest[0] ?? '') === '' ? [] : rest[0].split(',').map(Number);
          const bad = chosen.some((place, i) => !state.traits[place] || chosen.indexOf(place) !== i);
          if (bad || chosen.length < state.min || chosen.length > Math.max(state.max, 0)) return game.note(`a choice the limits do not allow: ${rest[0]}`);
          taken = serial;
          return finish([event('b612_TraitsMenu_Close', chosen.join(','))], chosen.join(','));
        }

        if (kind === 'homeowner') {
          const house = Number(rest[1]);
          if (!['visit', 'purchase'].includes(rest[0]) || !(house >= 1 && house <= state.houses.length)) return game.note(`not a house: ${text}`);
          taken = serial;
          return finish([event(rest[0] === 'visit' ? 'Traits_VisitHouse' : 'Traits_PurchaseHouse', String(house))], `${rest[0]}${house}`);
        }

        if (kind === 'mortgage' && rest[0] === 'close') {
          taken = serial;
          return finish([event('Traits_MortgagePapersClose')], 'close');
        }
      },

      // The mod's script opens the next menu, if the answer leads to one; else the first comes back for F4.
      closed() {
        built = null;
        if (next >= 0 && menus[next]) {
          current = next;
          next = -1;
          setTimeout(() => game.reopen(), 300);
        } else {
          current = 0;
          next = -1;
        }
      },

      events: [
        {
          id: 'more',
          label: 'The mod sends more while the menu is up',
          run() {
            const more = menuOf()?.more;
            if (!built || !more?.length) return game.note('this menu has nothing more to send');
            apply(built.state, more, built.said);
            game.update({ ...forPage(built.state), serial: ++serial });
          },
        },
        {
          id: 'modCloses',
          label: 'The mod closes CustomMenu itself',
          run() {
            if (!built) return;
            game.note('the mod closed CustomMenu: the page goes, and nothing is answered');
            next = -1;
            game.close();
          },
        },
        {
          id: 'surfaceOff',
          label: "Lodestar's UIExtensions setting is switched off",
          run() {
            if (!built) return;
            game.note("the surface is off: the page goes, and the mod's own movie comes into view");
            next = -1;
            game.close();
          },
        },
      ],
    };
  },
};
