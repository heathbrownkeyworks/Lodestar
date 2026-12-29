#include "surfaces/skills/Skills.h"

#include "core/Frame.h"
#include "core/InputMap.h"
#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/effects/Survival.h"
#include "surfaces/effects/SurvivalLevel.h"
#include "surfaces/levelup/LevelUp.h"
#include "surfaces/skills/Tree.h"

#undef PlaySound  // Windows' macro, which would rename the game's function

namespace Lodestar::Skills
{
    namespace
    {
        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::StatsMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "skills", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // The game has built its menu since the page was last shown: the next show is a fresh one, not the
        // page coming back from under the level-up menu.
        std::atomic_bool g_fresh{ true };

        // The actor value of the skill the page was last on, or below 0 before the first. Kept from one open
        // to the next, so the page opens where the player left it.
        std::atomic<int> g_at{ -1 };

        // The game's menu is open and hidden under one of Lodestar's pages. Kept by the watch, read by the
        // mouse guard on the thread the game polls its input on.
        std::atomic_bool g_under{ false };

        bool IsBeastTree(RE::ActorValue a_value)
        {
            return a_value == RE::ActorValue::kVampirePerks || a_value == RE::ActorValue::kWerewolfPerks;
        }

        // Asked as the engine builds the menu. As a Vampire Lord or a werewolf the game's menu shows that
        // form's one tree, whose perk points the game keeps somewhere the library's headers do not name: the
        // game's own menu is shown then. What the menu holds when it is built is in the log, to learn from.
        bool Wants(RE::IMenu& a_built)
        {
            g_fresh = true;
            const auto& menu = static_cast<RE::StatsMenu&>(a_built).GetRuntimeData();
            std::string trees;
            for (const auto tree : menu.skillTrees) {
                trees += std::to_string(std::to_underlying(tree)) + ' ';
            }
            const auto* controls = RE::MenuControls::GetSingleton();
            const bool  beastForm = controls && controls->InBeastForm();
            const bool  beastTree = menu.selectedTree < menu.skillTrees.size() && IsBeastTree(menu.skillTrees[menu.selectedTree]);
            const bool  ready = g_shell.Ready();
            SKSE::log::debug("[skills] built: trees [ {}], {} of them selectable, on tree {}, state {}; the player {} in a beast form, the tree is {}: {}",
                trees, menu.numSelectableTrees, menu.selectedTree, menu.menuState.underlying(), beastForm ? "is" : "is not",
                beastTree ? "a beast form's" : "a skill's or not known yet",
                beastForm || beastTree ? "the game's own menu is shown" : ready ? "the page's" : "the page is not ready, the game's own menu is shown");
            return ready && !beastForm && !beastTree;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // The player as the page shows them: the name and race as the game prints them, the level, how far the
        // next one is and whether it is waiting (as the Tab menu's page reads them, surfaces/hub/Hub.cpp), the
        // perks to spend, the dragon souls held, and the three attributes at their full: what stays with the
        // player and what is on them for a time, as the game's own bars count their full. Null when the game
        // has no player. Also read on the engine's input thread: values and names only.
        Core::Json Player()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return nullptr;
            }
            Core::Json told = Core::Json::object();
            if (const char* name = player->GetName(); name && *name) {
                told["name"] = name;
            }
            const auto* race = player->GetRace();
            if (const char* name = race ? race->GetName() : nullptr; name && *name) {
                told["race"] = name;
            }
            told["level"] = player->GetLevel();
            if (const auto* skills = player->GetInfoRuntimeData().skills; skills && skills->data) {
                const bool hasXp = skills->data->levelThreshold > 0.0f && skills->data->xp >= skills->data->levelThreshold;
                const bool sleepReq = Effects::SurvivalLevel::SleepToLevelUpRequired();
                const bool sleeping = Effects::SurvivalLevel::IsPlayerSleeping();
                told["progress"] = Part(skills->data->xp, skills->data->levelThreshold);
                told["levelUp"] = Effects::SurvivalLevel::CanLevelUpNow(hasXp, sleepReq, sleeping);
                told["sleepToLevelUp"] = Effects::SurvivalLevel::NeedsSleepToLevelUp(hasXp, sleepReq, sleeping);
            }
            told["perkPoints"] = int{ player->GetGameStatsData().perkCount };
            if (const auto* values = player->AsActorValueOwner()) {
                told["dragonSouls"] = Whole(values->GetActorValue(RE::ActorValue::kDragonSouls));
                const std::pair<const char*, RE::ActorValue> attributes[] = {
                    { "health", RE::ActorValue::kHealth },
                    { "magicka", RE::ActorValue::kMagicka },
                    { "stamina", RE::ActorValue::kStamina },
                };
                for (const auto& [name, value] : attributes) {
                    const int full = Whole(values->GetPermanentActorValue(value) +
                                           player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, value));
                    const int base = Whole(values->GetBaseActorValue(value));
                    told[name] = full;
                    if (full != base) {
                        told[std::string{ name } + "Mod"] = full - base;
                    }
                }
            }
            Core::Json statusEffects = Core::Json::array();
            std::vector<std::uint32_t> seenSpells;
            for (const auto& row : Effects::Survival::Read()) {
                if (statusEffects.size() >= 6) {
                    break;
                }
                if (row.id) {
                    seenSpells.push_back(row.id);
                }
                statusEffects.push_back({
                    { "name", row.name },
                    { "need", Effects::Survival::NameOf(row.need) },
                    { "harm", true },
                });
            }
            if (statusEffects.size() < 6) {
                if (auto* active = player->AsMagicTarget()->GetActiveEffectList()) {
                    for (const auto* effect : *active) {
                        if (statusEffects.size() >= 6) {
                            break;
                        }
                        const auto* base = effect ? effect->GetBaseObject() : nullptr;
                        if (!base || effect->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) ||
                            base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
                            continue;
                        }
                        const auto* spell = effect->spell;
                        const std::uint32_t key = spell ? spell->GetFormID() : base->GetFormID();
                        if (key && std::ranges::find(seenSpells, key) != seenSpells.end()) {
                            continue;
                        }
                        if (!base->IsDetrimental()) {
                            continue;
                        }
                        const char* effName = spell ? spell->GetFullName() : nullptr;
                        if (!effName || !*effName) {
                            effName = base->GetFullName();
                        }
                        if (!effName || !*effName) {
                            continue;
                        }
                        if (key) {
                            seenSpells.push_back(key);
                        }
                        statusEffects.push_back({
                            { "name", effName },
                            { "harm", true },
                        });
                    }
                }
            }
            if (!statusEffects.empty()) {
                told["effects"] = std::move(statusEffects);
            }
            return told;
        }

        // One perk of a tree in the game's own terms: its ranks' perks, first to last. tree.nodes and
        // tree.stars go together, place by place.
        struct Star
        {
            RE::BGSSkillPerkTreeNode* node;
            std::vector<RE::BGSPerk*> ranks;
        };

        struct Sky
        {
            std::vector<Node> nodes;
            std::vector<Star> stars;
        };

        // A perk's ranks: the perk and the chain of "next perk" from it (taken to be how the game's own menu
        // finds a perk's ranks; nothing else in a perk's record names them).
        std::vector<RE::BGSPerk*> RanksOf(RE::BGSPerk* a_perk)
        {
            constexpr std::size_t     kMost = 16;  // a chain that goes round would never end
            std::vector<RE::BGSPerk*> ranks;
            for (auto* perk = a_perk; perk && ranks.size() < kMost && std::ranges::find(ranks, perk) == ranks.end(); perk = perk->nextPerk) {
                ranks.push_back(perk);
            }
            return ranks;
        }

        // A skill's tree, read from its actor value's record: every node with a perk that can be reached from
        // the tree's first node, in the order of their indices. The first node has no perk; the first perks
        // hang from it. The perk's own conditions are run on the player for "met", which is the game's word.
        Sky Read(const RE::ActorValueInfo& a_info, RE::PlayerCharacter& a_player, bool a_checkConditions = true)
        {
            constexpr std::size_t                  kMost = 512;  // nodes; a tree has a few dozen
            std::vector<RE::BGSSkillPerkTreeNode*> found;
            if (a_info.perkTree) {
                found.push_back(a_info.perkTree);
            }
            for (std::size_t i = 0; i < found.size() && found.size() < kMost; ++i) {
                for (auto* child : found[i]->children) {
                    if (child && std::ranges::find(found, child) == found.end()) {
                        found.push_back(child);
                    }
                }
            }
            std::erase_if(found, [](const auto* a_node) { return !a_node->perk; });
            std::ranges::sort(found, {}, &RE::BGSSkillPerkTreeNode::index);
            // Two nodes with one index could not be told apart by the page: the first is kept.
            const auto repeats = std::ranges::unique(found, {}, &RE::BGSSkillPerkTreeNode::index);
            found.erase(repeats.begin(), repeats.end());

            Sky sky;
            for (auto* node : found) {
                Star star{ node, RanksOf(node->perk) };
                Node plain;
                plain.id = node->index;
                for (const auto* parent : node->parents) {
                    if (parent && parent->perk) {
                        plain.parents.push_back(parent->index);
                    }
                }
                for (auto* perk : star.ranks) {
                    plain.ranks.push_back({ a_player.HasPerk(perk),
                        a_checkConditions ? (!perk->perkConditions.head || perk->perkConditions.IsTrue(&a_player, &a_player)) : false });
                }
                sky.nodes.push_back(std::move(plain));
                sky.stars.push_back(std::move(star));
            }
            Link(sky.nodes);
            return sky;
        }

        // The skill level a perk asks for, read from its conditions: those that hold the skill's own value
        // (with or without what is on the player for a time) to be at least, or more than, a number.
        // Believed, not seen running: such a condition keeps the actor value's number as its first parameter.
        int LevelOf(const RE::BGSPerk& a_perk, RE::ActorValue a_skill)
        {
            using Function = RE::FUNCTION_DATA::FunctionID;
            using Op = RE::CONDITION_ITEM_DATA::OpCode;
            std::vector<LevelCheck> checks;
            for (const auto* item = a_perk.perkConditions.head; item; item = item->next) {
                const auto& data = item->data;
                const auto  function = data.functionData.function.get();
                const auto  op = data.flags.opCode;
                if ((function == Function::kGetBaseActorValue || function == Function::kGetActorValue) && !data.flags.global &&
                    (op == Op::kGreaterThanOrEqualTo || op == Op::kGreaterThan) &&
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(data.functionData.params[0])) ==
                        static_cast<std::uint32_t>(std::to_underlying(a_skill))) {
                    checks.push_back({ op == Op::kGreaterThanOrEqualTo, data.comparisonValue.f });
                }
            }
            return LevelAsked(checks);
        }

        // A form's name as the game prints it.
        std::string Named(const RE::TESForm& a_form)
        {
            const char* name = a_form.GetName();
            return name ? name : "";
        }

        std::string Described(RE::TESDescription& a_description, RE::TESForm& a_form)
        {
            RE::BSString text;
            a_description.GetDescription(text, &a_form);
            return text.c_str() ? text.c_str() : "";
        }

        // The game's record of a skill, or null.
        RE::ActorValueInfo* InfoOf(const Skill& a_skill)
        {
            return RE::ActorValueList::GetActorValueInfo(static_cast<RE::ActorValue>(a_skill.value));
        }

        // The skills, each with its name and description from its actor value's record, its level with and
        // without what is on the player for a time, the experience toward its next level and the times it
        // was made legendary from the player's own record of it, and the ranks taken in its tree. With them
        // the player. "canLegendary" is always false: see Legendary.
        void SendSkills()
        {
            auto*       player = RE::PlayerCharacter::GetSingleton();
            const auto* values = player ? player->AsActorValueOwner() : nullptr;
            if (!values) {
                return;
            }
            const auto* kept = player->GetInfoRuntimeData().skills;
            const auto* record = kept ? kept->data : nullptr;
            Core::Json  skills = Core::Json::array();
            for (const auto& skill : kSkills) {
                auto* info = InfoOf(skill);
                if (!info) {
                    SKSE::log::warn("[skills] the game has no record of {} (actor value {})", skill.id, skill.value);
                    continue;
                }
                const auto value = static_cast<RE::ActorValue>(skill.value);
                const int  level = Whole(values->GetActorValue(value));
                const int  base = Whole(values->GetBaseActorValue(value));
                const auto count = Counted(Read(*info, *player, false).nodes);
                Core::Json told{
                    { "id", skill.id },
                    { "name", Named(*info) },
                    { "group", skill.group },
                    { "level", level },
                    { "canLegendary", false },
                    { "description", Described(*info, *info) },
                    { "perks", { { "taken", count.taken }, { "of", count.of } } },
                };
                if (level != base) {
                    told["mod"] = level - base;
                }
                if (const auto place = static_cast<std::size_t>(skill.value - kFirstSkill); record && place < std::size(record->skills)) {
                    told["progress"] = Part(record->skills[place].xp, record->skills[place].levelThreshold);
                    told["legendary"] = record->legendaryLevels[place];
                }
                skills.push_back(std::move(told));
            }
            g_shell.Update({ { "skills", std::move(skills) }, { "player", Player() } });
        }

        // One skill's tree: each node with its place (its grid column and row with the game's own offsets
        // added: believed to be how the game's sky places a star, with the row counted upward), the nodes it
        // hangs from, whether the way to it is open, and its ranks with their names, descriptions, the skill
        // level each asks for, and whether the player has it and meets its conditions.
        void SendTree(const Skill& a_skill)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* info = InfoOf(a_skill);
            if (!player || !info) {
                return;
            }
            const Sky  sky = Read(*info, *player);
            Core::Json tree = Core::Json::array();
            for (std::size_t i = 0; i < sky.nodes.size(); ++i) {
                const auto& node = sky.nodes[i];
                const auto& star = sky.stars[i];
                Core::Json  ranks = Core::Json::array();
                for (std::size_t rank = 0; rank < star.ranks.size(); ++rank) {
                    auto* perk = star.ranks[rank];
                    ranks.push_back({
                        { "name", Named(*perk) },
                        { "description", Described(*perk, *perk) },
                        { "level", LevelOf(*perk, static_cast<RE::ActorValue>(a_skill.value)) },
                        { "taken", node.ranks[rank].taken },
                        { "met", node.ranks[rank].met },
                    });
                }
                tree.push_back({
                    { "id", node.id },
                    { "x", static_cast<float>(star.node->perkGridX) + star.node->horizontalPosition },
                    { "y", static_cast<float>(star.node->perkGridY) + star.node->verticalPosition },
                    { "parents", node.parents },
                    { "open", Open(node, sky.nodes) },
                    { "ranks", std::move(ranks) },
                });
            }
            g_shell.Update({ { "of", a_skill.id }, { "tree", std::move(tree) } });
        }

        // The player said yes to the next rank of a perk. Everything the page went by is looked at again here.
        // The perk is given as a script or the console gives the player one (the actor's AddPerk), and one
        // perk to spend is taken from the player's count. Believed, not seen running: that this is all the
        // game's own menu does to the player when a perk is taken there, besides lighting its star.
        void Take(const Skill& a_skill, std::uint32_t a_node)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* info = InfoOf(a_skill);
            if (!player || !info) {
                return;
            }
            auto&      points = player->GetGameStatsData().perkCount;
            const Sky  sky = Read(*info, *player);
            const auto taking = CanTake(sky.nodes, a_node, points);
            if (taking != Taking::kCan) {
                SKSE::log::info("[skills] take {} node {}: refused, {} ({} to spend)", a_skill.id, a_node, Why(taking), int{ points });
                return;
            }
            const auto  place = static_cast<std::size_t>(Find(sky.nodes, a_node) - sky.nodes.data());
            auto*       perk = sky.stars[place].ranks[static_cast<std::size_t>(NextRank(sky.nodes[place]))];
            const auto  name = Named(*perk);
            player->AddPerk(perk);
            if (!player->HasPerk(perk)) {
                // No point is spent on a perk the game does not say the player has.
                SKSE::log::warn("[skills] take {} node {}: the game does not say the player has \"{}\" ({:08X}) after it was given; no perk to spend was taken",
                    a_skill.id, a_node, name, perk->GetFormID());
                return;
            }
            --points;
            RE::PlaySound("UISkillsPerkSelect2D");
            SKSE::log::info("[skills] take {} node {}: the player has \"{}\" ({:08X}), {} left to spend", a_skill.id, a_node, name, perk->GetFormID(),
                int{ points });
            SendSkills();
            SendTree(a_skill);
        }

        // The page never asks: no skill is said to be one the game would make legendary. The game's own menu
        // does it in its own code (the skill back to its start, its perks back as points, the count up), and
        // the library's headers name no function for it: putting it together by hand from its parts is not
        // tried.
        void Legendary(const Skill& a_skill)
        {
            SKSE::log::info("[skills] legendary {}: not done, Lodestar has no way to make a skill legendary", a_skill.id);
        }

        // The player asked for the level that is waiting. The game opens its level-up menu itself when its
        // skills menu opens with a level waiting; this is for a level that is still waiting afterwards.
        // Believed, not seen running: that showing the game's "LevelUp Menu" is all the game does to offer a
        // level. The page keeps the keyboard until it opens, stays drawn under it (StayUnder), and comes back
        // when it has closed.
        void LevelUp()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* skills = player ? player->GetInfoRuntimeData().skills : nullptr;
            auto* queue = RE::UIMessageQueue::GetSingleton();
            if (!skills || !skills->data || !skills->CanLevelUp() || !queue) {
                SKSE::log::info("[skills] level up: no level is waiting");
                return;
            }
            if (Effects::SurvivalLevel::SleepToLevelUpRequired() && !Effects::SurvivalLevel::IsPlayerSleeping()) {
                SKSE::log::info("[skills] level up: blocked while sleep-to-level-up is active");
                return;
            }
            SKSE::log::info("[skills] level up: asking the game for its level-up menu");
            queue->AddMessage(RE::LevelUpMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }

        // Looks at the game's menu once a frame while it is open and hidden. The keyboard and the pad are kept
        // from the game by the host while the page has them, but the mouse's buttons and wheel reach the
        // game's menu controls before the host hears of them, and this menu acts on what it is handed in the
        // game's own code. The mouse guard below should keep that from it. Should the game's menu go into a
        // tree all the same (where it would let a perk be taken, unseen), the page gives way and the game's
        // own menu is shown from then on.
        class Watch final : public Core::Frame::Tick
        {
        public:
            // Game thread.
            void Start()
            {
                if (!_on) {
                    _on = true;
                    _state = _tree = ~0u;
                    _settled = false;
                    _reshown = false;
                    Core::Frame::Use(*this);
                }
            }

            void Stop()
            {
                _on = false;
                g_under = false;
                Core::Frame::Unuse(*this);
            }

            void OnFrame() override
            {
                auto*      ui = RE::UI::GetSingleton();
                const auto open = ui ? ui->GetMenu(g_shadow.Menu()) : nullptr;
                if (!open || !g_shadow.Hidden()) {
                    Stop();
                    return;
                }
                if (ui->IsMenuOpen(RE::LevelUpMenu::MENU_NAME) && !LevelUp::Shadowing()) {
                    g_shell.StepAsideFromUnder();
                }
                g_under = true;
                // The game shows its own movie again while its level-up menu is open above it (seen
                // 2026-11-25), which would show through the page drawn under that menu.
                if (g_shadow.HideAgain() && !_reshown) {
                    _reshown = true;
                    SKSE::log::debug("[skills] the game showed its own menu again under the page: hidden again (said once an open)");
                }
                const auto& menu = static_cast<RE::StatsMenu&>(*open).GetRuntimeData();
                const auto  state = menu.menuState.underlying();
                const auto  tree = menu.selectedTree;
                if (state == _state && tree == _tree) {
                    return;
                }
                SKSE::log::debug("[skills] the game's own menu, under the page: state {} (was {}), on tree {} (was {})", state,
                    static_cast<std::int32_t>(_state), tree, static_cast<std::int32_t>(_tree));
                _state = state;
                _tree = tree;
                const bool inTree = menu.menuState.get() == RE::StatsMenu::MenuState::kZoomed;
                if (inTree && _settled) {
                    SKSE::log::warn("[skills] the game's own menu went into a tree under the page: something reached it. The game's own menu is shown from here on");
                    g_shell.GiveBack();
                }
                // A menu that is in a tree from the start is not one that something reached.
                _settled = _settled || !inTree;
            }

        private:
            bool          _on = false;
            bool          _settled = false;  // the menu has been seen outside a tree since it opened
            bool          _reshown = false;  // the game's movie has been hidden again since this watch started
            std::uint32_t _state = ~0u;
            std::uint32_t _tree = ~0u;
        };

        Watch g_watch;

        // Ahead of the game's own menu controls among those the game tells of its input: while the game's menu
        // is hidden under one of Lodestar's pages, a press of a mouse button or a turn of its wheel loses the
        // name the game's controls gave it ("Click", "Zoom In"), so that nothing of the game's acts on it. The
        // host reads the same press by the button's number, and hands it to the page.
        // Believed, not seen running: that the game's menu knows a press by that name, as its other menus do.
        class MouseGuard final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_events || !g_under) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                bool asked = false;
                for (auto* event = *a_events; event; event = event->next) {
                    auto* button = event->GetDevice() == RE::INPUT_DEVICE::kMouse ? event->AsButtonEvent() : nullptr;
                    if (!button) {
                        continue;
                    }
                    // A menu of the game's own above the hidden one (its message box, with Lodestar's off)
                    // needs the mouse as the game names it: only while a page of Lodestar's has the keyboard.
                    if (!asked) {
                        asked = true;
                        const auto* api = Core::Host::Api();
                        if (!api || api->GetUIModeOwner() != Core::Host::Id()) {
                            break;
                        }
                    }
                    static const RE::BSFixedString kNoName{ "" };
                    button->SetUserEvent(kNoName);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MouseGuard g_mouse;

        // The keys that close the menu as the game's own does, besides the shell's: the key that opens the
        // skills and the Tab menu's. Read on the engine's input thread.
        Core::Json CloseKeys()
        {
            Core::Json  keys = Core::Json::array();
            const auto* events = RE::UserEvents::GetSingleton();
            if (events) {
                for (const RE::BSFixedString* event : { &events->quickStats, &events->tweenMenu }) {
                    for (const auto& key : Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, *event)) {
                        keys.push_back(key);
                    }
                }
            }
            return keys;
        }

        // "at" is the skill the page was last on; "resumed" says the page comes back from under a menu that
        // opened above it (the level-up menu), where it stays on the skill it was on.
        Core::Json Client::State()
        {
            Core::Json state{ { "resumed", !g_fresh.exchange(false) }, { "closeKeys", CloseKeys() } };
            if (Core::Json player = Player(); !player.is_null()) {
                state["player"] = std::move(player);
            }
            if (const auto* skill = SkillOf(g_at.load())) {
                state["at"] = skill->id;
            }
            return state;
        }

        // "skills"; "select|<id>" as the page's selection moves; "take|<id>|<node>"; "legendary|<id>";
        // "levelup". A skill the plugin does not know is ignored. The game's own sky is not turned to the
        // selected skill: the game does that in its own code, and the page draws the trees itself.
        void Client::OnPage(std::string_view a_message)
        {
            g_watch.Start();
            const auto  asked = Parse(a_message);
            const auto* skill = SkillOf(asked.id);
            switch (asked.what) {
            case Asked::What::kSkills:
                SendSkills();
                break;
            case Asked::What::kLevelUp:
                LevelUp();
                break;
            case Asked::What::kSelect:
                if (skill) {
                    g_at = skill->value;
                    SendTree(*skill);
                }
                break;
            case Asked::What::kTake:
                if (skill) {
                    Take(*skill, asked.node);
                }
                break;
            case Asked::What::kLegendary:
                if (skill) {
                    Legendary(*skill);
                }
                break;
            case Asked::What::kNothing:
                break;
            }
        }

        // The game's menu has no callback of its movie's that closes it, and its own way out is a key it reads
        // itself: it is asked to hide, as any menu is closed from outside.
        void Client::Close()
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                SKSE::log::debug("[skills] closing the game's menu");
                queue->AddMessage(RE::StatsMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        class SkillsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "skills"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Skills and perks" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[skills] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                auto* devices = RE::BSInputDeviceManager::GetSingleton();
                if (!devices) {
                    SKSE::log::error("[skills] the game has no input devices to listen to");
                    return false;
                }
                // The level-up menu is drawn over the skills, as the game's own is, only while Lodestar shadows it.
                g_shell.StayUnder(RE::LevelUpMenu::MENU_NAME, &LevelUp::Shadowing);
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                devices->PrependEventSink(&g_mouse);
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->RemoveEventSink(&g_mouse);
                }
                g_watch.Stop();
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<SkillsSurface>();
    }
}
