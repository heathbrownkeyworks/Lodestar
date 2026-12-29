#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Native support for Constructible Object Custom Keyword System (COCKS) JSON configs
// in Data\SKSE\Plugins\CraftingCategories\*.json. Pure C++ with no game headers so
// Catch2 unit tests exercise the parser, merging, translation fallback, and matching directly.
namespace Lodestar::CraftingCategories
{
    struct SectionDef
    {
        std::string              key;
        int                      priority = 50;
        bool                     hasPriority = false;
        std::string              iconLabel;
        std::vector<std::string> keywords;
    };

    struct CategoryDef
    {
        std::string              key;
        std::string              section;
        std::vector<std::string> keywords;
    };

    struct Catalog
    {
        std::vector<SectionDef>                     sections;
        std::vector<CategoryDef>                    categories;
        std::unordered_map<std::string, std::size_t> sectionIndex;
        std::unordered_map<std::string, std::size_t> categoryIndex;

        [[nodiscard]] bool Empty() const { return sections.empty() && categories.empty(); }
    };

    struct AssignedCategory
    {
        int         id = 0;
        std::string key;
        std::string text;
        std::string section;
        std::string art;
        int         sectionPriority = 50;

        bool operator==(const AssignedCategory&) const = default;
    };

    struct Result
    {
        std::vector<AssignedCategory> categories;
        std::vector<std::vector<int>> recipeCats;  // parallel to input recipes
    };

    using TranslatorFn = std::function<std::string(std::string_view)>;

    // Strips UTF-8 BOM, // and /* */ comments outside strings, trailing commas before } or ],
    // and auto-balances up to 2 missing closing braces at EOF (common in community COCKS JSONs).
    [[nodiscard]] std::string SanitizeJson(std::string_view a_raw);

    // Parses one CraftingCategories JSON document and merges its sections and categories into a_catalog.
    // Returns false if the document is empty or unparseable (a_error receives a short reason).
    bool MergeJson(Catalog& a_catalog, std::string_view a_raw, std::string* a_error = nullptr);

    // Orders CraftingCategories JSON filenames deterministically:
    // Skyrim -> Update -> Dawnguard -> HearthFires -> Dragonborn -> USSEP -> cc* -> rest alphabetically.
    void SortFilenames(std::vector<std::string>& a_filenames);

    // Translates a COCKS "$KEY" label via a_translate, falling back cleanly by stripping "$" and formatting.
    [[nodiscard]] std::string DisplayName(std::string_view a_key, const TranslatorFn& a_translate = {});

    // Maps a COCKS icon.label (or section key) to one of Lodestar's painted Art.svelte icon names.
    [[nodiscard]] std::string_view SectionArt(std::string_view a_iconLabel, std::string_view a_sectionKey);

    // Categorizes a workbench's recipes using a_catalog and each recipe's list of keyword EditorIDs.
    // Returns an empty Result when fewer than 2 categories are populated (caller falls back to vanilla).
    [[nodiscard]] Result Categorize(
        const Catalog&                                a_catalog,
        const std::vector<std::vector<std::string>>&  a_recipeKeywords,
        const TranslatorFn&                           a_translate = {});
}
