#include "surfaces/effects/Survival.h"

#undef GetObject

namespace Lodestar::Effects::Survival
{
    namespace
    {
        // The known spells and globals of the mods that are loaded, found once: the first read is in a game,
        // long after the data is loaded.
        struct Resolved
        {
            std::unordered_map<RE::FormID, const Known*>     spells;
            std::unordered_map<const Number*, RE::TESGlobal*> globals;  // the ladders' globals that are loaded
            RE::TESGlobal*                                   mode = nullptr;
            RE::TESGlobal*                                   toggle = nullptr;
            bool                                             smiLoaded = false;
        };

        bool     g_resolved = false;
        Resolved g_forms;
        Trend    g_cold;

        template <class T>
        T* Find(const Form& a_form)
        {
            auto* data = RE::TESDataHandler::GetSingleton();
            return data && !a_form.file.empty() && data->LookupModByName(a_form.file) ? data->LookupForm<T>(a_form.local, a_form.file) : nullptr;
        }

        void Resolve()
        {
            g_resolved = true;
            std::size_t found = 0;
            for (const Known& known : KnownSpells()) {
                if (auto* spell = Find<RE::SpellItem>(known.spell)) {
                    g_forms.spells.emplace(spell->GetFormID(), &known);
                    ++found;
                }
            }
            for (const Ladder& ladder : Ladders()) {
                for (const Number* number : { &ladder.value, &ladder.most }) {
                    if (auto* global = Find<RE::TESGlobal>(number->global)) {
                        g_forms.globals.emplace(number, global);
                    }
                }
                for (const Number& start : ladder.starts) {
                    if (auto* global = Find<RE::TESGlobal>(start.global)) {
                        g_forms.globals.emplace(&start, global);
                    }
                }
            }
            g_forms.mode = Find<RE::TESGlobal>(ModeSwitch());
            g_forms.toggle = Find<RE::TESGlobal>(ModeToggle());
            if (!g_forms.toggle && !REL::Module::IsVR()) {
                auto* dobj = RE::BGSDefaultObjectManager::GetSingleton();
                auto** toggle = dobj ? dobj->GetObject<RE::TESGlobal>(RE::DefaultObjectID::kSurvivalModeToggle) : nullptr;
                g_forms.toggle = toggle ? *toggle : nullptr;
            }
            auto* data = RE::TESDataHandler::GetSingleton();
            g_forms.smiLoaded = data && data->LookupModByName("SurvivalModeImproved.esp") != nullptr;
            SKSE::log::info("[effects] survival: {} of {} known spells loaded; Survival Mode switch {}, toggle {}, SMI {}", found,
                KnownSpells().size(), g_forms.mode ? "found" : "not loaded", g_forms.toggle ? "found" : "not loaded",
                g_forms.smiLoaded ? "loaded" : "not loaded");
        }

        // A ladder's number now: its global's value or its constant. nullopt for a global not loaded.
        std::optional<float> Value(const Number& a_number)
        {
            if (a_number.global.file.empty()) {
                return a_number.constant;
            }
            const auto at = g_forms.globals.find(&a_number);
            return at != g_forms.globals.end() ? std::optional<float>{ at->second->value } : std::nullopt;
        }

        const Ladder* LadderOf(Need a_need)
        {
            for (const Ladder& ladder : Ladders()) {
                if (ladder.need == a_need) {
                    return &ladder;
                }
            }
            return nullptr;
        }

        bool IsLadderNeed(Need a_need)
        {
            switch (a_need) {
            case Need::kHunger:
            case Need::kCold:
            case Need::kFatigue:
            case Need::kThirst:
            case Need::kDirt:
            case Need::kStress:
                return true;
            default:
                return false;
            }
        }

        // The need's bar: nullopt when any of its numbers is missing (cold and fatigue under CC alone).
        std::optional<float> PartOf(Need a_need)
        {
            const Ladder* ladder = LadderOf(a_need);
            if (!ladder) {
                return std::nullopt;
            }
            const auto value = Value(ladder->value);
            const auto most = Value(ladder->most);
            if (!value || !most) {
                return std::nullopt;
            }
            std::vector<float> starts;
            for (const Number& start : ladder->starts) {
                const auto at = Value(start);
                if (!at) {
                    return std::nullopt;
                }
                starts.push_back(*at);
            }
            return Part(*value, starts, *most);
        }
    }

    std::vector<Row> Read()
    {
        if (!g_resolved) {
            Resolve();
        }
        std::vector<Row> rows;
        auto*            player = RE::PlayerCharacter::GetSingleton();
        auto*            effects = player ? player->AsMagicTarget()->GetActiveEffectList() : nullptr;
        if (!effects) {
            return rows;
        }
        // Followed whether or not a cold row is drawn, so the way it moves is known when one is.
        if (const auto cold = Value(LadderOf(Need::kCold)->value)) {
            g_cold.See(*cold);
        }
        const bool on = CcSurvivalActive(g_forms.mode && g_forms.mode->value >= 1.0f,
            g_forms.toggle && g_forms.toggle->value >= 1.0f, g_forms.smiLoaded);
        for (const auto* effect : *effects) {
            const auto* base = effect ? effect->GetBaseObject() : nullptr;
            const auto* spell = effect ? effect->spell : nullptr;
            // A constant effect the game shows and calls harmful; a timed one is the timed list's.
            if (!base || !spell || effect->duration > 0.0f ||
                effect->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) ||
                base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI) || !base->IsDetrimental()) {
                continue;
            }
            Row        row;
            bool       isLadder = false;
            const auto at = g_forms.spells.find(spell->GetFormID());
            if (at != g_forms.spells.end()) {
                if (at->second->spell.file == ModeSwitch().file && !on) {
                    continue;
                }
                row.need = at->second->need;
                row.stage = at->second->stage;
                isLadder = at->second->ladder || IsLadderNeed(row.need);
                if (at->second->ladder) {
                    row.part = PartOf(row.need);
                }
            } else if (spell->GetSpellType() == RE::MagicSystem::SpellType::kDisease) {
                row.need = Need::kDisease;
            } else {
                continue;
            }
            row.id = spell->GetFormID();
            if (std::ranges::find(rows, row.id, &Row::id) != rows.end()) {
                continue;  // one row a spell, however many of its effects show
            }
            const char* name = spell->GetFullName();
            if (!name || !*name) {
                name = base->GetFullName();
            }
            if (!name || !*name) {
                continue;
            }
            row.name = name;
            row.warming = row.need == Need::kCold && g_cold.Falling();
            if (isLadder) {
                if (const auto existing = std::ranges::find(rows, row.need, &Row::need); existing != rows.end()) {
                    if (row.stage > existing->stage) {
                        *existing = std::move(row);
                    }
                    continue;
                }
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }

    void Reset()
    {
        g_cold = {};
    }
}
