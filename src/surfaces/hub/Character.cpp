#include "surfaces/hub/Character.h"

#include "surfaces/effects/Survival.h"
#include "surfaces/effects/SurvivalLevel.h"
#include "surfaces/portraits/Look.h"
#include "surfaces/portraits/Portraits.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <mutex>
#include <unordered_map>

namespace Lodestar::Hub
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr RE::FormID kVampireKeyword = 0x0A82BB;    // Vampire, on every vampire race
        constexpr RE::FormID kBeastForm = 0x092C48;         // WerewolfChange, the werewolf's power
        constexpr RE::FormID kWarhammerKeyword = 0x06D930;  // WeapTypeWarhammer
        constexpr RE::FormID kFist = 0x0001F4;              // Unarmed, the weapon the game hits with when the hands are empty

        float Value(RE::ActorValueOwner& a_values, int a_value)
        {
            return a_values.GetActorValue(static_cast<RE::ActorValue>(a_value));
        }

        float Value(RE::ActorValueOwner& a_values, RE::ActorValue a_value)
        {
            return a_values.GetActorValue(a_value);
        }

        float GameFloat(const char* a_name, float a_vanilla)
        {
            auto*       settings = RE::GameSettingCollection::GetSingleton();
            const auto* setting = settings ? settings->GetSetting(a_name) : nullptr;
            return setting ? setting->GetFloat() : a_vanilla;
        }

        int GameInt(const char* a_name, int a_vanilla)
        {
            auto*       settings = RE::GameSettingCollection::GetSingleton();
            const auto* setting = settings ? settings->GetSetting(a_name) : nullptr;
            return setting ? setting->GetInteger() : a_vanilla;
        }

        std::string Text(const char* a_text)
        {
            return a_text ? a_text : "";
        }

        // Whether one of a Skyrim.esm quest's stages is done: among the stages it has run, or the ones waiting, with
        // the done flag set (the mod's util::quest::get_stages_if_complete).
        bool QuestStageDone(const QuestStages& a_quest)
        {
            auto* data = RE::TESDataHandler::GetSingleton();
            auto* quest = data ? data->LookupForm<RE::TESQuest>(a_quest.quest, "Skyrim.esm") : nullptr;
            if (!quest) {
                return false;
            }
            std::vector<std::uint16_t> done;
            if (quest->executedStages) {
                for (const auto& stage : *quest->executedStages) {
                    if (StageFlagsDone(stage.data.flags.underlying())) {
                        done.push_back(stage.data.index);
                    }
                }
            }
            if (quest->waitingStages) {
                for (const auto* stage : *quest->waitingStages) {
                    if (stage && StageFlagsDone(stage->data.flags.underlying())) {
                        done.push_back(stage->data.index);
                    }
                }
            }
            return AnyStageDone(done, a_quest.stages);
        }

        // The faction's own title for a rank, or "".
        std::string_view FactionTitle(RE::TESFaction& a_faction, std::int8_t a_rank, bool a_female)
        {
            std::int32_t index = 0;
            for (const auto* rank : a_faction.rankData) {
                if (index++ == a_rank) {
                    if (!rank) {
                        return {};
                    }
                    const char* male = rank->maleRankTitle.c_str();
                    const char* female = rank->femaleRankTitle.c_str();
                    return RankTitle(male ? male : "", female ? female : "", a_female);
                }
            }
            return {};
        }

        std::vector<Guild> ReadGuilds(RE::Actor& a_actor, bool a_female)
        {
            std::vector<std::pair<RE::TESFaction*, std::int8_t>> joined;
            a_actor.VisitFactions([&](RE::TESFaction* a_faction, std::int8_t a_rank) {
                if (a_faction && a_rank > -1) {
                    joined.emplace_back(a_faction, a_rank);
                }
                return false;
            });

            auto*              data = RE::TESDataHandler::GetSingleton();
            std::vector<Guild> guilds;
            for (const auto& rule : Guilds()) {
                if (rule.faction == 0) {
                    // No faction to be in: joined once one of its titles is reached.
                    if (auto rank = GuildRank(rule, "", QuestStageDone); !rank.empty()) {
                        guilds.push_back({ std::string{ rule.id }, std::string{ rule.name }, std::move(rank) });
                    }
                    continue;
                }
                // A DLC that is not loaded leaves its guild out.
                auto* faction = data ? data->LookupForm<RE::TESFaction>(rule.faction, rule.plugin) : nullptr;
                if (!faction) {
                    continue;
                }
                const auto member = std::ranges::find(joined, faction, &std::pair<RE::TESFaction*, std::int8_t>::first);
                if (member == joined.end()) {
                    continue;
                }
                guilds.push_back({ std::string{ rule.id }, std::string{ rule.name },
                    GuildRank(rule, FactionTitle(*faction, member->second, a_female), QuestStageDone) });
            }
            return guilds;
        }

        // A vampire has spent on the Vampire Lord's tree (the mod's rule) or wears a vampire race; a werewolf has
        // spent on the werewolf's tree (the mod's rule) or has the power to change.
        std::string Beast(RE::Actor& a_actor, RE::ActorValueOwner& a_values)
        {
            const auto* race = a_actor.GetRace();
            if (Value(a_values, RE::ActorValue::kVampirePerks) > 0.0f || (race && race->HasKeywordID(kVampireKeyword))) {
                return "vampire";
            }
            auto* change = RE::TESForm::LookupByID<RE::SpellItem>(kBeastForm);
            if (Value(a_values, RE::ActorValue::kWerewolfPerks) > 0.0f || (change && a_actor.HasSpell(change))) {
                return "werewolf";
            }
            return "";
        }

        // Each piece of light or heavy armor, or shield, worn counts toward the damage the armor takes off.
        int ArmorPieces(RE::Actor& a_actor)
        {
            int  pieces = 0;
            auto inventory = a_actor.GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsArmor(); });
            for (const auto& [item, entry] : inventory) {
                const auto& [count, data] = entry;
                const auto* armor = item ? item->As<RE::TESObjectARMO>() : nullptr;
                if (armor && count > 0 && data && data->IsWorn() && (armor->IsLightArmor() || armor->IsHeavyArmor() || armor->IsShield())) {
                    ++pieces;
                }
            }
            return pieces;
        }

        std::optional<Hand> ReadHand(RE::Actor& a_actor, RE::ActorValueOwner& a_values, bool a_left)
        {
            auto*       entry = a_actor.GetEquippedEntryData(a_left);
            const auto* weapon = entry && entry->object ? entry->object->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon) {
                return std::nullopt;  // empty, or a spell, a shield or a torch
            }
            const int type = static_cast<int>(weapon->GetWeaponType());
            Hand      hand;
            hand.hand = a_left ? "left" : "right";
            hand.name = Text(entry->GetDisplayName());
            hand.kind = WeaponKind(type, weapon->HasKeywordID(kWarhammerKeyword));
            // The player's: what the inventory shows for it (the mod's damage, damage_left). A follower's: the
            // weapon's own damage, as the game has no inventory figure for anyone else.
            auto* player = a_actor.IsPlayerRef() ? static_cast<RE::PlayerCharacter*>(&a_actor) : nullptr;
            hand.damage = player ? player->GetDamage(entry) : static_cast<float>(weapon->GetAttackDamage());
            hand.speed = WeaponSpeed(weapon->GetSpeed(),
                Value(a_values, a_left ? RE::ActorValue::kLeftWeaponSpeedMultiply : RE::ActorValue::kWeaponSpeedMult));
            hand.reach = weapon->GetReach();
            hand.stagger = weapon->GetStagger();
            return hand;
        }

        std::vector<Hand> ReadHands(RE::Actor& a_actor, RE::ActorValueOwner& a_values)
        {
            std::vector<Hand> hands;
            auto              right = ReadHand(a_actor, a_values, false);
            auto              left = ReadHand(a_actor, a_values, true);
            // A weapon that holds both hands is the right hand's alone.
            if (right && left) {
                const auto* rightEntry = a_actor.GetEquippedEntryData(false);
                const auto* leftEntry = a_actor.GetEquippedEntryData(true);
                const auto* weapon = rightEntry && rightEntry->object ? rightEntry->object->As<RE::TESObjectWEAP>() : nullptr;
                if (weapon && leftEntry && leftEntry->object == rightEntry->object && TwoHanded(static_cast<int>(weapon->GetWeaponType()))) {
                    left.reset();
                }
            }
            if (right) {
                hands.push_back(std::move(*right));
            }
            if (left) {
                hands.push_back(std::move(*left));
            }
            if (hands.empty()) {
                // No weapon in either hand: the fists, with the game's unarmed weapon for speed, reach and stagger.
                Hand fists;
                fists.hand = "right";
                fists.name = "Unarmed";
                fists.kind = "unarmed";
                fists.damage = Value(a_values, RE::ActorValue::kUnarmedDamage);
                const auto* fist = RE::TESForm::LookupByID<RE::TESObjectWEAP>(kFist);
                fists.speed = WeaponSpeed(fist ? fist->GetSpeed() : 1.0f, Value(a_values, RE::ActorValue::kWeaponSpeedMult));
                fists.reach = fist ? fist->GetReach() : 1.0f;
                fists.stagger = fist ? fist->GetStagger() : 0.0f;
                hands.push_back(std::move(fists));
            }
            return hands;
        }

        // A follower's spells and powers: those of their base (the NPC record's spell list) and those given since
        // (addedSpells), each once. A spell of a magic school under its school, a power or lesser power as a power;
        // abilities, diseases, shouts and the rest are left out, as is anything with no name.
        std::vector<Spell> ReadSpells(RE::Actor& a_actor)
        {
            std::vector<RE::SpellItem*> known;
            const auto                  add = [&](RE::SpellItem* a_spell) {
                if (a_spell && std::ranges::find(known, a_spell) == known.end()) {
                    known.push_back(a_spell);
                }
            };
            if (const auto* base = a_actor.GetActorBase(); base && base->actorEffects && base->actorEffects->spells) {
                for (std::uint32_t i = 0; i < base->actorEffects->numSpells; ++i) {
                    add(base->actorEffects->spells[i]);
                }
            }
            for (auto* spell : a_actor.GetActorRuntimeData().addedSpells) {
                add(spell);
            }

            std::vector<Spell> spells;
            for (auto* item : known) {
                const std::string name = Text(item->GetFullName());
                if (name.empty()) {
                    continue;
                }
                const auto type = item->GetSpellType();
                Spell      spell;
                spell.name = name;
                if (type == RE::MagicSystem::SpellType::kPower || type == RE::MagicSystem::SpellType::kLesserPower) {
                    spell.school = "power";
                } else if (type == RE::MagicSystem::SpellType::kSpell) {
                    spell.school = SpellSchool(static_cast<int>(item->GetAssociatedSkill()));
                    if (spell.school.empty()) {
                        continue;
                    }
                    const auto* costliest = item->GetCostliestEffectItem();
                    const auto* effect = costliest ? costliest->baseEffect : nullptr;
                    spell.tier = SpellTier(effect ? effect->GetMinimumSkillLevel() : 0);
                    spell.cost = item->CalculateMagickaCost(&a_actor);
                    spell.perSecond = item->GetCastingType() == RE::MagicSystem::CastingType::kConcentration;
                } else {
                    continue;
                }
                spells.push_back(std::move(spell));
            }
            constexpr std::string_view kTiers[] = { "novice", "apprentice", "adept", "expert", "master" };
            const auto                 rank = [&](const Spell& a_spell) {
                return std::ranges::find(kTiers, a_spell.tier) - std::begin(kTiers);
            };
            std::ranges::stable_sort(spells, [&](const Spell& a, const Spell& b) {
                return std::pair{ rank(a), a.name } < std::pair{ rank(b), b.name };
            });
            return spells;
        }

        // ---- The race menu, once the Tab menu has closed ----

        void ShowRaceMenu()
        {
            auto* ui = RE::UI::GetSingleton();
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || (ui && ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME))) {
                return;
            }
            // As the console's showracemenu: a script compiled and run on the player.
            auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
            auto* script = factory ? factory->Create() : nullptr;
            if (!script) {
                SKSE::log::warn("[hub] no script to open the race menu with");
                return;
            }
            script->SetCommand("showracemenu");
            script->CompileAndRun(player);
            delete script;
        }

        // Waits for the Tab menu to close after OpenAfterTabMenu asked it to, then runs what it was given on the
        // game thread. Menu events come on the engine's input thread.
        class TweenClosed final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            void Arm(std::function<void()> a_then)
            {
                if (!_listening) {
                    if (auto* ui = RE::UI::GetSingleton()) {
                        ui->AddEventSink<RE::MenuOpenCloseEvent>(this);
                        _listening = true;
                    }
                }
                {
                    std::lock_guard lock{ _mutex };
                    _then = std::move(a_then);
                }
                _until.store((Clock::now() + kWait).time_since_epoch().count());
                _armed = true;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && !a_event->opening && a_event->menuName == RE::TweenMenu::MENU_NAME && _armed.exchange(false)) {
                    // Too late: the player has gone on to something else.
                    std::function<void()> then;
                    {
                        std::lock_guard lock{ _mutex };
                        then = std::move(_then);
                    }
                    if (then && Clock::now().time_since_epoch().count() <= _until.load()) {
                        SKSE::GetTaskInterface()->AddTask(std::move(then));
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            static constexpr auto kWait = std::chrono::seconds(3);

            bool                    _listening = false;  // game thread
            std::atomic_bool        _armed{ false };
            std::atomic<Clock::rep> _until{ 0 };
            std::mutex              _mutex;  // guards _then, which the game thread sets and the input thread takes
            std::function<void()>   _then;
        };

        TweenClosed g_tweenClosed;
    }

    namespace
    {
        std::string_view NeedArt(Effects::Survival::Need a_need)
        {
            using Need = Effects::Survival::Need;
            switch (a_need) {
            case Need::kHunger: return "food-meat";
            case Need::kCold:
            case Need::kWater: return "frost";
            case Need::kFatigue: return "sleep";
            case Need::kThirst: return "drink";
            case Need::kStress:
            case Need::kFear: return "warning";
            case Need::kDisease: return "disease";
            case Need::kDirt:
            case Need::kAffliction:
            default: return "debuff";
            }
        }

        std::vector<StatusEffect> ReadStatusEffects(RE::Actor& a_actor, bool a_isPlayer)
        {
            constexpr std::size_t kMaxEffects = 12;
            std::vector<StatusEffect> out;
            std::vector<std::uint32_t> seen;
            if (a_isPlayer) {
                for (const auto& row : Effects::Survival::Read()) {
                    if (out.size() >= kMaxEffects) {
                        break;
                    }
                    if (row.id) {
                        seen.push_back(row.id);
                    }
                    out.push_back({ row.name, std::string{ NeedArt(row.need) }, true });
                }
            }
            if (auto* list = a_actor.AsMagicTarget()->GetActiveEffectList()) {
                std::vector<StatusEffect> buffs;
                for (const auto* effect : *list) {
                    const auto* base = effect ? effect->GetBaseObject() : nullptr;
                    if (!base || effect->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) ||
                        base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
                        continue;
                    }
                    const auto* spell = effect->spell;
                    const std::uint32_t key = spell ? spell->GetFormID() : base->GetFormID();
                    if (key && std::ranges::find(seen, key) != seen.end()) {
                        continue;
                    }
                    const char* name = spell ? spell->GetFullName() : nullptr;
                    if (!name || !*name) {
                        name = base->GetFullName();
                    }
                    if (!name || !*name) {
                        continue;
                    }
                    if (key) {
                        seen.push_back(key);
                    }
                    const bool harm = base->IsDetrimental();
                    StatusEffect row{ name, harm ? "debuff" : "buff", harm };
                    if (harm) {
                        if (out.size() < kMaxEffects) {
                            out.push_back(std::move(row));
                        }
                    } else if (buffs.size() < kMaxEffects) {
                        buffs.push_back(std::move(row));
                    }
                }
                for (auto& buff : buffs) {
                    if (out.size() >= kMaxEffects) {
                        break;
                    }
                    out.push_back(std::move(buff));
                }
            }
            return out;
        }

        // The sheet of the player (a_player is the player) or of a follower (a_player null): what both have is
        // read from a_actor, what only the player has from a_player.
        Sheet ReadSheet(RE::Actor& a_actor, RE::ActorValueOwner& a_values, RE::PlayerCharacter* a_player)
        {
            Sheet       sheet;
            sheet.follower = a_player == nullptr;
            const auto* base = a_actor.GetActorBase();
            const auto* race = a_actor.GetRace();
            sheet.name = Text(a_player ? a_actor.GetName() : a_actor.GetDisplayFullName());
            sheet.race = race ? Text(race->GetFullName()) : "";
            sheet.raceId = race ? Text(race->GetFormEditorID()) : "";
            sheet.female = base && base->GetSex() == RE::SEX::kFemale;
            sheet.level = a_actor.GetLevel();
            const auto* skills = a_player ? a_player->GetInfoRuntimeData().skills : nullptr;
            const auto* skillData = skills ? skills->data : nullptr;
            if (skillData) {
                sheet.xp = skillData->xp;
                sheet.xpNeeded = skillData->levelThreshold;
                const bool hasXp = sheet.xpNeeded > 0.0f && sheet.xp >= sheet.xpNeeded;
                sheet.sleepToLevelUp = Effects::SurvivalLevel::NeedsSleepToLevelUp(hasXp,
                    Effects::SurvivalLevel::SleepToLevelUpRequired(), Effects::SurvivalLevel::IsPlayerSleeping());
            }
            if (a_player) {
                sheet.perks = a_player->GetGameStatsData().perkCount;
                sheet.dragonSouls = static_cast<int>(Value(a_values, RE::ActorValue::kDragonSouls));
                sheet.trainingsUsed = static_cast<int>(a_player->GetInfoRuntimeData().skillTrainingsThisLevel);
                sheet.trainingsMax = GameInt("iTrainingNumAllowedPerLevel", 5);
            }
            sheet.beast = Beast(a_actor, a_values);

            // ---- Statistics ----

            struct VitalValues
            {
                const char*    id;
                RE::ActorValue value;
                RE::ActorValue rate;
                RE::ActorValue mult;
            };
            constexpr VitalValues kVitals[] = {
                { "health", RE::ActorValue::kHealth, RE::ActorValue::kHealRate, RE::ActorValue::kHealRateMult },
                { "magicka", RE::ActorValue::kMagicka, RE::ActorValue::kMagickaRate, RE::ActorValue::kMagickaRateMult },
                { "stamina", RE::ActorValue::kStamina, RE::ActorValue::kStaminaRate, RE::ActorValue::kStaminaRateMult },
            };
            for (const auto& vital : kVitals) {
                const float permanent = a_values.GetPermanentActorValue(vital.value);
                const float baseVal = a_values.GetBaseActorValue(vital.value);
                sheet.vitals.push_back({ vital.id, Value(a_values, vital.value),
                    permanent + a_actor.GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, vital.value), baseVal,
                    RegenPercent(Value(a_values, vital.rate), Value(a_values, vital.mult)) });
            }
            sheet.effects = ReadStatusEffects(a_actor, a_player != nullptr);

            sheet.carried = Value(a_values, RE::ActorValue::kInventoryWeight);
            sheet.capacity = Value(a_values, RE::ActorValue::kCarryWeight);
            sheet.speed = Value(a_values, RE::ActorValue::kSpeedMult);
            sheet.noise = Value(a_values, RE::ActorValue::kMovementNoiseMult) * 100.0;
            sheet.shoutRecovery = Value(a_values, RE::ActorValue::kShoutRecoveryMult) * 100.0;

            sheet.armor = Value(a_values, RE::ActorValue::kDamageResist);
            sheet.damageResist = ArmorDamageResist(sheet.armor, ArmorPieces(a_actor), GameFloat("fArmorScalingFactor", 0.12f),
                GameFloat("fArmorBaseFactor", 0.03f));
            sheet.damageResistCap = GameFloat("fMaxArmorRating", 80.0f);
            const double resistCap = GameFloat("fPlayerMaxResistance", 85.0f);
            for (const auto& resist : Resists()) {
                sheet.resists.push_back({ std::string{ resist.id }, Value(a_values, resist.value), resist.playerCap ? resistCap : 100.0 });
            }

            sheet.hands = ReadHands(a_actor, a_values);
            if (const auto* ammo = a_actor.GetCurrentAmmo()) {
                // The ammunition's own damage, as the mod's arrow_damage reads it.
                sheet.arrow = Arrow{ Text(ammo->GetName()), ammo->GetRuntimeData().data.damage };
            }
            sheet.critChance = Value(a_values, RE::ActorValue::kCriticalChance);

            for (const auto& rule : Skills()) {
                const auto value = static_cast<RE::ActorValue>(rule.value);
                Skill      skill;
                skill.id = rule.id;
                skill.group = rule.group;
                const auto* info = RE::ActorValueList::GetActorValueInfo(value);
                skill.name = info ? Text(info->GetFullName()) : "";
                if (skill.name.empty()) {
                    skill.name = rule.english;
                }
                skill.level = Value(a_values, value);
                skill.base = a_values.GetBaseActorValue(value);
                if (skillData) {
                    const auto& data = skillData->skills[rule.index];
                    skill.progress = Part(data.xp, data.levelThreshold);
                    skill.legendary = static_cast<int>(skillData->legendaryLevels[rule.index]);
                }
                skill.mod = Value(a_values, rule.modifier);
                sheet.skills.push_back(std::move(skill));
            }

            // ---- A follower's spells, the player's factions ----

            if (!a_player) {
                sheet.spells = ReadSpells(a_actor);
            } else {
                sheet.guilds = ReadGuilds(a_actor, sheet.female);
                for (const auto& rule : Thanes()) {
                    sheet.thanes.push_back({ std::string{ rule.id }, std::string{ rule.hold }, std::string{ rule.city }, ThaneEarned(rule, QuestStageDone) });
                }
                for (const auto& rule : Champions()) {
                    sheet.champions.push_back({ std::string{ rule.id }, std::string{ rule.name }, ChampionEarned(rule, QuestStageDone) });
                }
            }

            return sheet;
        }
    }

    Json ReadCharacter()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* values = player ? player->AsActorValueOwner() : nullptr;
        if (!values) {
            return nullptr;
        }
        auto sheet = ReadSheet(*player, *values, player);
        sheet.file = Portraits::PlayerPortrait().file;
        return ToJson(sheet);
    }

    Json ReadFollowers()
    {
        // The party's portraits, by form ID.
        std::unordered_map<std::uint32_t, std::string> pictures;
        for (auto& portrait : Portraits::PartyPortraits()) {
            pictures.emplace(portrait.form, std::move(portrait.file));
        }

        // Those following the player, by the loading screen's rule, among the actors the game runs in full.
        std::vector<Sheet> sheets;
        if (auto* lists = RE::ProcessLists::GetSingleton()) {
            for (const auto& handle : lists->highActorHandles) {
                const auto actor = handle.get();
                auto*      values = actor ? actor->AsActorValueOwner() : nullptr;
                if (!values || !Portraits::Look::JoinsParty(*actor)) {
                    continue;
                }
                auto sheet = ReadSheet(*actor, *values, nullptr);
                sheet.form = actor->GetFormID();
                if (const auto picture = pictures.find(sheet.form); picture != pictures.end()) {
                    sheet.file = picture->second;
                }
                sheets.push_back(std::move(sheet));
            }
        }
        std::ranges::stable_sort(sheets, std::less{}, &Sheet::name);

        Json followers = Json::array();
        for (const auto& sheet : sheets) {
            followers.push_back(ToJson(sheet));
        }
        return followers;
    }


    void OpenAfterTabMenu(std::function<void()> a_open)
    {
        auto* ui = RE::UI::GetSingleton();
        if (!ui || !ui->IsMenuOpen(RE::TweenMenu::MENU_NAME)) {
            a_open();
            return;
        }
        // What opens waits for the Tab menu to be gone, so the two never stand together.
        g_tweenClosed.Arm(std::move(a_open));
        RE::TweenMenu::CloseTweenMenu();
    }

    void OpenRaceMenu()
    {
        OpenAfterTabMenu([] { ShowRaceMenu(); });
    }
}
