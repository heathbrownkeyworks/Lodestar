#include "surfaces/inventory/Inventory.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/InputMap.h"
#include "core/MovieCalls.h"
#include "surfaces/inventory/ChargeRules.h"
#include "surfaces/inventory/MyPreciousesRules.h"
#include "surfaces/items/ItemMenu.h"

#undef PlaySound  // Windows macro collides with RE::PlaySound

namespace Lodestar::Inventory
{
    namespace
    {
        // Where the movie's own UpdateItemCardInfo is kept while Lodestar intercepts ICT_LIST soul-gem lists.
        constexpr const char* kKeptCardInfo = "LodestarUpdateItemCardInfo";
        // My Precious...es Finger Selector interception markers on _root and its spawned clip.
        constexpr const char* kMpClipName = "MyPreciousesFingerSelect_mc";
        constexpr const char* kKeptCreateClip = "LodestarCreateEmptyMovieClip";
        constexpr const char* kKeptRemoveClip = "LodestarRemoveMovieClip";

        std::atomic_bool g_allowFavoriteMisc{ true };
        std::atomic_bool g_protectFavorites{ true };

        bool MyPreciousesLoaded()
        {
            static const bool loaded = REX::W32::GetModuleHandleW(L"MyPreciouses.dll") != nullptr;
            return loaded;
        }

        std::string ReadTextFile(const std::filesystem::path& a_path)
        {
            std::ifstream stream{ a_path };
            if (!stream) {
                return {};
            }
            std::ostringstream buffer;
            buffer << stream.rdbuf();
            return buffer.str();
        }

        MyPreciousesRules::Config ReadMyPreciousesConfig()
        {
            wchar_t exe[MAX_PATH]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, MAX_PATH);
            const auto dataDir = std::filesystem::path(exe).parent_path() / L"Data";
            auto       cfg = MyPreciousesRules::ParseConfig(
                ReadTextFile(dataDir / L"MCM" / L"Config" / L"MyPreciouses" / L"settings.ini"));
            cfg = MyPreciousesRules::ParseConfig(
                ReadTextFile(dataDir / L"MCM" / L"Settings" / L"MyPreciouses.ini"), cfg);
            return cfg;
        }

        // RAII guard that temporarily marks MyPreciouses's configured keyboard/mouse finger modifier as held
        // for the synchronous duration of ItemSelect.
        struct ScopedModifierHold
        {
            std::uint8_t*             kbByte = nullptr;
            std::uint8_t              kbPrev = 0;
            RE::BSInputDevice::InputButton* mouseBtn = nullptr;
            float                     mousePrev = 0.0f;

            explicit ScopedModifierHold(std::uint32_t a_dxKey)
            {
                auto* input = RE::BSInputDeviceManager::GetSingleton();
                if (!input) {
                    return;
                }
                if (a_dxKey < MyPreciousesRules::kMouseButtonOffset) {
                    if (a_dxKey >= 0x100) {
                        return;
                    }
                    auto* device = input->devices[std::to_underlying(RE::INPUT_DEVICE::kKeyboard)];
                    auto* kb = device ? SKSE::stl::unrestricted_cast<RE::BSWin32KeyboardDevice*>(device) : nullptr;
                    if (!kb) {
                        return;
                    }
                    auto& state = kb->GetRuntimeData().curState;
                    kbByte = &state[a_dxKey];
                    kbPrev = *kbByte;
                    *kbByte |= 0x80u;
                } else if (a_dxKey < MyPreciousesRules::kMouseButtonOffset + MyPreciousesRules::kMouseButtonCount) {
                    auto* raw = input->devices[std::to_underlying(RE::INPUT_DEVICE::kMouse)];
                    auto* device = raw ? SKSE::stl::unrestricted_cast<RE::BSInputDevice*>(raw) : nullptr;
                    if (!device) {
                        return;
                    }
                    const auto code = a_dxKey - MyPreciousesRules::kMouseButtonOffset;
                    auto&      buttons = device->GetRuntimeData().deviceButtons;
                    if (const auto it = buttons.find(code); it != buttons.end() && it->second) {
                        mouseBtn = it->second;
                        mousePrev = mouseBtn->heldDownSecs;
                        if (mouseBtn->heldDownSecs <= 0.0f) {
                            mouseBtn->heldDownSecs = 1.0f;
                        }
                    }
                }
            }

            ~ScopedModifierHold()
            {
                if (kbByte) {
                    *kbByte = kbPrev;
                }
                if (mouseBtn) {
                    mouseBtn->heldDownSecs = mousePrev;
                }
            }

            ScopedModifierHold(const ScopedModifierHold&) = delete;
            ScopedModifierHold& operator=(const ScopedModifierHold&) = delete;
        };

        struct FingerRow
        {
            int         index = 0;
            int         target = 0;
            std::string finger;
            std::string equipped;
            bool        enabled = false;
            std::string action;
        };

        struct FingerDraft
        {
            std::string            title;
            std::string            ringName;
            std::string            fingerHeader;
            std::string            equippedHeader;
            std::string            equipAction;
            std::string            cancelAction;
            int                    selectedIndex = 0;
            std::vector<FingerRow> rows;

            [[nodiscard]] Core::Json ToJson() const
            {
                Core::Json outRows = Core::Json::array();
                for (const auto& r : rows) {
                    outRows.push_back({
                        { "index", r.index },
                        { "target", r.target },
                        { "finger", r.finger },
                        { "equipped", r.equipped },
                        { "enabled", r.enabled },
                        { "action", r.action },
                    });
                }
                return {
                    { "title", title },
                    { "ringName", ringName },
                    { "fingerHeader", fingerHeader },
                    { "equippedHeader", equippedHeader },
                    { "equipAction", equipAction },
                    { "cancelAction", cancelAction },
                    { "selectedIndex", selectedIndex },
                    { "rows", std::move(outRows) },
                };
            }
        };

        bool ExtractSoulGemList(const RE::GFxValue& a_obj, double& a_currentCharge, Core::Json& a_items)
        {
            if (!a_obj.IsObject()) {
                return false;
            }
            RE::GFxValue type;
            if (!a_obj.GetMember("type", &type) || !type.IsNumber() ||
                static_cast<int>(type.GetNumber()) != ChargeRules::kItemCardListType) {
                return false;
            }
            RE::GFxValue listItems;
            if (!a_obj.GetMember("listItems", &listItems) || !listItems.IsArray()) {
                return false;
            }
            RE::GFxValue current;
            a_currentCharge = a_obj.GetMember("currentCharge", &current) && current.IsNumber()
                                  ? ChargeRules::ClampPercent(current.GetNumber())
                                  : 0.0;
            a_items = Core::Json::array();
            const std::uint32_t count = listItems.GetArraySize();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue elem;
                if (!listItems.GetElement(i, &elem) || !elem.IsObject()) {
                    continue;
                }
                RE::GFxValue text;
                RE::GFxValue added;
                const double chargeAdded = elem.GetMember("chargeAdded", &added) && added.IsNumber() &&
                                                   std::isfinite(added.GetNumber()) && added.GetNumber() > 0.0
                                               ? added.GetNumber()
                                               : 0.0;
                a_items.push_back({
                    { "index", i },
                    { "text", elem.GetMember("text", &text) && text.IsString() ? text.GetString() : "" },
                    { "chargeAdded", chargeAdded },
                });
            }
            return true;
        }

        // What the game's own menu lets the player make a favorite: any usable inventory item.
        bool CanBeFavorite(const RE::TESBoundObject& a_object)
        {
            switch (a_object.GetFormType()) {
            case RE::FormType::Weapon:
            case RE::FormType::Armor:
            case RE::FormType::Ammo:
            case RE::FormType::AlchemyItem:
            case RE::FormType::Ingredient:
            case RE::FormType::Scroll:
                return true;
            case RE::FormType::Misc:
                return g_allowFavoriteMisc.load(std::memory_order_relaxed);
            case RE::FormType::Light: {
                const auto* light = a_object.As<RE::TESObjectLIGH>();
                return light && light->CanBeCarried();
            }
            default:
                return false;
            }
        }

        // Resolves the live InventoryEntryData inside InventoryChanges::entryList for a_object, creating a
        // zero-delta entry if the item comes solely from the player's base TESContainer. ItemList::Item::data.objDesc
        // is a transient descriptor owned by the list (rebuilt on ItemList::Update()): calling SetFavorite/RemoveFavorite
        // on it only survived when an existing ExtraDataList* was mutated in place (e.g. worn/tempered/enchanted armor
        // and weapons), while stackable usable items with no ExtraDataList yet (potions, food, poisons, scrolls, ammo,
        // torches, ingredients) attached their new ExtraDataList only to the transient descriptor and lost it on Update().
        RE::InventoryEntryData* LiveEntry(RE::InventoryChanges& a_changes, RE::TESBoundObject* a_object)
        {
            if (a_changes.entryList) {
                for (auto* candidate : *a_changes.entryList) {
                    if (candidate && candidate->object == a_object) {
                        return candidate;
                    }
                }
            }
            auto* created = new RE::InventoryEntryData(a_object, 0);
            a_changes.AddEntryData(created);
            return created;
        }

        class Menu final : public Items::ItemMenu
        {
        public:
            Menu() :
                ItemMenu("inventory", RE::InventoryMenu::MENU_NAME)
            {}

        protected:
            Core::Json Page() const override
            {
                Core::Json chargeKeys = Core::Json::array();
                if (const auto* events = RE::UserEvents::GetSingleton()) {
                    chargeKeys = Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kInventory, events->chargeItem);
                    if (chargeKeys.empty()) {
                        chargeKeys = Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->wait);
                    }
                }
                if (chargeKeys.empty()) {
                    chargeKeys.push_back("KeyT");
                }
                Core::Json page{
                    { "title", "Inventory" },
                    { "drop", true },
                    { "hands", true },
                    { "favorite", true },
                    { "protectFavorites", g_protectFavorites.load(std::memory_order_relaxed) },
                    { "charge", true },
                    { "chargeKeys", std::move(chargeKeys) },
                };
                if (MyPreciousesLoaded()) {
                    const auto cfg = ReadMyPreciousesConfig();
                    _mpModifierKey.store(cfg.modifierKey, std::memory_order_relaxed);
                    const auto kb = MyPreciousesRules::KeyboardLabelOf(cfg.modifierKey);
                    const auto pad = MyPreciousesRules::GamepadControlOf(cfg.modifierButton);
                    page["myPreciouses"] = {
                        { "alwaysChooseFinger", cfg.alwaysChooseFinger },
                        { "keyCode", kb.code },
                        { "keyLabel", kb.label },
                        { "padControl", pad.control },
                        { "padLabel", pad.label },
                    };
                }
                return page;
            }

            void Use(RE::IMenu& a_menu, std::uint32_t a_index, int a_hand, bool a_fingerMod = false) override
            {
                if (a_fingerMod && MyPreciousesLoaded()) {
                    const ScopedModifierHold hold{ _mpModifierKey.load(std::memory_order_relaxed) };
                    ItemMenu::Use(a_menu, a_index, a_hand, false);
                    return;
                }
                ItemMenu::Use(a_menu, a_index, a_hand, false);
            }

            const RE::BSFixedString* OpenEvent(const RE::UserEvents& a_events) const override { return &a_events.quickInventory; }

            RE::GFxValue* List(RE::IMenu& a_menu) override
            {
                auto* list = Data(a_menu).itemList;
                return list ? &list->root : nullptr;
            }

            Core::Json Rows(RE::IMenu& a_menu) override { return ListRows(Data(a_menu).itemList); }

            RE::ItemList::Item* Listed(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index); }
            RE::ItemCard*       ItemCardOf(RE::IMenu& a_menu) override { return Data(a_menu).itemCard; }

            bool Has(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index) != nullptr; }

            // The game fills its own card for the item, as when its movie asks for one.
            Core::Json Card(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* card = Data(a_menu).itemCard;
                if (!item || !card || !item->data.objDesc) {
                    return Core::Json::object();
                }
                card->SetItem(item->data.objDesc, false);
                return Plain(card->obj);
            }

            bool Model() const override { return true; }

            // The game's menu does this in its own key handling and has no callback for it, so the inventory
            // is changed as that handling changes it.
            void Favorite(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* entry = item ? item->data.objDesc : nullptr;
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* changes = player ? player->GetInventoryChanges() : nullptr;
                if (!entry || !entry->object || !changes || !CanBeFavorite(*entry->object)) {
                    return;
                }
                auto* live = LiveEntry(*changes, entry->object);
                if (!live) {
                    return;
                }
                RE::ExtraDataList* first = nullptr;
                RE::ExtraDataList* favorite = nullptr;
                if (entry->extraLists) {
                    for (auto* one : *entry->extraLists) {
                        if (!one) {
                            continue;
                        }
                        first = first ? first : one;
                        if (one->HasType<RE::ExtraHotkey>()) {
                            favorite = one;
                            break;
                        }
                    }
                }
                if (!favorite && item->data.GetFavorite() != 0 && live != entry && live->extraLists) {
                    for (auto* one : *live->extraLists) {
                        if (one && one->HasType<RE::ExtraHotkey>()) {
                            favorite = one;
                            break;
                        }
                    }
                }
                if (favorite) {
                    changes->RemoveFavorite(live, favorite);
                } else {
                    changes->SetFavorite(live, first);
                    if (!live->IsFavorited()) {
                        SKSE::log::warn(
                            "[inventory] SetFavorite left {} ({:#x}, type {}, live={}, hadExtra={}, countDelta={}) unfavorited",
                            entry->object->GetName(), entry->object->GetFormID(),
                            std::to_underlying(entry->object->GetFormType()),
                            live == entry ? "same" : "resolved", first != nullptr, live->countDelta);
                    }
                }
                changes->changed = true;
                Data(a_menu).itemList->Update();
            }

            // "drop|<index>|<count>", "charge|<index>", "recharge|<weaponIndex>|<gemIndex>",
            // "fingerpick|<rowIndex>|<targetIndex>", "fingercancel".
            Core::Json SettingDefaults() const override
            {
                return {
                    { "allowFavoriteMisc", true },
                    { "protectFavorites", true },
                };
            }

            Core::Json SettingFields() const override
            {
                using Core::Json;
                return Json::array({
                    Json{ { "key", "allowFavoriteMisc" }, { "label", "Favorite miscellaneous items" } },
                    Json{ { "key", "protectFavorites" }, { "label", "Protect favorites from selling and dropping" } },
                });
            }

            void ApplySettings(const Core::Json& a_settings) override
            {
                if (!a_settings.is_object()) {
                    return;
                }
                g_allowFavoriteMisc.store(a_settings.value("allowFavoriteMisc", true), std::memory_order_relaxed);
                g_protectFavorites.store(a_settings.value("protectFavorites", true), std::memory_order_relaxed);
            }

            void Other(RE::IMenu& a_menu, std::string_view a_name, std::span<const int> a_numbers) override
            {
                if (a_name == "fingerpick" && a_numbers.size() == 2) {
                    SKSE::log::debug("[inventory] fingerpick row={} target={}", a_numbers[0], a_numbers[1]);
                    const std::array args{
                        RE::GFxValue{ static_cast<double>(a_numbers[0]) },
                        RE::GFxValue{ static_cast<double>(a_numbers[1]) },
                    };
                    Tell("MyPreciousesFingerSelect_Equip", args);
                } else if (a_name == "fingercancel" && a_numbers.empty()) {
                    SKSE::log::debug("[inventory] fingercancel");
                    Tell("MyPreciousesFingerSelect_Cancel");
                } else if (a_name == "drop" && a_numbers.size() == 2 && a_numbers[1] > 0) {
                    auto* item = Item(a_menu, static_cast<std::uint32_t>(a_numbers[0]));
                    if (g_protectFavorites.load(std::memory_order_relaxed) && item &&
                        (item->data.GetFavorite() != 0 || (item->data.objDesc && item->data.objDesc->IsFavorited()))) {
                        RE::PlaySound("UIMenuCancel");
                        Send({ { "notice", "Unfavorite before dropping." } });
                        return;
                    }
                    SKSE::log::debug("[inventory] drop {} of {}", a_numbers[1], a_numbers[0]);
                    const RE::GFxValue count[]{ RE::GFxValue{ static_cast<double>(a_numbers[1]) } };
                    Act(static_cast<std::uint32_t>(a_numbers[0]), "ItemDrop", count);
                } else if (a_name == "charge" && a_numbers.size() == 1) {
                    const auto index = static_cast<std::uint32_t>(a_numbers[0]);
                    _capturedList = false;
                    _capturedSoulGems = Core::Json::array();
                    _capturedCurrentCharge = 0.0;
                    _expectingSoulGems = true;
                    Act(index, "ShowSoulGemList");
                    _expectingSoulGems = false;
                    if (!_capturedList) {
                        if (auto* card = Data(a_menu).itemCard) {
                            _capturedList = ExtractSoulGemList(card->obj, _capturedCurrentCharge, _capturedSoulGems);
                        }
                    }
                    if (_capturedList && !_capturedSoulGems.empty()) {
                        _chargingWeapon = a_numbers[0];
                        _soulGemCount = _capturedSoulGems.size();
                        SKSE::log::debug("[inventory] charge {}: {} filled soul gem option(s) (current {:.1f}%)", index,
                            _soulGemCount, _capturedCurrentCharge);
                        Send({ { "soulGems",
                            { { "of", index },
                                { "currentCharge", _capturedCurrentCharge },
                                { "items", std::move(_capturedSoulGems) } } } });
                    } else {
                        _chargingWeapon = -1;
                        _soulGemCount = 0;
                        SKSE::log::debug("[inventory] charge {}: no filled soul gems", index);
                        Send({ { "soulGems", { { "of", index }, { "empty", true } } } });
                    }
                } else if (a_name == "recharge" && a_numbers.size() == 2) {
                    if (!ChargeRules::IsValidSoulGemChoice(a_numbers[0], _chargingWeapon, a_numbers[1], _soulGemCount)) {
                        SKSE::log::debug("[inventory] ignored invalid recharge weapon={} gem={} (expected weapon={}, gems={})",
                            a_numbers[0], a_numbers[1], _chargingWeapon, _soulGemCount);
                        return;
                    }
                    const auto beforeRev = Revision();
                    _chargingWeapon = -1;
                    _soulGemCount = 0;
                    SKSE::log::debug("[inventory] recharge weapon {} with soul gem option {}", a_numbers[0], a_numbers[1]);
                    const std::array args{ RE::GFxValue{ static_cast<double>(a_numbers[1]) } };
                    Act(static_cast<std::uint32_t>(a_numbers[0]), "ItemCardListCallback", args);
                    if (Revision() == beforeRev) {
                        if (auto* list = Data(a_menu).itemList) {
                            list->Update();
                        }
                    }
                }
            }

            void OnPrepare(RE::IMenu& a_menu) override
            {
                auto* movie = a_menu.uiMovie.get();
                if (!movie) {
                    return;
                }
                if (MyPreciousesLoaded()) {
                    InstallFingerSelectorHook(*movie);
                }
                if (!_cardInfoHandler) {
                    _cardInfoHandler = RE::make_gptr<CardInfoHandler>(*this);
                }
                if (Core::MovieCalls::Tap(*movie, "UpdateItemCardInfo", kKeptCardInfo, *_cardInfoHandler)) {
                    return;
                }
                auto& root = Data(a_menu).root;
                if (!root.IsObject()) {
                    return;
                }
                RE::GFxValue kept;
                if (root.GetMember(kKeptCardInfo, &kept) && !kept.IsUndefined()) {
                    return;
                }
                RE::GFxValue own;
                if (root.GetMember("UpdateItemCardInfo", &own) && !own.IsUndefined()) {
                    RE::GFxValue standIn;
                    movie->CreateFunction(&standIn, _cardInfoHandler.get());
                    root.SetMember(kKeptCardInfo, own);
                    root.SetMember("UpdateItemCardInfo", standIn);
                }
            }

            void OnUnprepare(RE::IMenu& a_menu) override
            {
                if (auto* movie = a_menu.uiMovie.get()) {
                    RemoveFingerSelectorHook(*movie);
                    Core::MovieCalls::Answer answer;
                    RE::GFxValue             kept;
                    if (Core::MovieCalls::Find(*movie, "UpdateItemCardInfo", answer) &&
                        answer.on.GetMember(kKeptCardInfo, &kept) && !kept.IsUndefined()) {
                        answer.on.SetMember(answer.name.c_str(), kept);
                        answer.on.DeleteMember(kKeptCardInfo);
                    } else if (auto& root = Data(a_menu).root;
                               root.IsObject() && root.GetMember(kKeptCardInfo, &kept) && !kept.IsUndefined()) {
                        root.SetMember("UpdateItemCardInfo", kept);
                        root.DeleteMember(kKeptCardInfo);
                    }
                }
                OnClearState();
                OnMenuClosed();
            }

            void OnClearState() override
            {
                _expectingSoulGems = false;
                _capturedList = false;
                _capturedSoulGems = Core::Json::array();
                _capturedCurrentCharge = 0.0;
                _chargingWeapon = -1;
                _soulGemCount = 0;
            }

            void OnMenuClosed() override
            {
                _fingerOpen = false;
                _fingerDraft = {};
            }

        private:
            class CardInfoHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit CardInfoHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (_menu._expectingSoulGems && a_params.argCount >= 1) {
                        double     currentCharge = 0.0;
                        Core::Json items = Core::Json::array();
                        if (ExtractSoulGemList(a_params.args[0], currentCharge, items)) {
                            _menu._capturedCurrentCharge = currentCharge;
                            _menu._capturedSoulGems = std::move(items);
                            _menu._capturedList = true;
                            return;
                        }
                    }
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptCardInfo, a_params.retVal, a_params.args, a_params.argCount);
                    }
                }

            private:
                Menu& _menu;
            };

            class NoOpHandler final : public RE::GFxFunctionHandler
            {
            public:
                void Call(Params&) override {}
            };

            class FingerLabelsHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit FingerLabelsHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    const auto str = [&](std::uint32_t i) -> std::string {
                        return i < a_params.argCount && a_params.args && a_params.args[i].IsString()
                                   ? a_params.args[i].GetString()
                                   : "";
                    };
                    _menu._fingerDraft.title = str(0);
                    _menu._fingerDraft.ringName = str(1);
                    _menu._fingerDraft.fingerHeader = str(2);
                    _menu._fingerDraft.equippedHeader = str(3);
                    _menu._fingerDraft.equipAction = str(4);
                    _menu._fingerDraft.cancelAction = str(5);
                }

            private:
                Menu& _menu;
            };

            class FingerRowHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit FingerRowHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (!a_params.args || a_params.argCount < 6) {
                        return;
                    }
                    FingerRow row;
                    row.index = a_params.args[0].IsNumber() ? static_cast<int>(a_params.args[0].GetNumber()) : 0;
                    row.target = a_params.args[1].IsNumber() ? static_cast<int>(a_params.args[1].GetNumber()) : 0;
                    row.finger = a_params.args[2].IsString() ? a_params.args[2].GetString() : "";
                    row.equipped = a_params.args[3].IsString() ? a_params.args[3].GetString() : "";
                    row.enabled = a_params.args[4].IsBool() && a_params.args[4].GetBool();
                    row.action = a_params.args[5].IsString() ? a_params.args[5].GetString() : "";
                    auto& rows = _menu._fingerDraft.rows;
                    if (const auto it = std::ranges::find(rows, row.index, &FingerRow::index); it != rows.end()) {
                        *it = std::move(row);
                    } else {
                        rows.push_back(std::move(row));
                        std::ranges::sort(rows, {}, &FingerRow::index);
                    }
                }

            private:
                Menu& _menu;
            };

            class FingerCommitHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit FingerCommitHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (a_params.args && a_params.argCount >= 1 && a_params.args[0].IsNumber()) {
                        _menu._fingerDraft.selectedIndex = static_cast<int>(a_params.args[0].GetNumber());
                    }
                    _menu._fingerOpen = true;
                    _menu.Send({ { "fingerSelect", _menu._fingerDraft.ToJson() } });
                }

            private:
                Menu& _menu;
            };

            class FingerRemoveHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit FingerRemoveHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (a_params.thisPtr) {
                        a_params.thisPtr->Invoke(kKeptRemoveClip, a_params.retVal, a_params.args, a_params.argCount);
                    }
                    if (_menu._fingerOpen) {
                        _menu._fingerOpen = false;
                        _menu._fingerDraft = {};
                        _menu.Send({ { "fingerSelect", nullptr } });
                    }
                }

            private:
                Menu& _menu;
            };

            class FingerLoadHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit FingerLoadHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (!a_params.movie || !a_params.thisPtr) {
                        return;
                    }
                    _menu._fingerDraft = {};
                    _menu.WireFingerClip(*a_params.movie, *a_params.thisPtr);
                    SKSE::GetTaskInterface()->AddTask([menu = &_menu] {
                        menu->Tell("MyPreciousesFingerSelect_LoadMenu");
                    });
                }

            private:
                Menu& _menu;
            };

            class CreateClipHandler final : public RE::GFxFunctionHandler
            {
            public:
                explicit CreateClipHandler(Menu& a_menu) :
                    _menu(a_menu)
                {}

                void Call(Params& a_params) override
                {
                    if (!a_params.thisPtr) {
                        return;
                    }
                    a_params.thisPtr->Invoke(kKeptCreateClip, a_params.retVal, a_params.args, a_params.argCount);
                    if (!a_params.movie || a_params.argCount < 1 || !a_params.args || !a_params.args[0].IsString()) {
                        return;
                    }
                    if (std::string_view{ a_params.args[0].GetString() } != kMpClipName) {
                        return;
                    }
                    RE::GFxValue clip;
                    if (a_params.retVal && a_params.retVal->IsObject()) {
                        clip = *a_params.retVal;
                    } else if (!a_params.movie->GetVariable(&clip, "_root.MyPreciousesFingerSelect_mc") || !clip.IsObject()) {
                        return;
                    }
                    _menu.EnsureFingerHandlers();
                    RE::GFxValue loadFn;
                    a_params.movie->CreateFunction(&loadFn, _menu._fingerLoadHandler.get());
                    clip.SetMember("loadMovie", loadFn);
                    _menu.WireFingerClip(*a_params.movie, clip);
                }

            private:
                Menu& _menu;
            };

            void EnsureFingerHandlers()
            {
                if (_createClipHandler) {
                    return;
                }
                _createClipHandler = RE::make_gptr<CreateClipHandler>(*this);
                _fingerLoadHandler = RE::make_gptr<FingerLoadHandler>(*this);
                _fingerNoOpHandler = RE::make_gptr<NoOpHandler>();
                _fingerLabelsHandler = RE::make_gptr<FingerLabelsHandler>(*this);
                _fingerRowHandler = RE::make_gptr<FingerRowHandler>(*this);
                _fingerCommitHandler = RE::make_gptr<FingerCommitHandler>(*this);
                _fingerRemoveHandler = RE::make_gptr<FingerRemoveHandler>(*this);
            }

            void WireFingerClip(RE::GFxMovie& a_movie, RE::GFxValue& a_clip)
            {
                EnsureFingerHandlers();
                auto setFn = [&](const char* a_name, RE::GFxFunctionHandler* a_handler) {
                    RE::GFxValue fn;
                    a_movie.CreateFunction(&fn, a_handler);
                    a_clip.SetMember(a_name, fn);
                };
                setFn("SetPlatform", _fingerNoOpHandler.get());
                setFn("SetLabels", _fingerLabelsHandler.get());
                setFn("SetRow", _fingerRowHandler.get());
                setFn("SetPreviewSource", _fingerNoOpHandler.get());
                setFn("CommitData", _fingerCommitHandler.get());
                setFn("RestoreFocus", _fingerNoOpHandler.get());

                RE::GFxValue keptRemove;
                if (!a_clip.GetMember(kKeptRemoveClip, &keptRemove) || keptRemove.IsUndefined()) {
                    RE::GFxValue ownRemove;
                    if (a_clip.GetMember("removeMovieClip", &ownRemove) && !ownRemove.IsUndefined()) {
                        a_clip.SetMember(kKeptRemoveClip, ownRemove);
                        setFn("removeMovieClip", _fingerRemoveHandler.get());
                    }
                }
            }

            void InstallFingerSelectorHook(RE::GFxMovieView& a_movie)
            {
                RE::GFxValue root;
                if (!a_movie.GetVariable(&root, "_root") || !root.IsObject()) {
                    return;
                }
                RE::GFxValue kept;
                if (root.GetMember(kKeptCreateClip, &kept) && !kept.IsUndefined()) {
                    return;
                }
                RE::GFxValue own;
                if (!root.GetMember("createEmptyMovieClip", &own) || own.IsUndefined()) {
                    return;
                }
                EnsureFingerHandlers();
                RE::GFxValue standIn;
                a_movie.CreateFunction(&standIn, _createClipHandler.get());
                if (root.SetMember(kKeptCreateClip, own)) {
                    root.SetMember("createEmptyMovieClip", standIn);
                }
            }

            void RemoveFingerSelectorHook(RE::GFxMovieView& a_movie)
            {
                RE::GFxValue root;
                RE::GFxValue kept;
                if (a_movie.GetVariable(&root, "_root") && root.IsObject() &&
                    root.GetMember(kKeptCreateClip, &kept) && !kept.IsUndefined()) {
                    root.SetMember("createEmptyMovieClip", kept);
                    root.DeleteMember(kKeptCreateClip);
                }
            }

            RE::GPtr<RE::GFxFunctionHandler> _cardInfoHandler;
            RE::GPtr<RE::GFxFunctionHandler> _createClipHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerLoadHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerNoOpHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerLabelsHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerRowHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerCommitHandler;
            RE::GPtr<RE::GFxFunctionHandler> _fingerRemoveHandler;
            mutable std::atomic<std::uint32_t> _mpModifierKey{ MyPreciousesRules::kDefaultModifierKey };
            bool                             _fingerOpen = false;
            FingerDraft                      _fingerDraft;
            bool                             _expectingSoulGems = false;
            bool                             _capturedList = false;
            double                           _capturedCurrentCharge = 0.0;
            Core::Json                       _capturedSoulGems = Core::Json::array();
            int                              _chargingWeapon = -1;
            std::size_t                      _soulGemCount = 0;

            static RE::InventoryMenu::RUNTIME_DATA& Data(RE::IMenu& a_menu)
            {
                return static_cast<RE::InventoryMenu&>(a_menu).GetRuntimeData();
            }

            static RE::ItemList::Item* Item(RE::IMenu& a_menu, std::uint32_t a_index)
            {
                return ListItem(Data(a_menu).itemList, a_index);
            }
        };

        Menu g_menu;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return Items::MakeSurface(g_menu, "Inventory", [] { return g_menu.Build(); }, [](RE::IMenu&) { return g_menu.Ready(); });
    }

    bool AllowFavoriteMisc()
    {
        return g_allowFavoriteMisc.load(std::memory_order_relaxed);
    }

    bool ProtectFavorites()
    {
        return g_protectFavorites.load(std::memory_order_relaxed);
    }
}
