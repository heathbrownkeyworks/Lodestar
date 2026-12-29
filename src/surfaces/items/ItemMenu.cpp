#include "surfaces/items/ItemMenu.h"

#include "core/InputMap.h"
#include "core/LoreBox.h"
#include "core/Preview3D.h"
#include "surfaces/hud/Art.h"
#include "surfaces/items/Equipped.h"

namespace Lodestar::Items
{
    namespace
    {
        // Marks a movie's list that answers for the page already.
        constexpr const char* kPrepared = "LodestarList";

        // Where the movie's own function is kept while Lodestar's has its name.
        constexpr const char* kKeptRefresh = "LodestarInvalidateListData";

        // How far above the list the movie's InvalidateListData is looked for. The game's movies and
        // SkyUI's have it on the clip that holds the list, one or two above.
        constexpr int kRefreshReach = 4;

        constexpr RE::FormID kMagicDisallowEnchanting = 0x000C27BD;  // Skyrim.esm

        // "known" when the player has already learned this weapon/armor enchantment, "learnable" when it can be
        // disenchanted to learn a new effect, or "" when unenchanted / non-disenchantable unique.
        const char* EnchantStatusOf(const RE::TESBoundObject& a_object, const RE::InventoryEntryData* a_entry)
        {
            const bool isGear = a_object.IsWeapon() || a_object.IsArmor();
            if (!isGear) {
                return "";
            }
            const RE::EnchantmentItem* ench = a_entry ? a_entry->GetEnchantment() : nullptr;
            if (!ench) {
                if (const auto* enchantable = a_object.As<RE::TESEnchantableForm>()) {
                    ench = enchantable->formEnchanting;
                }
            }
            if (!ench) {
                return "";
            }
            const auto* base = ench->data.baseEnchantment;
            const auto  isKnown = [](const RE::EnchantmentItem* a_item) {
                return a_item && (a_item->formFlags & RE::TESForm::RecordFlags::kKnown) != 0;
            };
            if (isKnown(ench) || isKnown(base)) {
                return "known";
            }
            static const auto* disallow = RE::TESForm::LookupByID<RE::BGSKeyword>(kMagicDisallowEnchanting);
            if (disallow) {
                if (ench->HasKeyword(disallow) || (base && base->HasKeyword(disallow))) {
                    return "";
                }
                if (const auto* kw = a_object.As<RE::BGSKeywordForm>(); kw && kw->HasKeyword(disallow)) {
                    return "";
                }
            }
            return "learnable";
        }

        struct SkillInfo
        {
            std::string name;
            const char* art = "";
        };

        SkillInfo BookSkillInfo(RE::ActorValue a_av)
        {
            const char* fallback = nullptr;
            const char* art = nullptr;
            switch (a_av) {
            case RE::ActorValue::kOneHanded:
                fallback = "One-Handed";
                art = "skill-one-handed";
                break;
            case RE::ActorValue::kTwoHanded:
                fallback = "Two-Handed";
                art = "skill-two-handed";
                break;
            case RE::ActorValue::kArchery:
                fallback = "Archery";
                art = "skill-archery";
                break;
            case RE::ActorValue::kBlock:
                fallback = "Block";
                art = "skill-block";
                break;
            case RE::ActorValue::kSmithing:
                fallback = "Smithing";
                art = "skill-smithing";
                break;
            case RE::ActorValue::kHeavyArmor:
                fallback = "Heavy Armor";
                art = "skill-heavy-armor";
                break;
            case RE::ActorValue::kLightArmor:
                fallback = "Light Armor";
                art = "skill-light-armor";
                break;
            case RE::ActorValue::kPickpocket:
                fallback = "Pickpocket";
                art = "skill-pickpocket";
                break;
            case RE::ActorValue::kLockpicking:
                fallback = "Lockpicking";
                art = "skill-lockpicking";
                break;
            case RE::ActorValue::kSneak:
                fallback = "Sneak";
                art = "skill-sneak";
                break;
            case RE::ActorValue::kAlchemy:
                fallback = "Alchemy";
                art = "skill-alchemy";
                break;
            case RE::ActorValue::kSpeech:
                fallback = "Speech";
                art = "skill-speech";
                break;
            case RE::ActorValue::kAlteration:
                fallback = "Alteration";
                art = "skill-alteration";
                break;
            case RE::ActorValue::kConjuration:
                fallback = "Conjuration";
                art = "skill-conjuration";
                break;
            case RE::ActorValue::kDestruction:
                fallback = "Destruction";
                art = "skill-destruction";
                break;
            case RE::ActorValue::kIllusion:
                fallback = "Illusion";
                art = "skill-illusion";
                break;
            case RE::ActorValue::kRestoration:
                fallback = "Restoration";
                art = "skill-restoration";
                break;
            case RE::ActorValue::kEnchanting:
                fallback = "Enchanting";
                art = "skill-enchanting";
                break;
            default:
                return {};
            }
            std::string name = fallback;
            if (const auto* info = RE::ActorValueList::GetActorValueInfo(a_av)) {
                if (const char* full = info->GetFullName(); full && *full) {
                    name = full;
                }
            }
            return { std::move(name), art };
        }
    }

    // Answers the game when it reads the list's selectedIndex.
    class ItemMenu::SelectedHandler : public RE::GFxFunctionHandler
    {
    public:
        explicit SelectedHandler(ItemMenu& a_menu) :
            _menu(a_menu)
        {}

        void Call(Params& a_params) override { a_params.retVal->SetNumber(_menu._selected); }

    private:
        ItemMenu& _menu;
    };

    // Stands in for the movie's InvalidateListData, which the game calls after it has listed the items again:
    // something was used, dropped, picked up. The movie's own runs first; then nothing is selected until the
    // page, sent the new list, says what is. Places in the list are not kept across this.
    class ItemMenu::RefreshHandler : public RE::GFxFunctionHandler
    {
    public:
        explicit RefreshHandler(ItemMenu& a_menu) :
            _menu(a_menu)
        {}

        void Call(Params& a_params) override
        {
            if (a_params.thisPtr) {
                a_params.thisPtr->Invoke(kKeptRefresh, a_params.retVal, a_params.args, a_params.argCount);
            }
            if (!_menu._running.load() || !_menu._shadow.Hidden()) {
                return;
            }
            _menu._selected = -1.0;
            ++_menu._revision;
            SKSE::GetTaskInterface()->AddTask([menu = &_menu] { menu->Relisted(); });
        }

    private:
        ItemMenu& _menu;
    };

    // The pad comes as actions: the page needs the buttons no key stands for.
    ItemMenu::ItemMenu(const char* a_id, std::string_view a_menu) :
        _id(a_id), _shadow(a_menu), _shell(a_id, _shadow, *this, Core::MenuShell::Pad::kActions, "items")
    {}

    bool ItemMenu::Start(RE::UI::Create_t* a_builder, Core::Shadow::WantsFn a_ready)
    {
        if (!_shell.Start()) {
            return false;
        }
        if (!_shadow.Install(a_builder, a_ready)) {
            _shell.Stop();
            return false;
        }
        _running = true;
        return true;
    }

    void ItemMenu::Stop()
    {
        _running = false;
        if (_padHeld) {
            Core::Preview3D::ResetZoom();
            Core::Preview3D::ReleasePad();
            _padHeld = false;
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            if (const auto menu = ui->GetMenu(_shadow.Menu())) {
                Unprepare(*menu);
            }
        }
        _shell.Stop();
        _shadow.Remove();
    }

    // The keys that close the menu as the game's own does, besides the shell's: for a menu of the Tab menu's,
    // the key that opens it and the Tab menu's. Read on the engine's input thread.
    Core::Json ItemMenu::State()
    {
        Core::Json  state = Page();
        Core::Json  keys = Core::Json::array();
        const auto* events = RE::UserEvents::GetSingleton();
        if (const auto* open = events ? OpenEvent(*events) : nullptr) {
            const auto gameplay = RE::UserEvents::INPUT_CONTEXT_ID::kGameplay;
            for (const RE::BSFixedString* event : { open, &events->tweenMenu }) {
                for (const auto& key : Core::InputMap::Keys(gameplay, *event)) {
                    keys.push_back(key);
                }
            }
        }
        state["menu"] = _id;
        state["model"] = Model();
        state["closeKeys"] = std::move(keys);
        return state;
    }

    // Each item has, besides its place in the game's list, the fields the game's movie draws from:
    //   text        its name
    //   count       how many
    //   equipState  0 not in use, 1 worn or in use, 2 left hand, 3 right hand, 4 both hands
    //   favorite    it is a favorite
    //   enabled     the game lets the player use it
    //   filter      the game's flags for the categories it is listed under
    //   type        its form type, as the game numbers them
    //   value, weight
    //   mine        the player has it; not, in a menu that lists what someone or something else has too
    //   stolen      it belongs to someone else (HudArt::Stolen)
    //   tint        "enchanted" or "consumable": the colour its name is drawn in (HudArt::Tint). Left out for
    //               the rest
    //   consumableClass "Alcohol", "Drink", "Food", "Poison" or "Potion" for RE::AlchemyItem rows
    //   read          true when the item is a book the player has already read
    //   teachesSkill  skill name when the item is a skill book (with skillArt naming its painted skill icon)
    //   enchantStatus "known" or "learnable" for enchanted weapons/armor whose effect is known or disenchantable
    //   quest         true when the item is bound to an active quest (InventoryEntryData::IsQuestObject)
    Core::Json ItemMenu::ListRows(RE::ItemList* a_list)
    {
        static const bool myPreciousesLoaded = REX::W32::GetModuleHandleW(L"MyPreciouses.dll") != nullptr;
        Core::Json        rows = Core::Json::array();
        auto*             player = RE::PlayerCharacter::GetSingleton();
        const auto        me = player ? player->GetHandle().native_handle() : 0;
        for (std::uint32_t i = 0; a_list && i < a_list->items.size(); ++i) {
            auto* item = a_list->items[i];
            if (!item) {
                continue;
            }
            auto&       data = item->data;
            const auto* entry = data.objDesc;
            const auto* object = entry ? entry->object : nullptr;
            const char* name = data.GetName();
            std::string rowText = name ? name : "";
            int         equipState = data.GetEquipState();
            if (myPreciousesLoaded && object && item->obj.IsObject()) {
                if (const auto* armor = object->As<RE::TESObjectARMO>();
                    armor && armor->HasPartOf(RE::BIPED_MODEL::BipedObjectSlot::kRing)) {
                    RE::GFxValue selKind;
                    if (item->obj.GetMember("myPreciousesSelectionKind", &selKind) && !selKind.IsUndefined()) {
                        RE::GFxValue es;
                        if (item->obj.GetMember("equipState", &es) && es.IsNumber()) {
                            equipState = static_cast<int>(es.GetNumber());
                        }
                        RE::GFxValue txt;
                        if (item->obj.GetMember("text", &txt) && txt.IsString()) {
                            if (const char* stamped = txt.GetString(); stamped && *stamped) {
                                rowText = stamped;
                            }
                        }
                    }
                }
            }
            Core::Json row{
                { "index", i },
                { "text", std::move(rowText) },
                { "count", data.GetCount() },
                { "equipState", equipState },
                { "favorite", data.GetFavorite() != 0 },
                { "enabled", data.GetEnabled() },
                { "filter", data.GetFilterFlag() },
                { "type", object ? std::to_underlying(object->GetFormType()) : 0 },
                { "value", entry ? entry->GetValue() : 0 },
                { "weight", entry ? entry->GetWeight() : 0.0f },
                { "mine", data.owner == me },
                { "stolen", data.objDesc && HudArt::Stolen(*data.objDesc) },
            };
            if (object) {
                if (const char* art = HudArt::ObjectArt(*object); art && *art) {
                    row["art"] = art;
                }
                if (const char* tint = HudArt::Tint(*object, entry); *tint) {
                    row["tint"] = tint;
                }
                if (const auto* armor = object->As<RE::TESObjectARMO>()) {
                    row["armorClass"] = HudArt::ArmorClassLabel(*armor);
                }
                if (const auto* potion = object->As<RE::AlchemyItem>()) {
                    row["consumableClass"] = HudArt::ConsumableClassLabel(*potion);
                }
                if (const char* status = EnchantStatusOf(*object, entry); *status) {
                    row["enchantStatus"] = status;
                }
                if (const auto* book = object->As<RE::TESObjectBOOK>()) {
                    row["bookClass"] = HudArt::BookClassLabel(*book);
                    if (book->IsRead()) {
                        row["read"] = true;
                    }
                    if (!book->TeachesSpell()) {
                        row["readableBook"] = true;
                    }
                    if (book->TeachesSkill()) {
                        if (auto skill = BookSkillInfo(book->GetSkill()); !skill.name.empty()) {
                            row["teachesSkill"] = std::move(skill.name);
                            if (skill.art && *skill.art) {
                                row["skillArt"] = skill.art;
                            }
                        }
                    }
                }
                if (const auto* misc = object->As<RE::TESObjectMISC>()) {
                    if (const auto kind = HudArt::MiscKind(*misc); kind != ItemTypeRules::MiscKind::kMisc) {
                        row["miscClass"] = ItemTypeRules::MiscLabelOf(kind);
                    }
                }
            }
            if (entry && entry->IsQuestObject()) {
                row["quest"] = true;
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }

    RE::ItemList::Item* ItemMenu::ListItem(RE::ItemList* a_list, std::uint32_t a_index)
    {
        return a_list && a_index < a_list->items.size() ? a_list->items[a_index] : nullptr;
    }

    // Makes the open menu's movie answer for the page, once for each movie. False when the movie would not:
    // better nothing done than the wrong item.
    bool ItemMenu::Prepare(RE::IMenu& a_menu)
    {
        auto*         movie = a_menu.uiMovie.get();
        RE::GFxValue* list = movie ? List(a_menu) : nullptr;
        if (!list || !list->IsObject()) {
            SKSE::log::warn("[{}] the game's menu has no item list to drive", _id);
            return false;
        }
        RE::GFxValue marked;
        if (list->GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
            return true;
        }
        if (!_selectedHandler) {
            _selectedHandler = RE::make_gptr<SelectedHandler>(*this);
            _refreshHandler = RE::make_gptr<RefreshHandler>(*this);
        }

        // Checked with a number no list would answer with.
        constexpr double kProbe = -2.0;
        RE::GFxValue     getter;
        movie->CreateFunction(&getter, _selectedHandler.get());
        _selected = kProbe;
        const RE::GFxValue property[]{ RE::GFxValue{ "selectedIndex" }, getter, RE::GFxValue{ nullptr } };
        RE::GFxValue       seen;
        const bool         held = list->Invoke("addProperty", nullptr, property, std::size(property)) &&
                                  list->GetMember("selectedIndex", &seen) && seen.IsNumber() && seen.GetNumber() == kProbe;
        _selected = -1.0;
        if (!held) {
            SKSE::log::warn("[{}] the movie's list would not answer with the page's selection", _id);
            list->DeleteMember("selectedIndex");
            return false;
        }
        list->SetMember(kPrepared, RE::GFxValue{ true });

        // The game's word that it has listed the items again, on the list or on a clip that holds it.
        RE::GFxValue at = *list;
        bool         told = false;
        for (int level = 0; level <= kRefreshReach && !told; ++level) {
            RE::GFxValue own;
            if (at.GetMember("InvalidateListData", &own) && !own.IsUndefined()) {
                RE::GFxValue standIn;
                movie->CreateFunction(&standIn, _refreshHandler.get());
                told = at.SetMember(kKeptRefresh, own) && at.SetMember("InvalidateListData", standIn);
                SKSE::log::debug("[{}] the movie's InvalidateListData is {} above its list", _id, level);
                break;
            }
            RE::GFxValue parent;
            if (!at.GetMember("_parent", &parent) || !parent.IsObject()) {
                break;
            }
            at = parent;
        }
        if (!told) {
            SKSE::log::warn("[{}] the movie has no InvalidateListData near its list: the page asks for the list itself", _id);
        }
        OnPrepare(a_menu);
        return true;
    }

    // Restores the open menu's movie hooks when the surface is disabled live so the vanilla/SkyUI movie works again.
    void ItemMenu::Unprepare(RE::IMenu& a_menu)
    {
        RE::GFxValue* list = a_menu.uiMovie ? List(a_menu) : nullptr;
        if (!list || !list->IsObject()) {
            return;
        }
        RE::GFxValue marked;
        if (!list->GetMember(kPrepared, &marked) || marked.IsUndefined()) {
            return;
        }
        list->DeleteMember("selectedIndex");
        list->DeleteMember(kPrepared);
        RE::GFxValue at = *list;
        for (int level = 0; level <= kRefreshReach; ++level) {
            RE::GFxValue kept;
            if (at.GetMember(kKeptRefresh, &kept) && !kept.IsUndefined()) {
                at.SetMember("InvalidateListData", kept);
                at.DeleteMember(kKeptRefresh);
                break;
            }
            RE::GFxValue parent;
            if (!at.GetMember("_parent", &parent) || !parent.IsObject()) {
                break;
            }
            at = parent;
        }
        OnUnprepare(a_menu);
    }

    void ItemMenu::SendRows(RE::IMenu& a_menu)
    {
        const auto rev = _revision.load();
        Core::Json rows = Rows(a_menu);
        SKSE::log::debug("[{}] {} items listed (rev {})", _id, rows.size(), rev);
        Core::Json update{ { "items", std::move(rows) }, { "rev", rev } };
        Also(a_menu, update);
        _shell.Update(update);
    }

    // Game thread, after the game has listed its items again.
    void ItemMenu::Relisted()
    {
        if (!_running.load() || !_shadow.Hidden()) {
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        if (const auto menu = ui ? ui->GetMenu(_shadow.Menu()) : nullptr) {
            SKSE::log::debug("[{}] the game listed its items again", _id);
            OnClearState();
            SendRows(*menu);
        }
    }

    // The page's selection: the page gets the item's card, and where the game shows a 3D model of the selected
    // item it shows this one's. No item takes the model away.
    void ItemMenu::Select(RE::IMenu& a_menu, int a_index)
    {
        const bool has = a_index >= 0 && Has(a_menu, static_cast<std::uint32_t>(a_index));
        _selected = has ? static_cast<double>(a_index) : -1.0;
        if (Model()) {
            if (Core::Preview3D::IsZoomed()) {
                Core::Preview3D::ResetZoom();
                _shell.Update({ { "zoomed", false } });
            }
            const RE::GFxValue shown[]{ RE::GFxValue{ has } };
            _shadow.Call("UpdateItem3D", shown);
        }
        if (has) {
            const auto idx = static_cast<std::uint32_t>(a_index);
            // The equipped items' cards first: Card() then leaves the game's card as its menu fills it.
            double     targetStat = -1.0;
            Core::Json targetEquipped = TargetCompared(a_menu, idx, targetStat);
            Core::Json equipped = Compared(a_menu, idx);
            Core::Json card = Card(a_menu, idx);
            if (card.is_object()) {
                const RE::TESForm*       form = nullptr;
                const RE::ExtraDataList* extra = nullptr;
                if (auto* item = Listed(a_menu, idx); item && item->data.objDesc && item->data.objDesc->object) {
                    form = item->data.objDesc->object;
                    if (item->data.objDesc->extraLists && !item->data.objDesc->extraLists->empty()) {
                        extra = item->data.objDesc->extraLists->front();
                    }
                } else {
                    form = CardForm(a_menu, idx);
                }
                if (std::string lore = LoreBox::ForForm(form, extra); !lore.empty()) {
                    card["lore"] = std::move(lore);
                }
            }
            if (spdlog::should_log(spdlog::level::debug)) {
                SKSE::log::debug("[{}] selected {}: {}", _id, a_index, card.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
            }
            Core::Json update{ { "card", std::move(card) }, { "of", a_index }, { "equipped", std::move(equipped) } };
            if (!targetEquipped.is_null()) {
                update["targetEquipped"] = std::move(targetEquipped);
            }
            if (targetStat >= 0.0) {
                update["targetStat"] = targetStat;
            }
            _shell.Update(update);
        }
    }

    // The Currently Equipped comparison for the item at a_index: what the player has equipped where it would go
    // (Equipped.h), with the card the game fills for that thing, and its name, icon, colour, base value and
    // weight as its row would have them. Null when there is nothing to compare it with.
    Core::Json ItemMenu::Compared(RE::IMenu& a_menu, std::uint32_t a_index)
    {
        auto* item = Listed(a_menu, a_index);
        auto* card = ItemCardOf(a_menu);
        auto* viewed = item ? item->data.objDesc : nullptr;
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!viewed || !card || !player) {
            return nullptr;
        }
        const bool mine = item->data.owner == player->GetHandle().native_handle();
        auto*      on = Equipped{}.For(*viewed, mine);
        if (!on || !on->object) {
            return nullptr;
        }
        card->SetItem(on, false);
        return EquippedRow(*on, Plain(card->obj));
    }

    void ItemMenu::Tell(const char* a_callback, std::span<const RE::GFxValue> a_arguments)
    {
        _shadow.Call(a_callback, a_arguments);
    }

    void ItemMenu::Act(std::uint32_t a_index, const char* a_callback, std::span<const RE::GFxValue> a_arguments)
    {
        _selected = static_cast<double>(a_index);
        Tell(a_callback, a_arguments);
    }

    // ItemSelect, with no argument when the player picks the item, or with the hand.
    void ItemMenu::Use(RE::IMenu& a_menu, std::uint32_t a_index, int a_hand, bool)
    {
        if (!Has(a_menu, a_index)) {
            return;
        }
        SKSE::log::debug("[{}] use {} (hand {})", _id, a_index, a_hand);
        if (a_hand < 0) {
            Act(a_index, "ItemSelect");
        } else {
            const RE::GFxValue hand[]{ RE::GFxValue{ static_cast<double>(a_hand) } };
            Act(a_index, "ItemSelect", hand);
        }
    }

    void ItemMenu::OnPage(std::string_view a_message)
    {
        if (!_running.load() || !_shadow.Hidden()) {
            return;
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(_shadow.Menu()) : nullptr;
        if (!menu || !Prepare(*menu)) {
            return;
        }
        // Optional trailing "@<rev>" guards index-based actions against a list rebuild in flight.
        if (const auto at = a_message.rfind('@'); at != std::string_view::npos) {
            std::uint64_t rev = 0;
            const auto    part = a_message.substr(at + 1);
            const auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), rev);
            if (ec != std::errc{} || ptr != part.data() + part.size() || rev != _revision.load()) {
                SKSE::log::debug("[{}] ignored stale action {} (current rev {})", _id, a_message, _revision.load());
                return;
            }
            a_message = a_message.substr(0, at);
        }
        // The numbers after the message's name.
        std::array<int, 3> numbers{ 0, 0, 0 };
        std::size_t        count = 0;
        const auto         bar = a_message.find('|');
        const auto         name = a_message.substr(0, bar);
        auto               rest = bar == a_message.npos ? std::string_view{} : a_message.substr(bar + 1);
        while (!rest.empty() && count < numbers.size()) {
            const auto next = rest.find('|');
            const auto part = rest.substr(0, next);
            if (std::from_chars(part.data(), part.data() + part.size(), numbers[count]).ec != std::errc{}) {
                return;
            }
            ++count;
            rest = next == rest.npos ? std::string_view{} : rest.substr(next + 1);
        }
        const auto index = static_cast<std::uint32_t>(numbers[0]);

        if (name == "items") {
            if (Model() && !_padHeld) {
                Core::Preview3D::AcquirePad();
                _padHeld = true;
            }
            SendRows(*menu);
        } else if (name == "previewRotate" && count == 2) {
            if (Model()) {
                Core::Preview3D::RotateMouse(numbers[0], numbers[1]);
            }
        } else if (name == "previewZoom") {
            if (Model()) {
                const bool zoomed = count >= 1 ? Core::Preview3D::SetZoom(numbers[0] != 0) : Core::Preview3D::ToggleZoom();
                _shell.Update({ { "zoomed", zoomed } });
            }
        } else if (name == "select" && count == 1) {
            Select(*menu, numbers[0]);
        } else if (count == 0) {
            Other(*menu, name, {});
        } else if (numbers[0] < 0) {
            return;
        } else if (name == "use" && (count == 2 || count == 3)) {
            Use(*menu, index, numbers[1], count == 3 && numbers[2] != 0);
        } else if (name == "fingerpick" && count == 2) {
            Other(*menu, name, std::span{ numbers }.first(count));
        } else if (name == "favorite" && count == 1) {
            if (Has(*menu, index)) {
                SKSE::log::debug("[{}] favorite {}", _id, index);
                Favorite(*menu, index);
            }
        } else if (Has(*menu, index)) {
            Other(*menu, name, std::span{ numbers }.first(count));
        }
    }

    // As the game's own movie leaves: the Tab menu behind it, where there is one, goes too.
    void ItemMenu::Close()
    {
        _selected = -1.0;
        OnClearState();
        if (_padHeld) {
            Core::Preview3D::ResetZoom();
            Core::Preview3D::ReleasePad();
            _padHeld = false;
        }
        const auto* events = RE::UserEvents::GetSingleton();
        if (events && OpenEvent(*events)) {
            _shadow.Call("CloseTweenMenu");
        }
        _shadow.Call("CloseMenu");
    }

    void ItemMenu::OnClosed()
    {
        _selected = -1.0;
        OnClearState();
        OnMenuClosed();
        if (_padHeld) {
            Core::Preview3D::ResetZoom();
            Core::Preview3D::ReleasePad();
            _padHeld = false;
        }
        if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(_shadow.Menu())) {
            if (const auto menu = ui->GetMenu(_shadow.Menu())) {
                Unprepare(*menu);
            }
        }
    }

    namespace
    {
        class ItemSurface : public Core::Surface
        {
        public:
            ItemSurface(ItemMenu& a_menu, const char* a_title, RE::UI::Create_t* a_builder, Core::Shadow::WantsFn a_ready) :
                _menu(a_menu), _title(a_title), _builder(a_builder), _ready(a_ready)
            {}

            std::string_view Id() const override { return _menu.Id(); }
            Core::Json       Defaults() const override { return _menu.SettingDefaults(); }
            Core::Json       Panel() const override
            {
                const Core::Json fields = _menu.SettingFields();
                if (fields.is_array() && !fields.empty()) {
                    return { { "title", _title }, { "fields", fields } };
                }
                return { { "title", _title } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[{}] not on VR: its menus are laid out differently and are not covered yet", _menu.Id());
                    return false;
                }
                _menu.ApplySettings(a_settings);
                return _menu.Start(_builder, _ready);
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override { _menu.Stop(); }

            void Configure(const Core::Json& a_settings) override { _menu.ApplySettings(a_settings); }

        private:
            ItemMenu&         _menu;
            const char*       _title;
            RE::UI::Create_t*     _builder;
            Core::Shadow::WantsFn _ready;
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface(ItemMenu& a_menu, const char* a_title, RE::UI::Create_t* a_builder,
        Core::Shadow::WantsFn a_ready)
    {
        return std::make_unique<ItemSurface>(a_menu, a_title, a_builder, a_ready);
    }
}
