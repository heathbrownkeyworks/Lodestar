#pragma once

// Quest words as the game shows them, shared by the loading screen and the quest tracker.
namespace Lodestar::Core
{
    // An objective's words with each <Alias=Name> put as the game puts it: the name of what fills the alias.
    // Nothing when a tag cannot be filled so (another kind of tag, an alias that is empty): a half-written
    // objective is worse than none.
    [[nodiscard]] inline std::optional<std::string> FilledObjective(const RE::TESQuest& a_quest, std::string_view a_text)
    {
        std::string out;
        while (!a_text.empty()) {
            const auto open = a_text.find('<');
            out += a_text.substr(0, open);
            if (open == std::string_view::npos) {
                break;
            }
            const auto close = a_text.find('>', open);
            if (close == std::string_view::npos) {
                return std::nullopt;
            }
            auto tag = a_text.substr(open + 1, close - open - 1);
            a_text.remove_prefix(close + 1);
            constexpr std::string_view kAlias = "Alias=";
            if (!tag.starts_with(kAlias)) {
                return std::nullopt;
            }
            tag.remove_prefix(kAlias.size());
            RE::NiPointer<RE::TESObjectREFR> ref;
            {
                // Scripts fill and clear aliases on their own threads, under this lock.
                RE::BSReadLockGuard aliases{ a_quest.aliasAccessLock };
                const RE::BGSBaseAlias* alias = nullptr;
                for (const auto* each : a_quest.aliases) {
                    if (each && each->aliasName.size() == tag.size() && _strnicmp(each->aliasName.c_str(), tag.data(), tag.size()) == 0) {
                        alias = each;
                        break;
                    }
                }
                if (const auto filled = alias ? a_quest.refAliasMap.find(alias->aliasID) : a_quest.refAliasMap.end();
                    filled != a_quest.refAliasMap.end()) {
                    ref = filled->second.get();
                }
            }
            const char* name = ref ? ref->GetDisplayFullName() : nullptr;
            if (!name || !*name) {
                return std::nullopt;
            }
            out += name;
        }
        return out;
    }
}
