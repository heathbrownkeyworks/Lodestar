#include "surfaces/cheats/Index.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <optional>
#include <type_traits>
#include <utility>

#include "core/Frame.h"
#include "core/GfxJson.h"
#include "surfaces/hud/Art.h"
#include "surfaces/items/Equipped.h"

namespace Lodestar::Cheats::Index
{
    namespace
    {
        constexpr std::int32_t kMostAtOnce = 9999;
        constexpr std::size_t  kAddsPerFrame = 250;

        // The two keywords of the item rules, Skyrim.esm's.
        constexpr RE::FormID kDummyKeyword = 0xF3E6C;
        constexpr RE::FormID kOreIngotKeyword = 0x914EC;

        // What every form's facts need from the game, looked up once.
        struct Keywords
        {
            const RE::BGSKeyword* dummy = nullptr;
            const RE::BGSKeyword* oreIngot = nullptr;
        };

        bool HasModel(const RE::TESModel* a_model)
        {
            const char* path = a_model ? a_model->GetModel() : nullptr;
            return path && path[0] != '\0';
        }

        // A form's keywords. Ammo's keyword part is where the runtime puts it (it is not a base class of TESAmmo
        // in a build for both runtimes), so As finds none and it is asked for by its own accessor.
        template <class T>
        const RE::BGSKeywordForm* KeywordsOf(const T& a_form)
        {
            if constexpr (std::is_same_v<T, RE::TESAmmo>) {
                return a_form.AsKeywordForm();
            } else {
                return a_form.template As<RE::BGSKeywordForm>();
            }
        }

        bool Has(const RE::BGSKeywordForm* a_keywords, const RE::BGSKeyword* a_keyword)
        {
            return a_keywords && a_keyword && a_keywords->HasKeyword(a_keyword);
        }

        bool PlayableRace(const RE::TESRace* a_race)
        {
            return a_race && a_race->GetPlayable();
        }

        // An armor addon for a playable race with a body model, male or female.
        bool HasAddonModel(const RE::TESObjectARMO& a_armor)
        {
            for (const auto* addon : a_armor.armorAddons) {
                if (!addon) {
                    continue;
                }
                const bool playable = PlayableRace(addon->race) ||
                                      std::any_of(addon->additionalRaces.begin(), addon->additionalRaces.end(), PlayableRace);
                if (playable && (HasModel(&addon->bipedModels[0]) || HasModel(&addon->bipedModels[1]))) {
                    return true;
                }
            }
            return false;
        }

        std::uint32_t EffectsOf(const RE::MagicItem* a_magic)
        {
            return a_magic ? static_cast<std::uint32_t>(a_magic->effects.size()) : 0;
        }

        // The facts of one form of type T, as Model::Facts describes them.
        template <class T>
        Model::Facts FactsOf(T& a_form, Model::Type a_type, const Keywords& a_keywords)
        {
            Model::Facts facts;
            facts.type = a_type;
            facts.hasModel = HasModel(a_form.As<RE::TESModel>());
            facts.dummy = Has(KeywordsOf(a_form), a_keywords.dummy);
            const char* name = a_form.GetName();
            facts.named = name && name[0] != '\0';
            facts.templateName = facts.named && Model::HasTemplateTag(name);
            facts.playable = a_form.GetPlayable();

            if constexpr (std::is_same_v<T, RE::TESObjectARMO>) {
                facts.armorWorldModel = HasModel(&a_form.worldModels[0]) || HasModel(&a_form.worldModels[1]);
                facts.armorAddonModel = HasAddonModel(a_form);
            } else if constexpr (std::is_same_v<T, RE::TESAmmo>) {
                facts.hasProjectile = a_form.GetRuntimeData().data.projectile != nullptr;
            } else if constexpr (std::is_base_of_v<RE::MagicItem, T>) {
                facts.effects = EffectsOf(&a_form);
            } else if constexpr (std::is_same_v<T, RE::TESObjectBOOK>) {
                facts.inventoryArt = a_form.inventoryModel != nullptr;
                facts.teachesSpell = a_form.TeachesSpell();
                facts.spellEffects = facts.teachesSpell ? EffectsOf(a_form.GetSpell()) : 0;
            } else if constexpr (std::is_same_v<T, RE::TESObjectLIGH>) {
                facts.carryable = a_form.CanBeCarried();
            } else if constexpr (std::is_same_v<T, RE::TESObjectMISC>) {
                facts.oreIngot = Has(KeywordsOf(a_form), a_keywords.oreIngot);
            }
            return facts;
        }

        // The catalog's plugin index of each loaded file, by compile index for full plugins and by small index
        // for light ones.
        struct PluginsByIndex
        {
            std::array<std::optional<std::uint32_t>, 0x100>  full;
            std::array<std::optional<std::uint32_t>, 0x1000> light;

            // The plugin a form ID names: its top byte is a full plugin's compile index, or 0xFE for a light
            // plugin, whose small index is bits 12 to 23. Nothing for a prefix that names no loaded file (0xFF, the
            // forms made while the game runs, among them).
            std::optional<std::uint32_t> Of(RE::FormID a_formId) const
            {
                const auto top = a_formId >> 24;
                if (top == 0xFE) {
                    return light[(a_formId >> 12) & 0xFFF];
                }
                return full[top];
            }
        };

        // Every item form of type T into a_catalog, each under the plugin its form ID names, as the NG DLL files
        // them. That is not always the file that defines the record: one a plugin injects into a master's ID space
        // goes under the master.
        template <class T>
        void Read(RE::TESDataHandler& a_data, Model::Type a_type, const Keywords& a_keywords,
            const PluginsByIndex& a_plugins, Model::Catalog& a_catalog)
        {
            for (auto* form : a_data.GetFormArray<T>()) {
                if (!form || form->IsDeleted()) {
                    continue;
                }
                const auto category = Model::CategoryOf(FactsOf(*form, a_type, a_keywords));
                if (!category) {
                    continue;
                }
                const auto plugin = a_plugins.Of(form->GetFormID());
                if (!plugin) {
                    continue;  // its prefix names no loaded file
                }
                const char* name = form->GetName();
                a_catalog.items.push_back(Model::Item{ form->GetFormID(), name ? name : "", *category, *plugin });
            }
        }

        Model::Catalog Build()
        {
            Model::Catalog catalog;
            auto*          data = RE::TESDataHandler::GetSingleton();
            if (!data) {
                SKSE::log::warn("[cheats] catalog: no data handler");
                return catalog;
            }

            // Every loaded file, full and light, in the order the game lists them. Plugins that hold no item are
            // kept too: Model's entries list only the plugins with items.
            PluginsByIndex byIndex;
            for (const auto* file : data->files) {
                if (!file || file->GetCompileIndex() == 0xFF) {
                    continue;  // not loaded
                }
                const bool light = file->IsLight();
                const std::uint32_t loadIndex = light ? file->GetSmallFileCompileIndex() : file->GetCompileIndex();
                if (light && loadIndex >= byIndex.light.size()) {
                    continue;
                }
                const auto index = static_cast<std::uint32_t>(catalog.plugins.size());
                catalog.plugins.push_back(Model::Plugin{ std::string(file->GetFilename()), light, loadIndex });
                (light ? byIndex.light[loadIndex] : byIndex.full[loadIndex]) = index;
            }

            const Keywords keywords{ data->LookupForm<RE::BGSKeyword>(kDummyKeyword, "Skyrim.esm"),
                data->LookupForm<RE::BGSKeyword>(kOreIngotKeyword, "Skyrim.esm") };

            using Type = Model::Type;
            Read<RE::TESObjectWEAP>(*data, Type::kWeapon, keywords, byIndex, catalog);
            Read<RE::TESObjectARMO>(*data, Type::kArmor, keywords, byIndex, catalog);
            Read<RE::TESAmmo>(*data, Type::kAmmo, keywords, byIndex, catalog);
            Read<RE::AlchemyItem>(*data, Type::kPotion, keywords, byIndex, catalog);
            Read<RE::IngredientItem>(*data, Type::kIngredient, keywords, byIndex, catalog);
            Read<RE::ScrollItem>(*data, Type::kScroll, keywords, byIndex, catalog);
            Read<RE::TESObjectBOOK>(*data, Type::kBook, keywords, byIndex, catalog);
            Read<RE::TESKey>(*data, Type::kKey, keywords, byIndex, catalog);
            Read<RE::TESObjectLIGH>(*data, Type::kLight, keywords, byIndex, catalog);
            Read<RE::TESSoulGem>(*data, Type::kSoulGem, keywords, byIndex, catalog);
            Read<RE::TESObjectMISC>(*data, Type::kMisc, keywords, byIndex, catalog);

            std::stable_sort(catalog.items.begin(), catalog.items.end(),
                [](const Model::Item& a_a, const Model::Item& a_b) { return Model::LessIgnoringCase(a_a.name, a_b.name); });
            Model::BuildCounts(catalog);
            return catalog;
        }

        // The kind of item a form type is, as the catalog reads them. Nothing for a form type that is no item.
        std::optional<Model::Type> TypeOf(RE::FormType a_formType)
        {
            using Type = Model::Type;
            switch (a_formType) {
            case RE::FormType::Weapon: return Type::kWeapon;
            case RE::FormType::Armor: return Type::kArmor;
            case RE::FormType::Ammo: return Type::kAmmo;
            case RE::FormType::AlchemyItem: return Type::kPotion;
            case RE::FormType::Ingredient: return Type::kIngredient;
            case RE::FormType::Scroll: return Type::kScroll;
            case RE::FormType::Book: return Type::kBook;
            case RE::FormType::KeyMaster: return Type::kKey;
            case RE::FormType::Light: return Type::kLight;
            case RE::FormType::SoulGem: return Type::kSoulGem;
            case RE::FormType::Misc: return Type::kMisc;
            default: return std::nullopt;
            }
        }

        // The form an item's figures and adding come from, or null when it is deleted or not an item the player can hold.
        RE::TESBoundObject* BoundOf(std::uint32_t a_formId)
        {
            auto* form = RE::TESForm::LookupByID(a_formId);
            auto* bound = form ? form->As<RE::TESBoundObject>() : nullptr;
            if (!bound || bound->IsDeleted() || !TypeOf(bound->GetFormType()).has_value()) {
                return nullptr;
            }
            return bound;
        }

        // The game's inventory category flag of a form (Model::FilterOf), food and poison read from a potion.
        std::uint32_t FilterOf(const RE::TESForm& a_form)
        {
            const auto* potion = a_form.As<RE::AlchemyItem>();
            const auto  type = TypeOf(a_form.GetFormType()).value_or(Model::Type::kMisc);
            return Model::FilterOf(type, potion && potion->IsFood(), potion && potion->IsPoison());
        }

        // The card the cheat menu's cards are filled on. The cheat menu has no movie, so it is made on the HUD
        // menu's, which is loaded whenever a game is; released whenever HUDMenu closes or a load screen / main menu
        // opens so destroyed HUD movies are never pinned across save loads. Game thread.
        RE::ItemCard* g_card = nullptr;

        void ResetCard()
        {
            if (!g_card) {
                return;
            }
            // Its object goes first, while the card still holds the movie the object lives in.
            g_card->obj.SetUndefined();
            delete g_card;
            g_card = nullptr;
        }

        class CardSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name = a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                const bool hudClosed = !a_event->opening && name == RE::HUDMenu::MENU_NAME;
                const bool loadingOpened = a_event->opening && (name == RE::LoadingMenu::MENU_NAME || name == RE::MainMenu::MENU_NAME);
                if (hudClosed || loadingOpened) {
                    if (auto* tasks = SKSE::GetTaskInterface()) {
                        tasks->AddTask([] { ResetCard(); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        CardSink g_cardSink;
        bool     g_cardSinkAdded = false;

        RE::ItemCard* CardOnHud()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
            auto*      movie = hud ? hud->uiMovie.get() : nullptr;
            if (!movie) {
                ResetCard();
                static bool told = false;
                if (!told) {
                    SKSE::log::warn("[cheats] card: the HUD menu has no movie to make the card on, so cards are empty");
                    told = true;
                }
                return nullptr;
            }
            if (!g_cardSinkAdded && ui) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_cardSink);
                g_cardSinkAdded = true;
            }
            if (g_card && g_card->view.get() != movie) {
                ResetCard();
            }
            if (!g_card) {
                // CommonLib's constructor sets only the movie and the object: the rest is set here as the game's
                // own does, its two unnamed fields cleared and the text given room for 2,048 characters. BSString
                // has no reserve, so a 2,047-character text is set and cleared, which keeps the room.
                g_card = new RE::ItemCard(movie);
                g_card->unk28 = nullptr;
                g_card->unk30 = 0;
                g_card->infoText = std::string(2047, ' ').c_str();
                g_card->infoText.clear();
            }
            return g_card;
        }

        // The card's object, filled for a_entry by the game. A new object each time, so no field of the item before
        // is left on it.
        Core::Json Filled(RE::ItemCard& a_card, const RE::InventoryEntryData& a_entry)
        {
            a_card.obj.SetUndefined();
            a_card.view->CreateObject(&a_card.obj);
            a_card.SetItem(&a_entry, false);
            return Core::Plain(a_card.obj);
        }

        // The Currently Equipped comparison for a_viewed, as the item menus build it: what the player has equipped
        // where it would go (Equipped.h), with the card the game fills for that thing (Items::EquippedRow). Null
        // when there is nothing to compare it with.
        Core::Json Compared(RE::ItemCard& a_card, const RE::InventoryEntryData& a_viewed)
        {
            auto* on = Items::Equipped{}.For(a_viewed, false);
            if (!on || !on->object) {
                return nullptr;
            }
            return Items::EquippedRow(*on, Filled(a_card, *on));
        }

        // The name in an "added" line: a nameless item is "Unnamed", as the page shows it.
        std::string NameOf(const RE::TESForm& a_form)
        {
            const char* name = a_form.GetName();
            return name && name[0] != '\0' ? std::string(name) : std::string("Unnamed");
        }

        // 1904 as "1,904".
        std::string Grouped(std::size_t a_number)
        {
            std::string digits = std::to_string(a_number);
            for (auto at = digits.size(); at > 3; at -= 3) {
                digits.insert(at - 3, 1, ',');
            }
            return digits;
        }

        // The batch AddAll runs. Game thread.
        struct Batch
        {
            std::vector<std::uint32_t>       formIds;
            std::size_t                      next = 0;
            std::int32_t                     count = 0;
            std::size_t                      added = 0;
            RE::TESBoundObject*              first = nullptr;  // the first form added, whose sound is played at the end
            std::function<void(std::size_t)> done;
        };

        Batch g_batch;
        bool  g_adding = false;

        void Finish();

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                const auto end = (std::min)(g_batch.formIds.size(), g_batch.next + kAddsPerFrame);
                for (; player && g_batch.next < end; ++g_batch.next) {
                    auto* bound = BoundOf(g_batch.formIds[g_batch.next]);
                    if (!bound) {
                        continue;
                    }
                    player->AddObjectToContainer(bound, nullptr, g_batch.count, nullptr);
                    ++g_batch.added;
                    if (!g_batch.first) {
                        g_batch.first = bound;
                    }
                }
                if (!player || g_batch.next >= g_batch.formIds.size()) {
                    Finish();
                }
            }
        };

        Clock g_clock;

        // Ends the batch, with its sound, its line and its a_done. The state is cleared before a_done is called,
        // so a_done may start another batch.
        void Finish()
        {
            Core::Frame::Unuse(g_clock);
            g_adding = false;
            Batch batch = std::move(g_batch);
            g_batch = {};

            if (batch.added > 0) {
                if (auto* player = RE::PlayerCharacter::GetSingleton(); player && batch.first) {
                    player->PlayPickUpSound(batch.first, true, false);
                }
                RE::SendHUDMessage::ShowHUDMessage(std::format("{} {} added", Grouped(batch.added), batch.added == 1 ? "item" : "items").c_str(), nullptr, false);
            }
            SKSE::log::info("[cheats] add all: {} of {} forms added, {} of each", batch.added, batch.formIds.size(), batch.count);
            if (batch.done) {
                batch.done(batch.added);
            }
        }

        std::string Narrow(const wchar_t* a_wide)
        {
            const int size = ::WideCharToMultiByte(CP_UTF8, 0, a_wide, -1, nullptr, 0, nullptr, nullptr);
            if (size <= 1) {
                return {};
            }
            std::string text(static_cast<std::size_t>(size), '\0');
            ::WideCharToMultiByte(CP_UTF8, 0, a_wide, -1, text.data(), size, nullptr, nullptr);
            text.resize(static_cast<std::size_t>(size) - 1);  // the terminating null
            return text;
        }

        std::wstring Widen(std::string_view a_text)
        {
            if (a_text.empty()) {
                return {};
            }
            const auto length = static_cast<int>(a_text.size());
            const int  size = ::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), length, nullptr, 0);
            if (size <= 0) {
                return {};
            }
            std::wstring wide(static_cast<std::size_t>(size), L'\0');
            ::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), length, wide.data(), size);
            return wide;
        }
    }

    const Model::Catalog& Catalog()
    {
        static std::optional<Model::Catalog> catalog;
        if (!catalog) {
            const auto start = std::chrono::steady_clock::now();
            catalog = Build();
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
            SKSE::log::info("[cheats] catalog: {} items in {} plugins, {} ms", catalog->items.size(), catalog->plugins.size(), ms);
        }
        return *catalog;
    }

    // The entries come already in their order (Model::Entries took it), so the order itself is not read here.
    Core::Json Entries(Model::Order, const std::vector<Model::Entry>& a_entries)
    {
        const auto& catalog = Catalog();
        Core::Json  rows = Core::Json::array();
        for (const auto& entry : a_entries) {
            if (entry.plugin >= catalog.plugins.size()) {
                continue;
            }
            const auto& plugin = catalog.plugins[entry.plugin];
            Core::Json  row = {
                { "id", std::to_string(entry.plugin) },
                { "plugin", plugin.file },
                { "light", plugin.light },
                { "count", entry.count },
            };
            if (entry.category) {
                const auto category = Model::IdOf(*entry.category);
                row["id"] = std::format("{}:{}", entry.plugin, category);
                row["category"] = category;
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }

    Core::Json Items(const std::vector<std::size_t>& a_indices, bool a_withPlugin)
    {
        const auto& catalog = Catalog();
        Core::Json  rows = Core::Json::array();
        for (const auto index : a_indices) {
            if (index >= catalog.items.size()) {
                continue;
            }
            const auto& item = catalog.items[index];
            Core::Json  row = {
                { "formId", item.formId },
                { "name", item.name },
                { "text", item.name },
                { "category", Model::IdOf(item.category) },
            };
            if (a_withPlugin && item.plugin < catalog.plugins.size()) {
                row["plugin"] = catalog.plugins[item.plugin].file;
            }
            auto* form = RE::TESForm::LookupByID(item.formId);
            row["weight"] = form ? form->GetWeight() : 0.0f;
            row["value"] = form ? form->GetGoldValue() : 0;
            if (auto* weapon = form ? form->As<RE::TESObjectWEAP>() : nullptr) {
                row["damage"] = weapon->GetAttackDamage();
            } else if (auto* ammo = form ? form->As<RE::TESAmmo>() : nullptr) {
                row["damage"] = ammo->GetRuntimeData().data.damage;
            } else if (auto* armor = form ? form->As<RE::TESObjectARMO>() : nullptr) {
                row["armor"] = armor->GetArmorRating();
                row["armorClass"] = HudArt::ArmorClassLabel(*armor);
            } else if (auto* potion = form ? form->As<RE::AlchemyItem>() : nullptr) {
                row["consumableClass"] = HudArt::ConsumableClassLabel(*potion);
            }
            // What an inventory row says of the same item, read from the form: nothing here is held.
            row["type"] = form ? std::to_underlying(form->GetFormType()) : 0;
            row["filter"] = form ? FilterOf(*form) : Model::FilterOf(Model::Type::kMisc, false, false);
            if (form) {
                if (const char* art = HudArt::ObjectArt(*form); art && *art) {
                    row["art"] = art;
                }
                if (const char* tint = HudArt::Tint(*form, nullptr); *tint) {
                    row["tint"] = tint;
                }
                if (const auto* book = form->As<RE::TESObjectBOOK>()) {
                    row["bookClass"] = HudArt::BookClassLabel(*book);
                    if (book->IsRead()) {
                        row["read"] = true;
                    }
                }
                if (const auto* misc = form->As<RE::TESObjectMISC>()) {
                    if (const auto kind = HudArt::MiscKind(*misc); kind != ItemTypeRules::MiscKind::kMisc) {
                        row["miscClass"] = ItemTypeRules::MiscLabelOf(kind);
                    }
                }
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }

    Core::Json Card(std::uint32_t a_formId)
    {
        auto* bound = BoundOf(a_formId);
        if (!bound || !TypeOf(bound->GetFormType())) {
            return nullptr;
        }
        RE::InventoryEntryData entry{ bound, 1 };
        auto*                  card = CardOnHud();
        if (!card) {
            return { { "of", a_formId }, { "card", Core::Json::object() }, { "equipped", nullptr } };
        }
        // The equipped item's card first: the item's own is then the last the card was filled for.
        Core::Json equipped = Compared(*card, entry);
        Core::Json filled = Filled(*card, entry);
        return { { "of", a_formId }, { "card", std::move(filled) }, { "equipped", std::move(equipped) } };
    }

    bool Add(std::uint32_t a_formId, std::int32_t a_count)
    {
        if (a_count < 1 || a_count > kMostAtOnce) {
            SKSE::log::warn("[cheats] add {:08X}: count {} is outside 1 to {}", a_formId, a_count, kMostAtOnce);
            return false;
        }
        auto* bound = BoundOf(a_formId);
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!bound || !player) {
            SKSE::log::warn("[cheats] add {:08X}: {}", a_formId, bound ? "no player" : "no such item");
            return false;
        }
        player->AddObjectToContainer(bound, nullptr, a_count, nullptr);
        player->PlayPickUpSound(bound, true, false);
        const auto name = NameOf(*bound);
        const auto line = a_count == 1 ? std::format("{} added", name) : std::format("{} ({}) added", name, a_count);
        RE::SendHUDMessage::ShowHUDMessage(line.c_str(), nullptr, false);
        return true;
    }

    void AddAll(std::vector<std::uint32_t> a_formIds, std::int32_t a_count, std::function<void(std::size_t)> a_done)
    {
        // A batch already running is ended where it is, without its a_done: the new one replaces it.
        StopAdding();
        if (a_count < 1 || a_count > kMostAtOnce) {
            SKSE::log::warn("[cheats] add all: count {} is outside 1 to {}", a_count, kMostAtOnce);
            if (a_done) {
                a_done(0);
            }
            return;
        }
        g_batch.formIds = std::move(a_formIds);
        g_batch.count = a_count;
        g_batch.done = std::move(a_done);
        g_adding = true;
        Core::Frame::Use(g_clock);
    }

    void StopAdding()
    {
        if (!g_adding) {
            return;
        }
        Core::Frame::Unuse(g_clock);
        g_adding = false;
        SKSE::log::info("[cheats] add all stopped: {} of {} forms added", g_batch.added, g_batch.formIds.size());
        g_batch = {};
    }

    std::string Clipboard()
    {
        if (!::OpenClipboard(nullptr)) {
            SKSE::log::warn("[cheats] clipboard: cannot open it ({})", ::GetLastError());
            return {};
        }
        std::string text;
        if (const HANDLE data = ::GetClipboardData(CF_UNICODETEXT)) {
            if (const auto* wide = static_cast<const wchar_t*>(::GlobalLock(data))) {
                text = Narrow(wide);
                ::GlobalUnlock(data);
            }
        }
        ::CloseClipboard();
        return text;
    }

    bool SetClipboard(std::string_view a_text)
    {
        const std::wstring wide = Widen(a_text);
        const std::size_t  bytes = (wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL            memory = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!memory) {
            SKSE::log::warn("[cheats] clipboard: no memory for {} bytes", bytes);
            return false;
        }
        auto* target = static_cast<wchar_t*>(::GlobalLock(memory));
        if (!target) {
            SKSE::log::warn("[cheats] clipboard: cannot write its memory ({})", ::GetLastError());
            ::GlobalFree(memory);
            return false;
        }
        std::copy(wide.begin(), wide.end(), target);
        target[wide.size()] = L'\0';
        ::GlobalUnlock(memory);
        if (!::OpenClipboard(nullptr)) {
            SKSE::log::warn("[cheats] clipboard: cannot open it ({})", ::GetLastError());
            ::GlobalFree(memory);
            return false;
        }
        ::EmptyClipboard();
        const bool set = ::SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        if (!set) {
            SKSE::log::warn("[cheats] clipboard: cannot set it ({})", ::GetLastError());
            ::GlobalFree(memory);  // the clipboard owns the memory only once it is set
        }
        ::CloseClipboard();
        return set;
    }
}
