#include "surfaces/crafting/Crafting.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>

#include "core/GfxJson.h"
#include "core/LoreBox.h"
#include "core/MenuShell.h"
#include "core/Preview3D.h"
#include "core/Takeover.h"
#include "surfaces/crafting/Categories.h"

namespace Lodestar::Crafting
{
    namespace
    {
        // What the kinds of crafting the page covers share: the list the game made for its movie, the card,
        // the movie itself. Alchemy alone adds which of its ingredients are chosen (Mixing).
        using Recipes = RE::CraftingSubMenus::CraftingSubMenu;

        // Marks a movie whose functions Lodestar stands in for already.
        constexpr const char* kPrepared = "LodestarCrafting";

        // Where the movie's own functions are kept while Lodestar's have their names.
        constexpr const char* kKeptList = "LodestarUpdateItemList";
        constexpr const char* kKeptIngredients = "LodestarUpdateIngredients";
        constexpr const char* kKeptDisplay = "LodestarUpdateItemDisplay";
        constexpr const char* kKeptSlider = "LodestarShowSlider";
        constexpr const char* kKeptSliderValue = "LodestarSetSliderValue";
        constexpr const char* kKeptName = "LodestarEditItemName";

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
            void       OnClosed() override;
        };

        bool             g_padHeld = false;
        std::atomic_bool g_running{ false };

        // Constructible Object Custom Keyword System (CraftingCategories.dll, Nexus 81409) patches
        // CraftingMenu's BSScaleformManager::LoadMovie call (AE ID 51361 + 0xA9) to swap vanilla
        // "CraftingMenu" for its SkyUI-dependent "ConstructibleObjectMenu.swf". Without SkyUI_SE.bsa (or a
        // loose skyui/config.txt), that SWF fails initialization and CraftingMenu immediately aborts before
        // Lodestar can take over. Since Lodestar reads Data\SKSE\Plugins\CraftingCategories\*.json natively
        // in C++, we hook the same call site when CraftingCategories.dll is loaded and keep loading vanilla
        // CraftingMenu.swf directly.
        using LoadMovieFn = bool (*)(RE::BSScaleformManager*, RE::IMenu*, RE::GPtr<RE::GFxMovieView>&, const char*,
            RE::GFxMovieView::ScaleModeType, float);
        REL::Relocation<LoadMovieFn> g_prevLoadMovie;
        bool                         g_cocksGuardInstalled = false;
        bool                         g_skyuiBsaPresent = false;

        bool LoadMovieThunk(RE::BSScaleformManager* a_mgr, RE::IMenu* a_menu, RE::GPtr<RE::GFxMovieView>& a_viewOut,
            const char* a_fileName, RE::GFxMovieView::ScaleModeType a_mode, float a_alpha)
        {
            if (a_mgr && (g_running.load() || !g_skyuiBsaPresent)) {
                return a_mgr->LoadMovie(a_menu, a_viewOut, a_fileName, a_mode, a_alpha);
            }
            return g_prevLoadMovie(a_mgr, a_menu, a_viewOut, a_fileName, a_mode, a_alpha);
        }

        void InstallCocksMovieGuard()
        {
            if (g_cocksGuardInstalled || !REL::Module::IsAE()) {
                return;
            }
            if (!REX::W32::GetModuleHandleW(L"CraftingCategories.dll")) {
                return;
            }
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            std::error_code ec;
            g_skyuiBsaPresent = std::filesystem::exists(std::filesystem::path(exe).parent_path() / L"Data" / L"SkyUI_SE.bsa", ec);

            const auto&          module = REL::Module::get();
            const auto           textSeg = module.segment(REL::Segment::textx);
            const std::uintptr_t textStart = textSeg.address();
            const std::uintptr_t textEnd = textStart + textSeg.size();
            const std::uintptr_t site = REL::ID(51361).address() + 0xA9;
            if (site < textStart || site >= textEnd || textEnd - site < 5 || *reinterpret_cast<const std::uint8_t*>(site) != 0xE8) {
                SKSE::log::warn("[crafting] CraftingCategories.dll is loaded, but CraftingMenu's LoadMovie call site is not at +{:X}: left untouched",
                    site - module.base());
                return;
            }
            g_prevLoadMovie = SKSE::GetTrampoline().write_call<5>(site, LoadMovieThunk);
            g_cocksGuardInstalled = true;
            SKSE::log::info("[crafting] CraftingCategories.dll detected: keeping vanilla CraftingMenu.swf (hook at +{:X}, native COCKS JSONs active)",
                site - module.base());
        }

        Core::Shadow    g_shadow{ RE::CraftingMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "crafting", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // The recipe the game is told is selected: its place in the game's list, or below 0 for none. Kept
        // while the page steps aside for the game's question, so it comes back where it was.
        std::atomic<int> g_selected{ -1 };

        // Where the game's own selection was left the last time the page's was told it, at a workbench that makes
        // things from recipes (ConstructibleObjectMenu::currentIndex), or below 0 for none: what a "yes" to the
        // game's question makes. And when the page's was last told it again because the game's had moved.
        std::atomic<std::int64_t>             g_gameAt{ -1 };
        std::chrono::steady_clock::time_point g_toldAgain;

        // The category the page is on at enchanting, as the game numbers them, or below 0 for none yet. Kept
        // like the selection.
        std::atomic<int> g_category{ -1 };

        // The list as the page last got it. The game lists again more often than its list changes (at a
        // grindstone, each time it is told what is selected): the page gets a list only when it differs, or
        // when it asked. Game thread only.
        Core::Json       g_sent;
        std::atomic_bool g_freshSent{ false };

        // The kind of crafting is the workbench's: the game picks one of its four from what the furniture the
        // player works at says it is: "create object" makes things from a list of recipes, the two "smithing"
        // ones improve a weapon or a piece of armor, "alchemy" mixes the ingredients the player chooses,
        // "enchanting" puts an enchantment on an item from a soul gem, or takes one off to learn it.
        using Bench = RE::TESFurniture::WorkBenchData::BenchType;

        Bench BenchOf(const RE::TESFurniture* a_furniture)
        {
            return a_furniture ? a_furniture->workBenchData.benchType.get() : Bench::kNone;
        }

        bool IsAlchemy(Bench a_bench)
        {
            return a_bench == Bench::kAlchemy || a_bench == Bench::kAlchemyExperiment;
        }

        bool IsEnchanting(Bench a_bench)
        {
            return a_bench == Bench::kEnchanting || a_bench == Bench::kEnchantingExperiment;
        }

        // Is this a kind of crafting the page covers?
        bool Covers(Bench a_bench)
        {
            return a_bench == Bench::kCreateObject || a_bench == Bench::kSmithingWeapon || a_bench == Bench::kSmithingArmor ||
                   IsAlchemy(a_bench) || IsEnchanting(a_bench);
        }

        // What the player is working at, for when the menu does not say yet.
        Bench PlayerBench()
        {
            auto*       player = RE::PlayerCharacter::GetSingleton();
            const auto  furniture = player ? player->GetOccupiedFurniture().get() : nullptr;
            const auto* base = furniture ? furniture->GetBaseObject() : nullptr;
            return BenchOf(base ? base->As<RE::TESFurniture>() : nullptr);
        }

        // The active workbench type: prefers the sub-menu's furniture, falling back to the player's
        // occupied furniture so Wants() and Open() always agree on modded/custom benches.
        Bench ActiveBench(const Recipes* a_recipes)
        {
            const auto bench = a_recipes && a_recipes->furniture ? BenchOf(a_recipes->furniture) : Bench::kNone;
            return bench != Bench::kNone ? bench : PlayerBench();
        }

        // Asked as the engine builds the menu: only the kind of crafting the page covers is hidden. The engine
        // reads the same furniture on this thread to build the menu.
        bool Wants(RE::IMenu& a_built)
        {
            g_selected = -1;
            g_category = -1;
            g_gameAt = -1;
            g_freshSent = true;
            auto*      kind = static_cast<RE::CraftingMenu&>(a_built).GetCraftingSubMenu();
            const auto menuBench = kind && kind->furniture ? BenchOf(kind->furniture) : Bench::kNone;
            const auto playerBench = PlayerBench();
            const auto bench = menuBench != Bench::kNone ? menuBench : playerBench;
            const bool covered = Covers(bench);
            const bool ready = g_shell.Ready();
            const bool hasMovie = a_built.uiMovie != nullptr;
            if (!covered || !ready || !hasMovie) {
                SKSE::log::warn("[crafting] built: workbench kind {} (menu={}, player={}), ready={}, movie={}: {}",
                    std::to_underlying(bench), std::to_underlying(menuBench), std::to_underlying(playerBench), ready, hasMovie,
                    (covered && ready) ? "taking over despite missing movie" : "leaving to game");
            } else {
                SKSE::log::info("[crafting] built: workbench kind {} (menu={}, player={}): taking over",
                    std::to_underlying(bench), std::to_underlying(menuBench), std::to_underlying(playerBench));
            }
            return covered && ready;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // The open menu's recipes, or null. Keep a_menu while they are used.
        Recipes* Open(RE::GPtr<RE::IMenu>& a_menu)
        {
            auto* ui = RE::UI::GetSingleton();
            a_menu = ui ? ui->GetMenu(g_shadow.Menu()) : nullptr;
            auto* kind = a_menu ? static_cast<RE::CraftingMenu&>(*a_menu).GetCraftingSubMenu() : nullptr;
            return kind && Covers(ActiveBench(kind)) ? kind : nullptr;
        }

        // Alchemy's own part of the open menu, or null at the other kinds. (The library has it one namespace
        // deeper than the rest.)
        using Alchemy = RE::CraftingSubMenus::CraftingSubMenus::AlchemyMenu;

        Alchemy* Mixing(Recipes& a_recipes)
        {
            return IsAlchemy(ActiveBench(&a_recipes)) ? static_cast<Alchemy*>(&a_recipes) : nullptr;
        }

        // The part of the open menu of a workbench that makes things from recipes, or null at the other kinds.
        using Constructible = RE::CraftingSubMenus::ConstructibleObjectMenu;

        Constructible* Making(Recipes& a_recipes)
        {
            return ActiveBench(&a_recipes) == Bench::kCreateObject ? static_cast<Constructible*>(&a_recipes) : nullptr;
        }

        // Enchanting's own part of the open menu, or null at the other kinds.
        using Enchanting = RE::CraftingSubMenus::EnchantConstructMenu;

        Enchanting* Enchants(Recipes& a_recipes)
        {
            return IsEnchanting(ActiveBench(&a_recipes)) ? static_cast<Enchanting*>(&a_recipes) : nullptr;
        }

        // Enchanting's categories, each with its place among the game's (which counts a divider), a name and
        // the filter flags of the entries that belong in it. The game keeps the flags; the usual ones stand
        // in where it has none.
        Core::Json Categories(Enchanting& a_enchants)
        {
            static constexpr struct
            {
                Enchanting::FilterType type;
                const char*            name;
                std::uint32_t          usual;
            } kCategories[]{
                { Enchanting::FilterType::kDisenchant, "Disenchant", 0x0A },
                { Enchanting::FilterType::kItem, "Item", 0x05 },
                { Enchanting::FilterType::kEnchantment, "Enchantment", 0x30 },
                { Enchanting::FilterType::kSoulGem, "Soul Gem", 0x40 },
            };
            Core::Json categories = Core::Json::array();
            for (const auto& category : kCategories) {
                const auto flag = a_enchants.filters[category.type].underlying();
                categories.push_back({ { "index", static_cast<int>(category.type) }, { "text", category.name }, { "flag", flag ? flag : category.usual } });
            }
            return categories;
        }

        // What the game calls its materials at a forge (ConstructibleObjectMenu::FilterFlags), by its number for
        // each: the names stand in where the movie's own are untranslated. 17 to 25 are the game's spare ones.
        const char* MaterialName(std::uint32_t a_material)
        {
            static constexpr const char* kNames[]{ "Wood", "Hide", "Draugr", "Iron", "Studded", "Imperial", "Steel", "Leather",
                "Dwarven", "Elven", "Falmer", "Orcish", "Ebony", "Glass", "Dragon", "Daedric", "Jewelry", "Misc", "Other", "Other",
                "Other", "Other", "Other", "Other", "Other", "Other", "Bonemold", "Chitin", "Nordic", "Stalhrim" };
            return a_material < std::size(kNames) ? kNames[a_material] : "Other";
        }

        // A forge's materials, each once: as the game gave them to its movie (SetCategoriesList fills the
        // movie's category list, CategoryList._CategoriesList, with a name and the flag its entries'
        // "filterFlag" shares a bit with), the game's "all" and its dividers left out, the page having its
        // own "All". Its number is the flag's bit. Empty when the movie has no such list.
        Core::Json MaterialsOfMovie(Recipes& a_recipes)
        {
            Core::Json   materials = Core::Json::array();
            RE::GFxValue lists, categories, entries;
            if (!a_recipes.craftingMenu.IsObject() || !a_recipes.craftingMenu.GetMember("CategoryList", &lists) || !lists.IsObject() ||
                !((lists.GetMember("_CategoriesList", &categories) && categories.IsObject()) ||
                    (lists.GetMember("CategoriesList", &categories) && categories.IsObject())) ||
                !categories.GetMember("entryList", &entries) || !entries.IsArray()) {
                return materials;
            }
            const auto              count = entries.GetArraySize();
            std::set<std::uint32_t> seenBits;
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue entry, text, flag;
                if (!entries.GetElement(i, &entry) || !entry.IsObject() || !entry.GetMember("flag", &flag) || !flag.IsNumber()) {
                    continue;
                }
                const double rawFlag = flag.GetNumber();
                if (!std::isfinite(rawFlag) || rawFlag < 0.0 || rawFlag > static_cast<double>((std::numeric_limits<std::uint32_t>::max)())) {
                    continue;
                }
                const auto bits = static_cast<std::uint32_t>(rawFlag);
                if (std::popcount(bits) != 1 || !seenBits.insert(bits).second) {
                    continue;
                }
                const auto  material = static_cast<std::uint32_t>(std::countr_zero(bits));
                std::string name = entry.GetMember("text", &text) && text.IsString() ? text.GetString() : "";
                if (name.empty() || name.starts_with('$')) {
                    name = MaterialName(material);
                }
                materials.push_back({ { "index", material }, { "text", std::move(name) }, { "flag", bits } });
            }
            return materials;
        }

        // The materials from the game's own list of recipes: scan the whole array first to determine uniformly
        // whether ItemEntry::filterFlag holds bitmasks (the standard Skyrim layout) or raw 0..31 material indices.
        // Sets each row's "flag" where the movie's entry has no "filterFlag". The page's column is the movie's
        // materials where it has them, these where it has none.
        Core::Json MaterialsOfRecipes(Constructible& a_making, Core::Json& a_rows)
        {
            Core::Json              materials = Core::Json::array();
            std::set<std::uint32_t> seen;
            if (a_making.recipes.size() != a_rows.size()) {
                return materials;
            }
            bool bitmaskMode = false;
            bool indexModeConfirmed = false;
            bool anyMovieFlag = false;
            for (std::uint32_t i = 0; i < a_making.recipes.size(); ++i) {
                const auto raw = a_making.recipes[i].filterFlag;
                if (raw >= 32u) {
                    bitmaskMode = true;
                    break;
                }
                if (a_rows[i].contains("filterFlag") && a_rows[i]["filterFlag"].is_number()) {
                    anyMovieFlag = true;
                    const double movieVal = a_rows[i]["filterFlag"].get<double>();
                    if (std::isfinite(movieVal) && movieVal >= 0.0 &&
                        movieVal <= static_cast<double>((std::numeric_limits<std::uint32_t>::max)())) {
                        const auto movieFlag = static_cast<std::uint32_t>(movieVal);
                        if (movieFlag == raw && raw > 0u) {
                            bitmaskMode = true;
                            break;
                        }
                        if (movieFlag == (1u << raw) && movieFlag != raw) {
                            indexModeConfirmed = true;
                        }
                    }
                }
            }
            const bool useIndexShift = !bitmaskMode && (indexModeConfirmed || !anyMovieFlag);
            for (std::uint32_t i = 0; i < a_making.recipes.size(); ++i) {
                const auto raw = a_making.recipes[i].filterFlag;
                const auto bits = (useIndexShift && raw < 32u) ? (1u << raw) : raw;
                if (!a_rows[i].contains("filterFlag")) {
                    a_rows[i]["flag"] = bits;
                }
                if (std::popcount(bits) == 1) {
                    seen.insert(bits);
                }
            }
            // One bit each: in the order of the bits, which is the order of the materials' numbers.
            for (const auto bits : seen) {
                const auto material = static_cast<std::uint32_t>(std::countr_zero(bits));
                materials.push_back({ { "index", material }, { "text", MaterialName(material) }, { "flag", bits } });
            }
            return materials;
        }

        // Native loader for Constructible Object Custom Keyword System (COCKS) JSON files under
        // Data\SKSE\Plugins\CraftingCategories\*.json. Loaded once on first crafting menu open.
        const CraftingCategories::Catalog& CustomCatalog()
        {
            static CraftingCategories::Catalog catalog;
            static std::once_flag              once;
            std::call_once(once, [] {
                wchar_t exe[1024]{};
                REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
                const auto      dir = std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins" / L"CraftingCategories";
                std::error_code ec;
                if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
                    return;
                }
                std::vector<std::string> names;
                for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
                    if (!entry.is_regular_file(ec)) {
                        continue;
                    }
                    auto ext = entry.path().extension().string();
                    for (char& c : ext) {
                        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    }
                    if (ext == ".json") {
                        names.push_back(entry.path().filename().string());
                    }
                }
                CraftingCategories::SortFilenames(names);
                std::size_t loaded = 0;
                for (const std::string& name : names) {
                    std::ifstream file(dir / name, std::ios::binary);
                    if (!file) {
                        continue;
                    }
                    const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
                    std::string       err;
                    if (CraftingCategories::MergeJson(catalog, text, &err)) {
                        ++loaded;
                    } else if (err != "empty file") {
                        SKSE::log::warn("[crafting] skipped CraftingCategories/{}: {}", name, err);
                    }
                }
                if (loaded > 0) {
                    if (!REX::W32::GetModuleHandleW(L"CraftingCategories.dll")) {
                        SKSE::Translation::ParseTranslation("CraftingCategories");
                    }
                    SKSE::log::info("[crafting] loaded {} CraftingCategories JSON file(s) ({} sections, {} categories)",
                        loaded, catalog.sections.size(), catalog.categories.size());
                }
            });
            return catalog;
        }

        // Classifies constructible recipes against loaded CraftingCategories JSONs using each created
        // item's BGSKeywordForm EditorIDs. Returns an empty array when fewer than 2 categories apply
        // (caller falls back to vanilla material flags).
        Core::Json CustomCategoriesOfRecipes(Constructible& a_making, Core::Json& a_rows)
        {
            const auto& catalog = CustomCatalog();
            if (catalog.Empty() || a_making.recipes.size() != a_rows.size() || a_rows.empty()) {
                return Core::Json::array();
            }
            std::vector<std::vector<std::string>> recipeKeywords(a_making.recipes.size());
            for (std::uint32_t i = 0; i < a_making.recipes.size(); ++i) {
                const auto* co = a_making.recipes[i].constructibleObject;
                const auto* created = co ? co->createdItem : nullptr;
                const auto* kwForm = created ? created->As<RE::BGSKeywordForm>() : nullptr;
                if (!kwForm || !kwForm->keywords) {
                    continue;
                }
                auto& list = recipeKeywords[i];
                list.reserve(kwForm->numKeywords);
                for (std::uint32_t k = 0; k < kwForm->numKeywords; ++k) {
                    if (const auto* kw = kwForm->keywords[k]) {
                        if (const char* edid = kw->GetFormEditorID(); edid && *edid) {
                            list.emplace_back(edid);
                        }
                    }
                }
            }

            const auto translate = [](std::string_view a_key) -> std::string {
                std::string result;
                if (SKSE::Translation::Translate(std::string{ a_key }, result) && !result.empty()) {
                    return result;
                }
                return {};
            };

            const auto result = CraftingCategories::Categorize(catalog, recipeKeywords, translate);
            if (result.categories.size() < 2) {
                return Core::Json::array();
            }
            for (std::size_t i = 0; i < a_rows.size() && i < result.recipeCats.size(); ++i) {
                a_rows[i]["cats"] = result.recipeCats[i];
            }
            Core::Json categories = Core::Json::array();
            for (const auto& cat : result.categories) {
                Core::Json entry{ { "id", cat.id }, { "text", cat.text } };
                if (!cat.section.empty()) {
                    entry["section"] = cat.section;
                }
                if (!cat.art.empty()) {
                    entry["art"] = cat.art;
                }
                categories.push_back(std::move(entry));
            }
            return categories;
        }

        // The names of an ingredient's effects the player has found.
        Core::Json KnownEffects(const RE::InventoryEntryData* a_entry)
        {
            Core::Json  known = Core::Json::array();
            const auto* ingredient = a_entry && a_entry->object ? a_entry->object->As<RE::IngredientItem>() : nullptr;
            if (!ingredient) {
                return known;
            }
            const auto flags = ingredient->gamedata.knownEffectFlags;
            for (std::uint32_t i = 0; i < ingredient->effects.size() && i < 16; ++i) {
                const auto* effect = ingredient->effects[i];
                const char* name = effect && effect->baseEffect ? effect->baseEffect->GetFullName() : nullptr;
                if ((flags & (1u << i)) != 0 && name && *name) {
                    known.push_back(name);
                }
            }
            return known;
        }

        // The skill the workbench trains, as the game's furniture says: its name, the player's level in it
        // and how far toward the next (0 to 1). Null where it trains none.
        Core::Json SkillOf(const RE::TESFurniture* a_furniture, RE::PlayerCharacter& a_player)
        {
            if (!a_furniture) {
                return nullptr;
            }
            const auto skill = a_furniture->workBenchData.usesSkill.get();
            if (skill < RE::ActorValue::kOneHanded || skill > RE::ActorValue::kEnchanting) {
                return nullptr;
            }
            const auto* info = RE::ActorValueList::GetActorValueInfo(skill);
            const char* name = info ? info->GetFullName() : nullptr;
            if (!name || !*name) {
                return nullptr;
            }
            float       progress = 0.0f;
            const auto* skills = a_player.GetInfoRuntimeData().skills;
            if (const auto* data = skills ? skills->data : nullptr) {
                const auto& trained = data->skills[std::to_underlying(skill) - std::to_underlying(RE::ActorValue::kOneHanded)];
                progress = trained.levelThreshold > 0.0f ? std::clamp(trained.xp / trained.levelThreshold, 0.0f, 1.0f) : 0.0f;
            }
            return { { "name", name }, { "level", a_player.AsActorValueOwner()->GetBaseActorValue(skill) }, { "progress", progress } };
        }

        // Has the game told its movie that what is chosen can be crafted? It sets "bCanCraft" there, which
        // the installed movie keeps as "_bCanCraft".
        bool CanCraft(Recipes& a_recipes)
        {
            RE::GFxValue can;
            return ((a_recipes.craftingMenu.GetMember("_bCanCraft", &can) && can.IsBool()) ||
                       (a_recipes.craftingMenu.GetMember("bCanCraft", &can) && can.IsBool())) &&
                   can.GetBool();
        }

        // The game's list, as it made it for its movie: every plain field of each entry (text, enabled and
        // what else the game and SKSE put there), with its place in the list as "index". At alchemy and
        // enchanting, where the player chooses from the list, also whether the entry is chosen as "picked",
        // and at enchanting the filter flags that say which categories it belongs in as "flag". With it the
        // name of what the player is working at, what the game calls its buttons, the "kind" of crafting
        // ("recipes", "alchemy" or "enchanting"), enchanting's "categories", whether the game says it can
        // "craft" what is chosen, and what its other button does then as "aux" (alchemy lets go of what is
        // chosen, enchanting names the item). The movie shows either button only when the game both says it
        // can craft and has a name for the button. Sent when it differs from the last, or when a_asked.
        void SendRows(bool a_asked)
        {
            RE::GPtr<RE::IMenu> menu;
            auto*               recipes = Open(menu);
            if (!recipes) {
                return;
            }
            auto*       mixing = Mixing(*recipes);
            auto*       enchants = Enchants(*recipes);
            auto*       making = Making(*recipes);
            const bool  listed = recipes->entryList.IsArray();
            const auto  count = listed ? recipes->entryList.GetArraySize() : 0;
            const auto  kept = mixing ? mixing->ingredientEntries.size() : enchants ? enchants->listEntries.size() : count;
            const bool  marked = (mixing || enchants) && kept == count;
            const char* name = recipes->furniture ? recipes->furniture->GetName() : nullptr;
            Core::Json  rows = Core::Json::array();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue entry;
                if (recipes->entryList.GetElement(i, &entry) && entry.IsObject()) {
                    Core::Json row = Core::Plain(entry);
                    row["index"] = i;
                    if (marked && mixing) {
                        row["picked"] = mixing->ingredientEntries[i].isSelected != 0;
                        row["effects"] = KnownEffects(mixing->ingredientEntries[i].ingredient);
                    } else if (marked && enchants->listEntries[i]) {
                        row["picked"] = enchants->listEntries[i]->selected;
                        row["flag"] = enchants->listEntries[i]->filterFlag.underlying();
                        if (!row.contains("enabled") || !row["enabled"].is_boolean()) {
                            row["enabled"] = enchants->listEntries[i]->enabled;
                        }
                    } else if (making && i < making->recipes.size()) {
                        if (const auto* co = making->recipes[i].constructibleObject; co && co->createdItem) {
                            if (const auto* book = co->createdItem->As<RE::TESObjectBOOK>(); book && book->IsRead()) {
                                row["read"] = true;
                            }
                        }
                    }
                    rows.push_back(std::move(row));
                }
            }
            Core::Json buttons = Core::Json::array();
            if (recipes->buttonText.IsArray()) {
                const auto named = recipes->buttonText.GetArraySize();
                for (std::uint32_t i = 0; i < named; ++i) {
                    RE::GFxValue text;
                    buttons.push_back(recipes->buttonText.GetElement(i, &text) && text.IsString() ? text.GetString() : "");
                }
            }
            const bool can = CanCraft(*recipes);
            const auto has = [&](std::size_t a_button) {
                return can && a_button < buttons.size() && !buttons[a_button].get_ref<const std::string&>().empty();
            };
            Core::Json update{ { "title", name ? name : "" }, { "kind", mixing ? "alchemy" : enchants ? "enchanting" : "recipes" },
                { "craft", has(3) } };
            if (has(2)) {
                update["aux"] = buttons[2];
            }
            update["buttons"] = std::move(buttons);
            if (enchants) {
                update["categories"] = Categories(*enchants);
            } else if (making) {
                auto custom = CustomCategoriesOfRecipes(*making, rows);
                if (!custom.empty()) {
                    update["categories"] = std::move(custom);
                } else {
                    auto filed = MaterialsOfRecipes(*making, rows);
                    auto given = MaterialsOfMovie(*recipes);
                    if (a_asked && spdlog::should_log(spdlog::level::debug)) {
                        const auto text = [](const Core::Json& a_json) { return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace); };
                        SKSE::log::debug("[crafting] materials: the movie has {}, the recipes {} ({} recipes, the first filed as {})", text(given),
                            text(filed), making->recipes.size(), making->recipes.empty() ? -1 : static_cast<std::int64_t>(making->recipes[0].filterFlag));
                    }
                    auto& materials = given.empty() ? filed : given;
                    if (!materials.empty()) {
                        update["categories"] = std::move(materials);
                    }
                }
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto skill = SkillOf(recipes->furniture, *player); !skill.is_null()) {
                    update["skill"] = std::move(skill);
                }
                auto* values = player->AsActorValueOwner();
                update["carry"] = { { "weight", values->GetActorValue(RE::ActorValue::kInventoryWeight) },
                    { "max", values->GetActorValue(RE::ActorValue::kCarryWeight) } };
                update["gold"] = player->GetGoldAmount();
            }
            update["items"] = std::move(rows);
            if (g_freshSent.exchange(false)) {
                g_sent.clear();
            }
            if (!a_asked && update == g_sent) {
                return;
            }
            if (a_asked) {
                const auto catCount = update.contains("categories") && update["categories"].is_array() ? update["categories"].size() : 0;
                SKSE::log::info("[crafting] opened \"{}\" (kind={}, {} items, {} categories)",
                    name ? name : "", update["kind"].get_ref<const std::string&>(), count, catCount);
            }
            if (spdlog::should_log(spdlog::level::debug)) {
                const auto& items = update["items"];
                const auto  first = items.empty() ? std::string{ "none" } : items.front().dump(-1, ' ', false, Core::Json::error_handler_t::replace);
                Core::Json  meta = update;
                meta.erase("items");
                SKSE::log::debug("[crafting] {} listed{} (the game {}, and keeps {} of its own): {}; the first: {}", count,
                    a_asked ? "" : " anew", listed ? "has a list for its movie" : "has no list for its movie yet", kept,
                    meta.dump(-1, ' ', false, Core::Json::error_handler_t::replace), first);
            }
            g_sent = std::move(update);
            g_shell.Update(g_sent);
        }

        void Select(Recipes& a_recipes, int a_index);

        // The game told what its selection needs, and at a workbench that makes things from recipes its selection
        // may not be the page's any more: something moved it while the page was not looking (seen 2026-11-25:
        // with the question to make an item up, the game listed anew and moved to a recipe the player could not
        // make, so the "yes" made nothing). The page's is told again, so a "yes" makes what the page shows.
        // Not more than once in half a second, should the game take a while to move where it is told. Game
        // thread.
        void KeepSelection()
        {
            RE::GPtr<RE::IMenu> menu;
            auto*               recipes = Open(menu);
            auto*               making = recipes ? Making(*recipes) : nullptr;
            const auto          left = g_gameAt.load();
            if (!making || left < 0 || g_selected < 0 || making->currentIndex == left) {
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            if (now - g_toldAgain < std::chrono::milliseconds(500)) {
                SKSE::log::warn("[crafting] the game's selection is {} and not {} again: left so until it settles", making->currentIndex, left);
                return;
            }
            g_toldAgain = now;
            SKSE::log::info("[crafting] the game's selection moved to {} from {}, the page's {}: the page's told again", making->currentIndex,
                left, g_selected.load());
            Select(*recipes, g_selected);
        }

        // Stands in for the movie's UpdateItemList, which the game calls when its list has changed: something
        // was made, an ingredient was chosen. The movie's own runs first.
        class ListHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kKeptList, a_params.retVal, a_params.args, a_params.argCount);
                }
                if (!g_running.load() || !g_shadow.Hidden()) {
                    return;
                }
                SKSE::GetTaskInterface()->AddTask([] {
                    if (!g_running.load() || !g_shadow.Hidden()) {
                        return;
                    }
                    SendRows(false);
                });
            }
        };

        // Stands in for the movie's UpdateItemDisplay, which the game calls when what it shows of the
        // selection has changed. The movie's own would tell the game its own selection, which is not the
        // page's: the game is told the page's again instead, and the page gets the card anew.
        class DisplayHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!g_running.load() || !g_shadow.Hidden()) {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptDisplay, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    return;
                }
                SKSE::GetTaskInterface()->AddTask([] {
                    if (!g_running.load() || !g_shadow.Hidden()) {
                        return;
                    }
                    RE::GPtr<RE::IMenu> menu;
                    if (auto* recipes = Open(menu)) {
                        Select(*recipes, g_selected);
                    }
                });
            }
        };

        // Stands in for the movie's UpdateIngredients(title, ingredients, showPlayerCount), which the game
        // calls with what the selected recipe needs: each ingredient's Name, RequiredCount and PlayerCount.
        // The page gets them; the movie's own runs too.
        class IngredientsHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!g_running.load() || !g_shadow.Hidden()) {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptIngredients, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    return;
                }
                Core::Json needs = Core::Json::array();
                if (a_params.argCount > 1 && a_params.args[1].IsArray()) {
                    const auto count = a_params.args[1].GetArraySize();
                    for (std::uint32_t i = 0; i < count; ++i) {
                        RE::GFxValue one;
                        if (a_params.args[1].GetElement(i, &one)) {
                            needs.push_back(Core::Plain(one));
                        }
                    }
                }
                Core::Json update{ { "needs", std::move(needs) }, { "of", g_selected.load() } };
                if (a_params.argCount > 0 && a_params.args[0].IsString()) {
                    update["needsTitle"] = a_params.args[0].GetString();
                }
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kKeptIngredients, a_params.retVal, a_params.args, a_params.argCount);
                }
                SKSE::GetTaskInterface()->AddTask([update = std::move(update)] {
                    if (!g_running.load() || !g_shadow.Hidden()) {
                        return;
                    }
                    if (spdlog::should_log(spdlog::level::debug)) {
                        SKSE::log::debug("[crafting] needs: {}", update.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
                    }
                    g_shell.Update(update);
                    KeepSelection();
                });
            }
        };

        // Stands in for the movie's ShowSlider(max, min, current, snap interval), with which the game asks how
        // strong the chosen enchantment is to be. The page asks instead, and answers with "slider".
        class SliderHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!g_running.load() || !g_shadow.Hidden()) {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptSlider, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    return;
                }
                const auto number = [&](std::uint32_t a_at) {
                    return a_at < a_params.argCount && a_params.args[a_at].IsNumber() ? a_params.args[a_at].GetNumber() : 0.0;
                };
                Core::Json slider{ { "max", number(0) }, { "min", number(1) }, { "value", number(2) }, { "step", number(3) } };
                SKSE::GetTaskInterface()->AddTask([slider = std::move(slider)] {
                    if (!g_running.load() || !g_shadow.Hidden()) {
                        return;
                    }
                    if (spdlog::should_log(spdlog::level::debug)) {
                        SKSE::log::debug("[crafting] the game asks how strong: {}", slider.dump());
                    }
                    g_shell.Update({ { "slider", slider } });
                });
            }
        };

        // Stands in for the movie's SetSliderValue(value): the game moved the slider itself.
        class SliderValueHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!g_running.load() || !g_shadow.Hidden()) {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptSliderValue, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    return;
                }
                if (a_params.argCount > 0 && a_params.args[0].IsNumber()) {
                    SKSE::GetTaskInterface()->AddTask([value = a_params.args[0].GetNumber()] {
                        if (!g_running.load() || !g_shadow.Hidden()) {
                            return;
                        }
                        SKSE::log::debug("[crafting] the game set the strength to {}", value);
                        g_shell.Update({ { "sliderValue", value } });
                    });
                }
            }
        };

        // Stands in for the movie's EditItemName(initial text, most characters), with which the game asks for
        // the enchanted item's name. The page asks instead, and answers with "rename".
        class NameHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!g_running.load() || !g_shadow.Hidden()) {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptName, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    return;
                }
                Core::Json name{ { "text", a_params.argCount > 0 && a_params.args[0].IsString() ? a_params.args[0].GetString() : "" },
                    { "max", a_params.argCount > 1 && a_params.args[1].IsNumber() ? a_params.args[1].GetNumber() : 0.0 } };
                SKSE::GetTaskInterface()->AddTask([name = std::move(name)] {
                    if (!g_running.load() || !g_shadow.Hidden()) {
                        return;
                    }
                    if (spdlog::should_log(spdlog::level::debug)) {
                        SKSE::log::debug("[crafting] the game asks for a name: {}", name.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
                    }
                    g_shell.Update({ { "name", name } });
                });
            }
        };

        RE::GPtr<RE::GFxFunctionHandler> g_nameHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_listHandler;  // made at the first open
        RE::GPtr<RE::GFxFunctionHandler> g_sliderHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_sliderValueHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_ingredientsHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_displayHandler;

        // Puts Lodestar's functions in the open menu's movie, once for each movie.
        void Prepare(Recipes& a_recipes)
        {
            auto& movie = a_recipes.craftingMenu;
            if (!a_recipes.view || !movie.IsObject()) {
                SKSE::log::warn("[crafting] the game's menu has no movie to listen to");
                return;
            }
            RE::GFxValue marked;
            if (movie.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return;
            }
            movie.SetMember(kPrepared, RE::GFxValue{ true });
            if (!g_listHandler) {
                g_listHandler = RE::make_gptr<ListHandler>();
                g_ingredientsHandler = RE::make_gptr<IngredientsHandler>();
                g_displayHandler = RE::make_gptr<DisplayHandler>();
                g_sliderHandler = RE::make_gptr<SliderHandler>();
                g_sliderValueHandler = RE::make_gptr<SliderValueHandler>();
                g_nameHandler = RE::make_gptr<NameHandler>();
            }
            const auto wrap = [&](const char* a_name, const char* a_kept, RE::GFxFunctionHandler* a_handler) {
                RE::GFxValue own;
                RE::GFxValue standIn;
                a_recipes.view->CreateFunction(&standIn, a_handler);
                if (!movie.GetMember(a_name, &own) || own.IsUndefined() || !movie.SetMember(a_kept, own) ||
                    !movie.SetMember(a_name, standIn)) {
                    SKSE::log::warn("[crafting] the movie has no {} to listen to", a_name);
                }
            };
            wrap("UpdateItemList", kKeptList, g_listHandler.get());
            wrap("UpdateIngredients", kKeptIngredients, g_ingredientsHandler.get());
            wrap("UpdateItemDisplay", kKeptDisplay, g_displayHandler.get());
            wrap("ShowSlider", kKeptSlider, g_sliderHandler.get());
            wrap("SetSliderValue", kKeptSliderValue, g_sliderValueHandler.get());
            wrap("EditItemName", kKeptName, g_nameHandler.get());
        }

        // Restores the open menu's movie functions and removes Lodestar's kept-function members so the vanilla
        // movie works cleanly when revealed or disabled, and Prepare() can re-hook cleanly if retaken.
        void Unprepare(Recipes& a_recipes)
        {
            auto& movie = a_recipes.craftingMenu;
            if (!movie.IsObject()) {
                return;
            }
            RE::GFxValue marked;
            if (!movie.GetMember(kPrepared, &marked) || marked.IsUndefined()) {
                return;
            }
            const auto restore = [&](const char* a_name, const char* a_kept) {
                RE::GFxValue own;
                if (movie.GetMember(a_kept, &own) && !own.IsUndefined()) {
                    movie.SetMember(a_name, own);
                    movie.DeleteMember(a_kept);
                }
            };
            restore("UpdateItemList", kKeptList);
            restore("UpdateIngredients", kKeptIngredients);
            restore("UpdateItemDisplay", kKeptDisplay);
            restore("ShowSlider", kKeptSlider);
            restore("SetSliderValue", kKeptSliderValue);
            restore("EditItemName", kKeptName);
            movie.DeleteMember(kPrepared);
        }

        bool Has(Recipes& a_recipes, int a_index)
        {
            return a_index >= 0 && a_recipes.entryList.IsArray() && static_cast<std::uint32_t>(a_index) < a_recipes.entryList.GetArraySize();
        }

        // The page's selection: the game is told, as its movie tells it, and answers its movie with what the
        // recipe needs. The page also gets the card the game fills for what the recipe makes, and the game
        // shows its 3D model.
        void Select(Recipes& a_recipes, int a_index)
        {
            const bool has = Has(a_recipes, a_index);
            g_selected = has ? a_index : -1;
            const RE::GFxValue selection[]{ RE::GFxValue{ static_cast<double>(g_selected.load()) } };
            g_shadow.Call("SetSelectedItem", selection);
            const auto* making = Making(a_recipes);
            g_gameAt = making && has ? static_cast<std::int64_t>(making->currentIndex) : -1;
            if (making && has && making->currentIndex != static_cast<std::uint32_t>(a_index)) {
                SKSE::log::debug("[crafting] told {}, the game is on {}", a_index, making->currentIndex);
            }
            if (Core::Preview3D::IsZoomed()) {
                Core::Preview3D::ResetZoom();
                g_shell.Update({ { "zoomed", false } });
            }
            const RE::GFxValue shown[]{ RE::GFxValue{ has } };
            g_shadow.Call("ShowItem3D", shown);
            if (has && a_recipes.itemCard) {
                Core::Json card = Core::Plain(a_recipes.itemCard->obj);
                if (card.is_object()) {
                    const RE::TESForm*       form = nullptr;
                    const RE::ExtraDataList* extra = nullptr;
                    const auto               idx = static_cast<std::uint32_t>(a_index);
                    if (auto* mixing = Mixing(a_recipes); mixing && idx < mixing->ingredientEntries.size()) {
                        if (const auto* entry = mixing->ingredientEntries[idx].ingredient) {
                            form = entry->object;
                            if (entry->extraLists && !entry->extraLists->empty()) {
                                extra = entry->extraLists->front();
                            }
                        }
                    } else if (auto* enchants = Enchants(a_recipes); enchants && idx < enchants->listEntries.size() && enchants->listEntries[idx]) {
                        using Flag = RE::CraftingSubMenus::EnchantConstructMenu::FilterFlag;
                        auto* entry = enchants->listEntries[idx].get();
                        if (entry->filterFlag.any(Flag::EffectWeapon, Flag::EffectArmor)) {
                            const auto* enchEntry = static_cast<const RE::CraftingSubMenus::EnchantConstructMenu::EnchantmentEntry*>(entry);
                            form = enchEntry->data;
                        } else {
                            const auto* itemEntry = static_cast<const RE::CraftingSubMenus::EnchantConstructMenu::ItemChangeEntry*>(entry);
                            if (itemEntry->data) {
                                form = itemEntry->data->object;
                                if (itemEntry->data->extraLists && !itemEntry->data->extraLists->empty()) {
                                    extra = itemEntry->data->extraLists->front();
                                }
                            }
                        }
                    } else if (making && idx < making->recipes.size()) {
                        if (const auto* co = making->recipes[idx].constructibleObject) {
                            form = co->createdItem;
                        }
                    }
                    if (std::string lore = LoreBox::ForForm(form, extra); !lore.empty()) {
                        card["lore"] = std::move(lore);
                    }
                }
                if (spdlog::should_log(spdlog::level::debug)) {
                    SKSE::log::debug("[crafting] selected {}: {}", a_index, card.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
                }
                g_shell.Update({ { "card", std::move(card) }, { "of", a_index } });
            }
        }

        // The player picked a recipe: ChooseItem, as the movie calls it. The game asks whether to make or
        // improve it, in a box of its own that the page stays drawn under. At alchemy and enchanting it is
        // something to work with, which the game takes as chosen or no longer chosen (or, under enchanting's
        // Disenchant, asks about): the page gets the list and the card as they are now.
        void Make(Recipes& a_recipes, int a_index)
        {
            if (!Has(a_recipes, a_index)) {
                return;
            }
            SKSE::log::debug("[crafting] make {}", a_index);
            g_selected = a_index;
            const RE::GFxValue selection[]{ RE::GFxValue{ static_cast<double>(a_index) } };
            g_shadow.Call("ChooseItem", selection);
            if (Mixing(a_recipes) || Enchants(a_recipes)) {
                SendRows(false);
                Select(a_recipes, a_index);
            }
        }

        // The page went to another of enchanting's categories: SetSelectedCategory, as the movie calls it.
        // What a press does there, and what the game calls its buttons, follow from it.
        void Category(int a_category)
        {
            SKSE::log::debug("[crafting] category {}", a_category);
            g_category = a_category;
            const RE::GFxValue category[]{ RE::GFxValue{ static_cast<double>(a_category) } };
            g_shadow.Call("SetSelectedCategory", category);
            SendRows(false);
        }

        // The player moved the strength the game asked for: CalculateCharge, as the movie calls it.
        void Charge(double a_value)
        {
            const RE::GFxValue value[]{ RE::GFxValue{ a_value } };
            g_shadow.Call("CalculateCharge", value);
        }

        // The player settled the strength, or backed out: SliderClose, as the movie calls it.
        void Slide(Recipes& a_recipes, bool a_accepted, double a_value)
        {
            SKSE::log::debug("[crafting] strength {}: {}", a_accepted ? "settled" : "left as it was", a_value);
            const RE::GFxValue closed[]{ RE::GFxValue{ a_accepted }, RE::GFxValue{ a_value } };
            g_shadow.Call("SliderClose", closed);
            SendRows(false);
            Select(a_recipes, g_selected);
        }

        // The player asked for what the chosen ingredients make: CraftButtonPress, as the movie calls it once
        // the game has said it can be crafted.
        void Craft(Recipes& a_recipes)
        {
            if (!g_sent.value("craft", false)) {
                return;
            }
            SKSE::log::debug("[crafting] craft");
            g_shadow.Call("CraftButtonPress");
            SendRows(false);
            Select(a_recipes, g_selected);
        }

        // The player pressed the game's other button: AuxButtonPress, as the movie calls it. Alchemy lets go
        // of what is chosen; enchanting asks for the item's name (NameHandler).
        void Aux(Recipes& a_recipes)
        {
            if (!g_sent.contains("aux")) {
                return;
            }
            if (spdlog::should_log(spdlog::level::debug)) {
                SKSE::log::debug("[crafting] the other button: {}", g_sent["aux"].dump(-1, ' ', false, Core::Json::error_handler_t::replace));
            }
            g_shadow.Call("AuxButtonPress");
            SendRows(false);
            Select(a_recipes, g_selected);
        }

        // The player gave the name the game asked for, or backed out: EndItemRename, as the movie calls it.
        void Rename(Recipes& a_recipes, bool a_named, const std::string& a_name)
        {
            SKSE::log::debug("[crafting] name {}: \"{}\"", a_named ? "given" : "left as it was", a_name);
            const RE::GFxValue ended[]{ RE::GFxValue{ a_named }, RE::GFxValue{ a_name.c_str() } };
            g_shadow.Call("EndItemRename", ended);
            SendRows(false);
            Select(a_recipes, g_selected);
        }

        // "selected" is the recipe the page was on before it stepped aside, or below 0 at a fresh open;
        // "category" likewise at enchanting.
        Core::Json Client::State()
        {
            return { { "selected", g_selected.load() }, { "category", g_category.load() } };
        }

        // "items" for the list; "select|<index>" as the page's selection moves (-1 for none); "make|<index>";
        // "craft"; "aux"; at enchanting "category|<index>", "charge|<value>", "slider|<1 or 0>|<value>" and
        // "rename|<1 or 0>|<name>".
        void Client::OnPage(std::string_view a_message)
        {
            if (!g_running.load() || !g_shadow.Hidden()) {
                return;
            }
            RE::GPtr<RE::IMenu> menu;
            auto*               recipes = Open(menu);
            if (!recipes) {
                if (a_message == "items") {
                    SKSE::log::warn("[crafting] CraftingMenu has no covered sub-menu when page asked for items: giving back to game");
                    g_shell.GiveBack();
                }
                return;
            }
            Prepare(*recipes);
            if (a_message == "items") {
                if (!g_padHeld) {
                    Core::Preview3D::AcquirePad();
                    g_padHeld = true;
                }
                SendRows(true);
                return;
            }
            if (a_message == "previewZoom") {
                g_shell.Update({ { "zoomed", Core::Preview3D::ToggleZoom() } });
                return;
            }
            if (a_message == "craft") {
                Craft(*recipes);
                return;
            }
            if (a_message == "aux") {
                Aux(*recipes);
                return;
            }
            if (a_message.starts_with("rename|") && a_message.size() > 8 && a_message[8] == '|') {
                Rename(*recipes, a_message[7] == '1', std::string{ a_message.substr(9) });
                return;
            }
            const auto bar = a_message.find('|');
            const auto name = a_message.substr(0, bar);
            auto        rest = bar == a_message.npos ? std::string_view{} : a_message.substr(bar + 1);
            double      numbers[2]{};
            std::size_t count = 0;
            while (!rest.empty() && count < std::size(numbers)) {
                const auto next = rest.find('|');
                const auto part = rest.substr(0, next);
                if (std::from_chars(part.data(), part.data() + part.size(), numbers[count]).ec != std::errc{}) {
                    return;
                }
                ++count;
                rest = next == rest.npos ? std::string_view{} : rest.substr(next + 1);
            }
            if (count == 0) {
                return;
            }
            const int index = static_cast<int>(numbers[0]);
            if (name == "previewRotate" && count == 2) {
                Core::Preview3D::RotateMouse(static_cast<std::int32_t>(numbers[0]), static_cast<std::int32_t>(numbers[1]));
            } else if (name == "previewZoom" && count == 1) {
                g_shell.Update({ { "zoomed", Core::Preview3D::SetZoom(numbers[0] != 0) } });
            } else if (name == "select") {
                Select(*recipes, index);
            } else if (name == "make") {
                Make(*recipes, index);
            } else if (name == "category") {
                Category(index);
            } else if (name == "charge") {
                Charge(numbers[0]);
            } else if (name == "slider" && count == 2) {
                Slide(*recipes, numbers[0] != 0, numbers[1]);
            }
        }

        void Client::Close()
        {
            if (g_padHeld) {
                Core::Preview3D::ResetZoom();
                Core::Preview3D::ReleasePad();
                g_padHeld = false;
            }
            g_shadow.Call("CloseMenu");
        }

        void Client::OnClosed()
        {
            if (g_padHeld) {
                Core::Preview3D::ResetZoom();
                Core::Preview3D::ReleasePad();
                g_padHeld = false;
            }
            if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(g_shadow.Menu())) {
                RE::GPtr<RE::IMenu> menu;
                if (auto* recipes = Open(menu)) {
                    Unprepare(*recipes);
                }
            }
        }

        class CraftingSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "crafting"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Crafting" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[crafting] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                // The game's questions are asked over the workbench, as the game's own menu shows them.
                g_shell.StayUnder(RE::MessageBoxMenu::MENU_NAME);
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                InstallCocksMovieGuard();
                g_running = true;
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                g_running = false;
                if (g_padHeld) {
                    Core::Preview3D::ResetZoom();
                    Core::Preview3D::ReleasePad();
                    g_padHeld = false;
                }
                g_shell.Stop();
                g_shadow.Remove();
                RE::GPtr<RE::IMenu> menu;
                if (auto* recipes = Open(menu)) {
                    Unprepare(*recipes);
                }
                g_sent.clear();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::size_t Room() noexcept
    {
        return 14;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CraftingSurface>();
    }
}
