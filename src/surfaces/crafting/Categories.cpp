#include "surfaces/crafting/Categories.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <memory>
#include <mutex>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace Lodestar::CraftingCategories
{
    namespace
    {
        std::string Lower(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (const unsigned char c : a_text) {
                out.push_back(static_cast<char>(std::tolower(c)));
            }
            return out;
        }

        bool ContainsCI(std::string_view a_haystack, std::string_view a_needle)
        {
            return Lower(a_haystack).find(Lower(a_needle)) != std::string::npos;
        }

        bool IsSpecialSection(std::string_view a_key)
        {
            const std::string low = Lower(a_key);
            return low == "$all" || low == "all" || low == "$misc" || low == "misc";
        }

        void AppendUnique(std::vector<std::string>& a_dest, const std::string& a_value)
        {
            if (a_value.empty()) {
                return;
            }
            if (std::ranges::find(a_dest, a_value) == a_dest.end()) {
                a_dest.push_back(a_value);
            }
        }

        int LoadRank(std::string_view a_filename)
        {
            const std::string low = Lower(a_filename);
            if (low == "skyrim.json") {
                return 0;
            }
            if (low == "update.json") {
                return 1;
            }
            if (low == "dawnguard.json") {
                return 2;
            }
            if (low == "hearthfires.json") {
                return 3;
            }
            if (low == "dragonborn.json") {
                return 4;
            }
            if (low == "unofficial skyrim special edition patch.json") {
                return 5;
            }
            if (low.starts_with("cc")) {
                return 6;
            }
            return 7;
        }

        // Converts fallback untranslated keys such as "$WEAPONS & ARMOR", "$FoodBread", "$WImperial"
        // into clean display labels when no translation file provides an entry.
        std::string PrettifyKey(std::string_view a_key)
        {
            if (!a_key.empty() && a_key.front() == '$') {
                a_key.remove_prefix(1);
            }
            // Trim leading/trailing whitespace.
            while (!a_key.empty() && std::isspace(static_cast<unsigned char>(a_key.front()))) {
                a_key.remove_prefix(1);
            }
            while (!a_key.empty() && std::isspace(static_cast<unsigned char>(a_key.back()))) {
                a_key.remove_suffix(1);
            }
            if (a_key.empty()) {
                return "Other";
            }

            // Detect ALL-CAPS strings like "WEAPONS & ARMOR" -> "Weapons & Armor".
            bool hasAlpha = false;
            bool allUpper = true;
            for (const unsigned char c : a_key) {
                if (std::isalpha(c)) {
                    hasAlpha = true;
                    if (std::islower(c)) {
                        allUpper = false;
                        break;
                    }
                }
            }
            if (hasAlpha && allUpper) {
                std::string out;
                out.reserve(a_key.size());
                bool wordStart = true;
                for (const unsigned char c : a_key) {
                    if (std::isalpha(c)) {
                        out.push_back(static_cast<char>(wordStart ? std::toupper(c) : std::tolower(c)));
                        wordStart = false;
                    } else {
                        out.push_back(static_cast<char>(c));
                        wordStart = (c == ' ' || c == '-' || c == '/' || c == '&');
                    }
                }
                return out;
            }

            // Strip single-letter Sentinel prefixes like "WImperial" / "ADaedric" when followed by an uppercase letter.
            if (a_key.size() >= 3 && (a_key[0] == 'W' || a_key[0] == 'A' || a_key[0] == 'C') &&
                std::isupper(static_cast<unsigned char>(a_key[1])) && std::islower(static_cast<unsigned char>(a_key[2]))) {
                a_key.remove_prefix(1);
            }

            // Insert spaces in CamelCase tokens without spaces (e.g. "FoodBread" -> "Food Bread", "AncientNord" -> "Ancient Nord").
            if (a_key.find(' ') == std::string_view::npos) {
                std::string out;
                out.reserve(a_key.size() + 4);
                for (std::size_t i = 0; i < a_key.size(); ++i) {
                    const unsigned char c = static_cast<unsigned char>(a_key[i]);
                    if (c == '_') {
                        out.push_back(' ');
                        continue;
                    }
                    if (i > 0 && std::isupper(c)) {
                        const unsigned char prev = static_cast<unsigned char>(a_key[i - 1]);
                        const bool          nextLower = i + 1 < a_key.size() && std::islower(static_cast<unsigned char>(a_key[i + 1]));
                        if (std::islower(prev) || (std::isupper(prev) && nextLower)) {
                            out.push_back(' ');
                        }
                    }
                    out.push_back(static_cast<char>(c));
                }
                return out;
            }
            return std::string{ a_key };
        }

        struct KeywordIndex
        {
            const Catalog*                                            catalog = nullptr;
            std::uint64_t                                             epoch = 0;
            std::size_t                                               sections = 0;
            std::size_t                                               categories = 0;
            std::size_t                                               totalKeywords = 0;
            std::unordered_map<std::string, std::vector<std::size_t>> kwToCat;
            std::unordered_map<std::string, std::vector<std::size_t>> kwToSec;
        };

        std::mutex                          g_indexMutex;
        std::atomic<std::uint64_t>          g_mergeEpoch{ 0 };
        std::shared_ptr<const KeywordIndex> g_cachedIndex;

        std::shared_ptr<const KeywordIndex> IndexFor(const Catalog& a_catalog)
        {
            std::size_t totalKeywords = 0;
            for (const auto& cat : a_catalog.categories) {
                totalKeywords += cat.keywords.size();
            }
            for (const auto& sec : a_catalog.sections) {
                totalKeywords += sec.keywords.size();
            }
            const std::uint64_t epoch = g_mergeEpoch.load(std::memory_order_acquire);
            {
                const std::scoped_lock lock{ g_indexMutex };
                if (g_cachedIndex && g_cachedIndex->catalog == &a_catalog && g_cachedIndex->epoch == epoch &&
                    g_cachedIndex->sections == a_catalog.sections.size() &&
                    g_cachedIndex->categories == a_catalog.categories.size() &&
                    g_cachedIndex->totalKeywords == totalKeywords) {
                    return g_cachedIndex;
                }
            }

            auto built = std::make_shared<KeywordIndex>();
            built->catalog = &a_catalog;
            built->epoch = epoch;
            built->sections = a_catalog.sections.size();
            built->categories = a_catalog.categories.size();
            built->totalKeywords = totalKeywords;
            for (std::size_t c = 0; c < a_catalog.categories.size(); ++c) {
                for (const std::string& kw : a_catalog.categories[c].keywords) {
                    built->kwToCat[Lower(kw)].push_back(c);
                }
            }
            for (std::size_t s = 0; s < a_catalog.sections.size(); ++s) {
                if (IsSpecialSection(a_catalog.sections[s].key)) {
                    continue;
                }
                for (const std::string& kw : a_catalog.sections[s].keywords) {
                    built->kwToSec[Lower(kw)].push_back(s);
                }
            }

            {
                const std::scoped_lock lock{ g_indexMutex };
                if (g_mergeEpoch.load(std::memory_order_acquire) == epoch) {
                    g_cachedIndex = built;
                }
            }
            return built;
        }
    }

    std::string SanitizeJson(std::string_view a_raw)
    {
        // Strip UTF-8 BOM.
        if (a_raw.size() >= 3 && static_cast<unsigned char>(a_raw[0]) == 0xEF && static_cast<unsigned char>(a_raw[1]) == 0xBB &&
            static_cast<unsigned char>(a_raw[2]) == 0xBF) {
            a_raw.remove_prefix(3);
        }

        // Pass 1: strip // and /* */ comments outside string literals, and track brace balance.
        std::string noComments;
        noComments.reserve(a_raw.size() + 4);
        bool inString = false;
        int  braceDepth = 0;
        for (std::size_t i = 0; i < a_raw.size();) {
            const char c = a_raw[i];
            if (inString) {
                noComments.push_back(c);
                if (c == '\\' && i + 1 < a_raw.size()) {
                    noComments.push_back(a_raw[i + 1]);
                    i += 2;
                    continue;
                }
                if (c == '"') {
                    inString = false;
                }
                ++i;
            } else {
                if (c == '"') {
                    inString = true;
                    noComments.push_back(c);
                    ++i;
                } else if (c == '/' && i + 1 < a_raw.size() && a_raw[i + 1] == '/') {
                    i += 2;
                    while (i < a_raw.size() && a_raw[i] != '\n') {
                        ++i;
                    }
                } else if (c == '/' && i + 1 < a_raw.size() && a_raw[i + 1] == '*') {
                    i += 2;
                    while (i + 1 < a_raw.size() && !(a_raw[i] == '*' && a_raw[i + 1] == '/')) {
                        ++i;
                    }
                    i = (std::min)(i + 2, a_raw.size());
                } else {
                    if (c == '{') {
                        ++braceDepth;
                    } else if (c == '}') {
                        --braceDepth;
                    }
                    noComments.push_back(c);
                    ++i;
                }
            }
        }

        // Auto-balance 1..2 missing closing braces at EOF (seen in real community COCKS JSONs).
        if (!inString && braceDepth > 0 && braceDepth <= 2) {
            noComments.append(static_cast<std::size_t>(braceDepth), '}');
        }

        // Pass 2: remove trailing commas before } or ] outside strings.
        std::string out;
        out.reserve(noComments.size());
        inString = false;
        for (std::size_t i = 0; i < noComments.size(); ++i) {
            const char c = noComments[i];
            if (inString) {
                out.push_back(c);
                if (c == '\\' && i + 1 < noComments.size()) {
                    out.push_back(noComments[++i]);
                    continue;
                }
                if (c == '"') {
                    inString = false;
                }
                continue;
            }
            if (c == '"') {
                inString = true;
                out.push_back(c);
                continue;
            }
            if (c == ',') {
                std::size_t next = i + 1;
                while (next < noComments.size() && std::isspace(static_cast<unsigned char>(noComments[next]))) {
                    ++next;
                }
                if (next < noComments.size() && (noComments[next] == '}' || noComments[next] == ']')) {
                    continue;
                }
            }
            out.push_back(c);
        }
        return out;
    }

    bool MergeJson(Catalog& a_catalog, std::string_view a_raw, std::string* a_error)
    {
        const std::string clean = SanitizeJson(a_raw);
        if (clean.find_first_not_of(" \t\r\n") == std::string::npos) {
            if (a_error) {
                *a_error = "empty file";
            }
            return false;
        }
        const auto doc = nlohmann::json::parse(clean, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            if (a_error) {
                *a_error = "invalid JSON object";
            }
            return false;
        }

        if (const auto sit = doc.find("sections"); sit != doc.end() && sit->is_object()) {
            for (const auto& [key, val] : sit->items()) {
                if (!val.is_object()) {
                    continue;
                }
                auto [it, inserted] = a_catalog.sectionIndex.emplace(key, a_catalog.sections.size());
                if (inserted) {
                    a_catalog.sections.push_back(SectionDef{ .key = key });
                }
                SectionDef& sec = a_catalog.sections[it->second];
                if (const auto pit = val.find("priority"); pit != val.end() && pit->is_number_integer()) {
                    sec.priority = pit->get<int>();
                    sec.hasPriority = true;
                }
                if (const auto iit = val.find("icon"); iit != val.end() && iit->is_object()) {
                    if (const auto lit = iit->find("label"); lit != iit->end() && lit->is_string()) {
                        sec.iconLabel = lit->get<std::string>();
                    }
                }
                if (const auto kit = val.find("keywords"); kit != val.end() && kit->is_array()) {
                    for (const auto& kw : *kit) {
                        if (kw.is_string()) {
                            AppendUnique(sec.keywords, kw.get<std::string>());
                        }
                    }
                }
            }
        }

        if (const auto cit = doc.find("categories"); cit != doc.end() && cit->is_object()) {
            for (const auto& [key, val] : cit->items()) {
                if (!val.is_object()) {
                    continue;
                }
                auto [it, inserted] = a_catalog.categoryIndex.emplace(key, a_catalog.categories.size());
                if (inserted) {
                    a_catalog.categories.push_back(CategoryDef{ .key = key });
                }
                CategoryDef& cat = a_catalog.categories[it->second];
                if (const auto secIt = val.find("section"); secIt != val.end() && secIt->is_string()) {
                    cat.section = secIt->get<std::string>();
                }
                if (const auto kit = val.find("keywords"); kit != val.end() && kit->is_array()) {
                    for (const auto& kw : *kit) {
                        if (kw.is_string()) {
                            AppendUnique(cat.keywords, kw.get<std::string>());
                        }
                    }
                }
            }
        }

        g_mergeEpoch.fetch_add(1, std::memory_order_release);
        return true;
    }

    void SortFilenames(std::vector<std::string>& a_filenames)
    {
        std::ranges::sort(a_filenames, [](const std::string& a_left, const std::string& a_right) {
            const int rl = LoadRank(a_left);
            const int rr = LoadRank(a_right);
            if (rl != rr) {
                return rl < rr;
            }
            return Lower(a_left) < Lower(a_right);
        });
    }

    std::string DisplayName(std::string_view a_key, const TranslatorFn& a_translate)
    {
        if (a_key.empty()) {
            return {};
        }
        if (a_translate && a_key.front() == '$') {
            std::string translated = a_translate(a_key);
            if (!translated.empty() && translated != a_key && translated.front() != '$') {
                return translated;
            }
        }
        return PrettifyKey(a_key);
    }

    std::string_view SectionArt(std::string_view a_iconLabel, std::string_view a_sectionKey)
    {
        const auto match = [&](std::string_view a_needle) {
            return (!a_iconLabel.empty() && ContainsCI(a_iconLabel, a_needle)) ||
                   (!a_sectionKey.empty() && ContainsCI(a_sectionKey, a_needle));
        };
        if (match("weapon")) {
            return "cat-weapons";
        }
        if (match("ring") || match("jewelry")) {
            return "ring";
        }
        if (match("clothing") || match("clothes")) {
            return "clothes";
        }
        if (match("armor")) {
            return "cat-apparel";
        }
        if (match("wine") || match("drink") || match("brew") || match("alcohol")) {
            return "drink";
        }
        if (match("food") || match("gourmet") || match("meat") || match("fish") || match("soup") || match("stew") ||
            match("bread") || match("cheese") || match("pie") || match("dessert") || match("vegetable")) {
            return "cat-food";
        }
        if (match("potion")) {
            return "cat-potions";
        }
        if (match("scroll")) {
            return "cat-scrolls";
        }
        if (match("staff") || match("staves")) {
            return "staff";
        }
        if (match("misc") || match("ingot")) {
            return "cat-misc";
        }
        return "cat-all";
    }

    Result Categorize(
        const Catalog&                               a_catalog,
        const std::vector<std::vector<std::string>>& a_recipeKeywords,
        const TranslatorFn&                          a_translate)
    {
        Result out;
        if (a_catalog.Empty() || a_recipeKeywords.empty()) {
            return out;
        }

        // Reuse cached lowercase keyword -> category/section lookup tables across calls on the same catalog.
        const auto  index = IndexFor(a_catalog);
        const auto& kwToCat = index->kwToCat;
        const auto& kwToSec = index->kwToSec;

        // Temporary bucket key -> assigned category info.
        struct Bucket
        {
            std::string key;
            std::string text;
            std::string textLower;
            std::string sectionKey;
            std::string sectionText;
            std::string sectionTextLower;
            std::string art;
            int         sectionPriority = 50;
            int         order = 0;
            bool        isMisc = false;
        };

        std::vector<Bucket>                          buckets;
        std::unordered_map<std::string, std::size_t> bucketIndex;

        auto ensureBucket = [&](const std::string& a_bucketKey, const std::string& a_labelKey, const std::string& a_secKey,
                                bool a_isMisc) -> std::size_t {
            if (const auto it = bucketIndex.find(a_bucketKey); it != bucketIndex.end()) {
                return it->second;
            }
            const std::string text = DisplayName(a_labelKey, a_translate);
            const std::string textLower = Lower(text);
            const std::string sectionText = a_isMisc || a_secKey.empty() ? std::string{} : DisplayName(a_secKey, a_translate);
            const std::string sectionTextLower = Lower(sectionText);
            // Deduplicate by resolved (section, label) so distinct keys that resolve to the same visible
            // category (e.g. Sentinel's $DarkB and $CDarkB under $ARMOR & CLOTHING) merge into one bucket
            // instead of emitting duplicate labels/keys to the UI.
            const std::string displayKey = "disp|" + sectionTextLower + "|" + textLower;
            if (const auto dit = bucketIndex.find(displayKey); dit != bucketIndex.end()) {
                bucketIndex.emplace(a_bucketKey, dit->second);
                return dit->second;
            }
            Bucket b;
            b.key = a_bucketKey;
            b.text = text;
            b.textLower = textLower;
            b.sectionKey = a_secKey;
            b.isMisc = a_isMisc;
            b.order = static_cast<int>(buckets.size());
            if (a_isMisc) {
                b.sectionPriority = 10000;
                b.art = "cat-misc";
            } else if (!a_secKey.empty()) {
                b.sectionText = sectionText;
                b.sectionTextLower = sectionTextLower;
                if (const auto sit = a_catalog.sectionIndex.find(a_secKey); sit != a_catalog.sectionIndex.end()) {
                    const SectionDef& sec = a_catalog.sections[sit->second];
                    b.sectionPriority = sec.priority;
                    b.art = std::string{ SectionArt(sec.iconLabel, sec.key) };
                } else {
                    b.art = std::string{ SectionArt({}, a_secKey) };
                }
            } else {
                b.sectionPriority = 900;
            }
            const std::size_t idx = buckets.size();
            bucketIndex.emplace(a_bucketKey, idx);
            bucketIndex.emplace(displayKey, idx);
            buckets.push_back(std::move(b));
            return idx;
        };

        std::vector<std::vector<std::size_t>> rawRecipeBuckets(a_recipeKeywords.size());
        std::string                           low;

        for (std::size_t r = 0; r < a_recipeKeywords.size(); ++r) {
            std::vector<std::size_t> matchedCats;
            std::vector<std::size_t> matchedSecs;
            for (const std::string& kw : a_recipeKeywords[r]) {
                low.clear();
                low.reserve(kw.size());
                for (const unsigned char c : kw) {
                    low.push_back(static_cast<char>(std::tolower(c)));
                }
                if (const auto it = kwToCat.find(low); it != kwToCat.end()) {
                    for (const std::size_t c : it->second) {
                        if (std::ranges::find(matchedCats, c) == matchedCats.end()) {
                            matchedCats.push_back(c);
                        }
                    }
                }
                if (const auto it = kwToSec.find(low); it != kwToSec.end()) {
                    for (const std::size_t s : it->second) {
                        if (std::ranges::find(matchedSecs, s) == matchedSecs.end()) {
                            matchedSecs.push_back(s);
                        }
                    }
                }
            }

            std::vector<std::size_t>& assigned = rawRecipeBuckets[r];
            if (!matchedCats.empty()) {
                // If multiple categories match, prefer categories whose section matches one of the item's sections
                // when any such category exists (so Sentinel's $WImperial doesn't bleed into $AImperial).
                std::vector<std::size_t> filtered;
                if (!matchedSecs.empty()) {
                    for (const std::size_t c : matchedCats) {
                        const std::string& secKey = a_catalog.categories[c].section;
                        if (secKey.empty()) {
                            filtered.push_back(c);
                            continue;
                        }
                        if (const auto sit = a_catalog.sectionIndex.find(secKey);
                            sit != a_catalog.sectionIndex.end() && std::ranges::find(matchedSecs, sit->second) != matchedSecs.end()) {
                            filtered.push_back(c);
                        }
                    }
                }
                const auto& useCats = filtered.empty() ? matchedCats : filtered;
                for (const std::size_t c : useCats) {
                    const CategoryDef& cat = a_catalog.categories[c];
                    const std::string  bkey = cat.section + "|" + cat.key;
                    const std::size_t  bidx = ensureBucket(bkey, cat.key, cat.section, false);
                    if (std::ranges::find(assigned, bidx) == assigned.end()) {
                        assigned.push_back(bidx);
                    }
                }
            } else if (!matchedSecs.empty()) {
                // Standalone section match (e.g. Gourmet's Meat/Fish/Soup sections, or an uncategorized item in a section).
                // Pick the highest-priority (lowest priority number) matching section.
                std::ranges::sort(matchedSecs, [&](std::size_t a_l, std::size_t a_r) {
                    const SectionDef& sl = a_catalog.sections[a_l];
                    const SectionDef& sr = a_catalog.sections[a_r];
                    return sl.priority != sr.priority ? sl.priority < sr.priority : a_l < a_r;
                });
                const SectionDef& sec = a_catalog.sections[matchedSecs.front()];
                const std::string bkey = "sec|" + sec.key;
                const std::size_t bidx = ensureBucket(bkey, sec.key, "", false);
                buckets[bidx].sectionPriority = sec.priority;
                buckets[bidx].art = std::string{ SectionArt(sec.iconLabel, sec.key) };
                assigned.push_back(bidx);
            } else {
                const std::size_t bidx = ensureBucket("misc|$MISC", "$MISC", "", true);
                assigned.push_back(bidx);
            }
        }

        // If fewer than 2 categories were populated (e.g. everything fell into Misc on an unconfigured bench),
        // return empty so Crafting.cpp falls back to vanilla categories.
        if (buckets.size() < 2) {
            return out;
        }

        // Sort buckets by (isMisc, sectionPriority, sectionText, text) and assign stable 0..N-1 IDs.
        std::vector<std::size_t> order(buckets.size());
        for (std::size_t i = 0; i < buckets.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, [&](std::size_t a_l, std::size_t a_r) {
            const Bucket& bl = buckets[a_l];
            const Bucket& br = buckets[a_r];
            if (bl.isMisc != br.isMisc) {
                return !bl.isMisc;
            }
            if (bl.sectionPriority != br.sectionPriority) {
                return bl.sectionPriority < br.sectionPriority;
            }
            if (bl.sectionTextLower != br.sectionTextLower) {
                return bl.sectionTextLower < br.sectionTextLower;
            }
            return bl.textLower < br.textLower;
        });

        std::vector<int> oldToNew(buckets.size(), 0);
        out.categories.reserve(buckets.size());
        for (std::size_t pos = 0; pos < order.size(); ++pos) {
            const Bucket& b = buckets[order[pos]];
            oldToNew[order[pos]] = static_cast<int>(pos);
            out.categories.push_back(AssignedCategory{
                .id = static_cast<int>(pos),
                .key = b.key,
                .text = b.text,
                .section = b.sectionText,
                .art = b.art,
                .sectionPriority = b.sectionPriority,
            });
        }

        out.recipeCats.resize(a_recipeKeywords.size());
        for (std::size_t r = 0; r < rawRecipeBuckets.size(); ++r) {
            auto& dest = out.recipeCats[r];
            dest.reserve(rawRecipeBuckets[r].size());
            for (const std::size_t oldIdx : rawRecipeBuckets[r]) {
                dest.push_back(oldToNew[oldIdx]);
            }
            std::ranges::sort(dest);
        }

        return out;
    }
}
