#include <cctype>
#include <unordered_set>

#include "surfaces/mcm/Internal.h"
#include "surfaces/mcm/Mcm.h"

// SKI_ConfigBase's native functions (data/Source/Scripts/SKI_ConfigBase.psc). Each takes the mod's quest as self,
// works on that quest's page (Page.h) under the lock, and tells the menu what changed. What SkyUI's Error wrote
// to the Papyrus log goes to Lodestar's, with the mod's name.
namespace Lodestar::Mcm
{
    namespace
    {
        using Quest = RE::TESQuest;
        using namespace Detail;
        constexpr auto kClass = "SKI_ConfigBase";

        std::unordered_set<std::string> g_warnedDupStates;  // under Lock(), capped at 1024 entries

        std::string LowerAscii(std::string_view a_text)
        {
            std::string out{ a_text };
            for (auto& c : out) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return out;
        }

        std::string NameOf(const Quest* a_quest)
        {
            const std::scoped_lock lock{ Lock() };
            const auto*            entry = Find(a_quest->GetFormID());
            return entry ? entry->modName : std::format("{:08X}", a_quest->GetFormID());
        }

        void Error(const Quest* a_quest, const std::string& a_error)
        {
            if (!a_error.empty()) {
                SKSE::log::warn("[mcm] {}: {}", NameOf(a_quest), a_error);
            }
        }

        std::int32_t Add(Quest* a_self, Type a_type, const std::string& a_text, const std::string& a_strValue, float a_numValue,
            std::int32_t a_flags, const std::string& a_state = {})
        {
            if (!a_self) {
                return -1;
            }
            std::string  error;
            std::string  pageName;
            std::int32_t id = -1;
            {
                const std::scoped_lock lock{ Lock() };
                auto&                  page = PageOf(a_self->GetFormID());
                id = page.Add(a_type, a_text, a_strValue, a_numValue, a_flags, a_state, &error);
                if (!error.empty() && !a_state.empty()) {
                    pageName = page.Name();
                }
            }
            if (!error.empty() && !a_state.empty() && error.find("is already in use") != std::string::npos) {
                bool first = true;
                {
                    const std::scoped_lock lock{ Lock() };
                    const auto             key = std::format("{:08X}|{}|{}", a_self->GetFormID(), LowerAscii(pageName), LowerAscii(a_state));
                    if (g_warnedDupStates.contains(key)) {
                        first = false;
                    } else if (g_warnedDupStates.size() < 1024) {
                        g_warnedDupStates.insert(key);
                    }
                }
                if (!first) {
                    return id;
                }
            }
            Error(a_self, error);
            return id;
        }

        void Changed(Quest* a_self, std::optional<int> a_place, const std::string& a_error, bool a_noUpdate)
        {
            Error(a_self, a_error);
            if (a_place) {
                OptionsChanged(a_self->GetFormID(), *a_place, !a_noUpdate);
            }
        }

        void SetValue(Quest* a_self, std::int32_t a_option, Type a_type, std::optional<std::string> a_strValue, std::optional<float> a_numValue,
            bool a_noUpdate)
        {
            if (!a_self) {
                return;
            }
            std::string        error;
            std::optional<int> place;
            {
                const std::scoped_lock lock{ Lock() };
                const auto             text = a_strValue ? std::optional<std::string_view>{ *a_strValue } : std::nullopt;
                place = PageOf(a_self->GetFormID()).SetValue(a_option, a_type, text, a_numValue, &error);
            }
            Changed(a_self, place, error, a_noUpdate);
        }

        void SetRaw(Quest* a_self, std::int32_t a_index, std::optional<std::string> a_strValue, std::optional<float> a_numValue, bool a_noUpdate)
        {
            if (!a_self) {
                return;
            }
            std::string        error;
            std::optional<int> place;
            {
                const std::scoped_lock lock{ Lock() };
                const auto             text = a_strValue ? std::optional<std::string_view>{ *a_strValue } : std::nullopt;
                place = PageOf(a_self->GetFormID()).SetRaw(a_index, text, a_numValue, &error);
            }
            Changed(a_self, place, error, a_noUpdate);
        }

        // A dialog setter, heard only in its dialog's Open event, as SkyUI's.
        template <class F>
        void InDialog(Quest* a_self, Stage a_kind, const char* a_event, F&& a_set)
        {
            if (!a_self) {
                return;
            }
            {
                const std::scoped_lock lock{ Lock() };
                auto&                  page = PageOf(a_self->GetFormID());
                if (page.In(a_kind)) {
                    a_set(page.Dialog());
                    return;
                }
            }
            const std::string_view kind = a_kind == Stage::kSlider ? "slider" : a_kind == Stage::kMenu ? "menu" : a_kind == Stage::kColor ? "color" : "input";
            Error(a_self, std::format("Cannot set {} dialog params while outside {}()", kind, a_event));
        }

        // ---- Building a page ----

        void SetCursorFillMode(Quest* a_self, std::int32_t a_mode)
        {
            if (a_self) {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).SetCursorFillMode(a_mode);
            }
        }

        void SetCursorPosition(Quest* a_self, std::int32_t a_position)
        {
            if (a_self) {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).SetCursorPosition(a_position);
            }
        }

        std::int32_t AddEmptyOption(Quest* a_self) { return Add(a_self, Type::kEmpty, "", "", 0.0f, 0); }
        std::int32_t AddHeaderOption(Quest* a_self, std::string a_text, std::int32_t a_flags) { return Add(a_self, Type::kHeader, a_text, "", 0.0f, a_flags); }
        std::int32_t AddTextOption(Quest* a_self, std::string a_text, std::string a_value, std::int32_t a_flags) { return Add(a_self, Type::kText, a_text, a_value, 0.0f, a_flags); }
        std::int32_t AddToggleOption(Quest* a_self, std::string a_text, bool a_checked, std::int32_t a_flags) { return Add(a_self, Type::kToggle, a_text, "", a_checked ? 1.0f : 0.0f, a_flags); }
        std::int32_t AddSliderOption(Quest* a_self, std::string a_text, float a_value, std::string a_format, std::int32_t a_flags) { return Add(a_self, Type::kSlider, a_text, a_format, a_value, a_flags); }
        std::int32_t AddMenuOption(Quest* a_self, std::string a_text, std::string a_value, std::int32_t a_flags) { return Add(a_self, Type::kMenu, a_text, a_value, 0.0f, a_flags); }
        std::int32_t AddColorOption(Quest* a_self, std::string a_text, std::int32_t a_color, std::int32_t a_flags) { return Add(a_self, Type::kColor, a_text, "", static_cast<float>(Memory::MaskColorInt(a_color)), a_flags); }
        std::int32_t AddKeyMapOption(Quest* a_self, std::string a_text, std::int32_t a_key, std::int32_t a_flags) { return Add(a_self, Type::kKeyMap, a_text, "", static_cast<float>(a_key), a_flags); }
        std::int32_t AddInputOption(Quest* a_self, std::string a_text, std::string a_value, std::int32_t a_flags) { return Add(a_self, Type::kInput, a_text, a_value, 0.0f, a_flags); }

        void AddTextOptionST(Quest* a_self, std::string a_state, std::string a_text, std::string a_value, std::int32_t a_flags) { Add(a_self, Type::kText, a_text, a_value, 0.0f, a_flags, a_state); }
        void AddToggleOptionST(Quest* a_self, std::string a_state, std::string a_text, bool a_checked, std::int32_t a_flags) { Add(a_self, Type::kToggle, a_text, "", a_checked ? 1.0f : 0.0f, a_flags, a_state); }
        void AddSliderOptionST(Quest* a_self, std::string a_state, std::string a_text, float a_value, std::string a_format, std::int32_t a_flags) { Add(a_self, Type::kSlider, a_text, a_format, a_value, a_flags, a_state); }
        void AddMenuOptionST(Quest* a_self, std::string a_state, std::string a_text, std::string a_value, std::int32_t a_flags) { Add(a_self, Type::kMenu, a_text, a_value, 0.0f, a_flags, a_state); }
        void AddColorOptionST(Quest* a_self, std::string a_state, std::string a_text, std::int32_t a_color, std::int32_t a_flags) { Add(a_self, Type::kColor, a_text, "", static_cast<float>(Memory::MaskColorInt(a_color)), a_flags, a_state); }
        void AddKeyMapOptionST(Quest* a_self, std::string a_state, std::string a_text, std::int32_t a_key, std::int32_t a_flags) { Add(a_self, Type::kKeyMap, a_text, "", static_cast<float>(a_key), a_flags, a_state); }
        void AddInputOptionST(Quest* a_self, std::string a_state, std::string a_text, std::string a_value, std::int32_t a_flags) { Add(a_self, Type::kInput, a_text, a_value, 0.0f, a_flags, a_state); }

        std::int32_t AddOption(Quest* a_self, std::int32_t a_type, std::string a_text, std::string a_strValue, float a_numValue, std::int32_t a_flags)
        {
            return Add(a_self, static_cast<Type>(a_type), a_text, a_strValue, a_numValue, a_flags);
        }

        void AddOptionST(Quest* a_self, std::string a_state, std::int32_t a_type, std::string a_text, std::string a_strValue, float a_numValue, std::int32_t a_flags)
        {
            Add(a_self, static_cast<Type>(a_type), a_text, a_strValue, a_numValue, a_flags, a_state);
        }

        void LoadCustomContent(Quest* a_self, std::string a_source, float a_x, float a_y)
        {
            if (!a_self) {
                return;
            }
            bool building = false;
            {
                const std::scoped_lock lock{ Lock() };
                auto&                  page = PageOf(a_self->GetFormID());
                page.LoadContent(a_source, a_x, a_y);
                building = page.Building();
            }
            if (!building) {
                Tell(a_self->GetFormID(), [form = a_self->GetFormID()] { return Json{ { "page", PageJson(form) } }; });
            }
        }

        void UnloadCustomContent(Quest* a_self)
        {
            if (!a_self) {
                return;
            }
            bool building = false;
            {
                const std::scoped_lock lock{ Lock() };
                auto&                  page = PageOf(a_self->GetFormID());
                page.UnloadContent();
                building = page.Building();
            }
            if (!building) {
                Tell(a_self->GetFormID(), [form = a_self->GetFormID()] { return Json{ { "page", PageJson(form) } }; });
            }
        }

        // ---- Changing the page while it is shown ----

        void SetTitleText(Quest* a_self, std::string a_text)
        {
            if (!a_self) {
                return;
            }
            {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).SetTitle(a_text);
            }
            Tell(a_self->GetFormID(), [text = std::move(a_text)] { return Json{ { "title", Translated(text) } }; });
        }

        void SetInfoText(Quest* a_self, std::string a_text)
        {
            if (a_self) {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).SetInfo(a_text);
            }
        }

        void SetOptionFlags(Quest* a_self, std::int32_t a_option, std::int32_t a_flags, bool a_noUpdate)
        {
            if (!a_self) {
                return;
            }
            std::string        error;
            std::optional<int> place;
            {
                const std::scoped_lock lock{ Lock() };
                place = PageOf(a_self->GetFormID()).SetFlags(a_option, a_flags, &error);
            }
            Changed(a_self, place, error, a_noUpdate);
        }

        void SetTextOptionValue(Quest* a_self, std::int32_t a_option, std::string a_value, bool a_noUpdate) { SetValue(a_self, a_option, Type::kText, a_value, std::nullopt, a_noUpdate); }
        void SetToggleOptionValue(Quest* a_self, std::int32_t a_option, bool a_checked, bool a_noUpdate) { SetValue(a_self, a_option, Type::kToggle, std::nullopt, a_checked ? 1.0f : 0.0f, a_noUpdate); }
        void SetSliderOptionValue(Quest* a_self, std::int32_t a_option, float a_value, std::string a_format, bool a_noUpdate) { SetValue(a_self, a_option, Type::kSlider, a_format, a_value, a_noUpdate); }
        void SetMenuOptionValue(Quest* a_self, std::int32_t a_option, std::string a_value, bool a_noUpdate) { SetValue(a_self, a_option, Type::kMenu, a_value, std::nullopt, a_noUpdate); }
        void SetColorOptionValue(Quest* a_self, std::int32_t a_option, std::int32_t a_color, bool a_noUpdate) { SetValue(a_self, a_option, Type::kColor, std::nullopt, static_cast<float>(Memory::MaskColorInt(a_color)), a_noUpdate); }
        void SetKeyMapOptionValue(Quest* a_self, std::int32_t a_option, std::int32_t a_key, bool a_noUpdate) { SetValue(a_self, a_option, Type::kKeyMap, std::nullopt, static_cast<float>(a_key), a_noUpdate); }
        void SetInputOptionValue(Quest* a_self, std::int32_t a_option, std::string a_value, bool a_noUpdate) { SetValue(a_self, a_option, Type::kInput, a_value, std::nullopt, a_noUpdate); }

        void SetOptionValues(Quest* a_self, std::int32_t a_index, std::string a_strValue, float a_numValue, bool a_noUpdate) { SetRaw(a_self, a_index, a_strValue, a_numValue, a_noUpdate); }
        void SetOptionStrValue(Quest* a_self, std::int32_t a_index, std::string a_strValue, bool a_noUpdate) { SetRaw(a_self, a_index, a_strValue, std::nullopt, a_noUpdate); }
        void SetOptionNumValue(Quest* a_self, std::int32_t a_index, float a_numValue, bool a_noUpdate) { SetRaw(a_self, a_index, std::nullopt, a_numValue, a_noUpdate); }

        // ---- Dialogs ----

        void SetSliderDialogStartValue(Quest* a_self, float a_value) { InDialog(a_self, Stage::kSlider, "OnOptionSliderOpen", [&](DialogSettings& d) { d.sliderStart = a_value; }); }
        void SetSliderDialogDefaultValue(Quest* a_self, float a_value) { InDialog(a_self, Stage::kSlider, "OnOptionSliderOpen", [&](DialogSettings& d) { d.sliderDefault = a_value; }); }
        void SetSliderDialogInterval(Quest* a_self, float a_value) { InDialog(a_self, Stage::kSlider, "OnOptionSliderOpen", [&](DialogSettings& d) { d.sliderInterval = a_value; }); }
        void SetSliderDialogRange(Quest* a_self, float a_min, float a_max)
        {
            InDialog(a_self, Stage::kSlider, "OnOptionSliderOpen", [&](DialogSettings& d) {
                d.sliderMin = a_min;
                d.sliderMax = a_max;
            });
        }
        void SetMenuDialogStartIndex(Quest* a_self, std::int32_t a_value) { InDialog(a_self, Stage::kMenu, "OnOptionMenuOpen", [&](DialogSettings& d) { d.menuStart = a_value; }); }
        void SetMenuDialogDefaultIndex(Quest* a_self, std::int32_t a_value) { InDialog(a_self, Stage::kMenu, "OnOptionMenuOpen", [&](DialogSettings& d) { d.menuDefault = a_value; }); }
        void SetMenuDialogOptions(Quest* a_self, std::vector<std::string> a_options) { InDialog(a_self, Stage::kMenu, "OnOptionMenuOpen", [&](DialogSettings& d) { d.menuOptions = std::move(a_options); }); }
        void SetColorDialogStartColor(Quest* a_self, std::int32_t a_color) { InDialog(a_self, Stage::kColor, "OnOptionColorOpen", [&](DialogSettings& d) { d.colorStart = static_cast<std::int32_t>(Memory::MaskColorInt(a_color)); }); }
        void SetColorDialogDefaultColor(Quest* a_self, std::int32_t a_color) { InDialog(a_self, Stage::kColor, "OnOptionColorOpen", [&](DialogSettings& d) { d.colorDefault = static_cast<std::int32_t>(Memory::MaskColorInt(a_color)); }); }
        void SetInputDialogStartText(Quest* a_self, std::string a_text) { InDialog(a_self, Stage::kInput, "OnOptionInputOpen", [&](DialogSettings& d) { d.inputText = std::move(a_text); }); }

        // SkyUI's buffers, which Lodestar keeps in the page instead.
        void ClearOptionBuffers(Quest*) {}
        void WriteOptionBuffers(Quest*) {}

        // ---- Lodestar's own ----

        // The script's ModName and Pages, read from it now: auto properties, so the object holds them.
        void Register(RE::BSScript::IVirtualMachine* a_vm, RE::VMStackID, Quest* a_self)
        {
            if (!a_vm || !a_self) {
                return;
            }
            auto*      policy = a_vm->GetObjectHandlePolicy();
            const auto handle = policy ? policy->GetHandleForObject(Quest::FORMTYPE, a_self) : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            if (!handle || !a_vm->FindBoundObject(handle, kClass, object) || !object) {
                SKSE::log::warn("[mcm] {:08X} asked to register, but its script was not found on it", a_self->GetFormID());
                return;
            }
            // An MCM Helper menu's name and pages come from its config, read once per load. Its script's ModName
            // stays the config folder name so BSA-packed configs are still found on later sessions.
            std::string modName;
            if (auto helperName = LoadHelper(a_self, object); helperName && !helperName->empty()) {
                modName = std::move(*helperName);
            } else if (const auto* name = object->GetProperty("ModName"); name && name->IsString()) {
                modName = name->GetString();
            }
            std::vector<std::string> pages;
            if (const auto* list = object->GetProperty("Pages"); list && list->IsArray()) {
                if (const auto array = list->GetArray()) {
                    for (std::uint32_t i = 0; i < array->size(); ++i) {
                        const auto& page = (*array)[i];
                        pages.emplace_back(page.IsString() ? std::string{ page.GetString() } : std::string{});
                    }
                }
            }
            const auto* file = a_self->GetFile(0);
            Registered(a_self->GetFormID(), handle, std::move(modName), file ? std::string{ file->GetFilename() } : std::string{}, std::move(pages));
        }

        bool MenuOpen(Quest* a_self) { return a_self && Showing(a_self->GetFormID()); }

        void ForcePageReset(Quest* a_self)
        {
            if (a_self) {
                ResetPage(a_self->GetFormID());
            }
        }

        std::string CurrentPage(Quest* a_self)
        {
            if (!a_self) {
                return {};
            }
            const std::scoped_lock lock{ Lock() };
            return PageOf(a_self->GetFormID()).Name();
        }

        std::int32_t PageNumber(Quest* a_self)
        {
            if (!a_self) {
                return 0;
            }
            const std::scoped_lock lock{ Lock() };
            return PageOf(a_self->GetFormID()).Number();
        }

        void BeginPage(Quest* a_self, std::string a_page, std::int32_t a_index)
        {
            if (!a_self) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            const auto*            entry = Find(a_self->GetFormID());
            PageOf(a_self->GetFormID()).Begin(a_page, a_index, entry ? entry->modName : std::string{});
        }

        void EndPage(Quest* a_self)
        {
            if (!a_self) {
                return;
            }
            {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).End();
            }
            PageBuilt(a_self->GetFormID());
        }

        std::string StateOfIndex(Quest* a_self, std::int32_t a_index)
        {
            if (!a_self) {
                return {};
            }
            const std::scoped_lock lock{ Lock() };
            return PageOf(a_self->GetFormID()).StateOf(a_index);
        }

        std::int32_t OptionOfState(Quest* a_self, std::string a_state)
        {
            if (!a_self) {
                return -1;
            }
            const std::scoped_lock lock{ Lock() };
            return PageOf(a_self->GetFormID()).OptionOf(a_state);
        }

        void BeginHighlight(Quest* a_self)
        {
            if (a_self) {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).SetInfo("");
            }
        }

        void EndHighlight(Quest* a_self)
        {
            if (a_self) {
                HighlightDone(a_self->GetFormID());
            }
        }

        void BeginDialog(Quest* a_self, std::int32_t a_kind, std::int32_t a_index)
        {
            if (a_self) {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).BeginDialog(static_cast<Stage>(a_kind), a_index);
            }
        }

        void EndDialog(Quest* a_self)
        {
            if (!a_self) {
                return;
            }
            {
                const std::scoped_lock lock{ Lock() };
                PageOf(a_self->GetFormID()).EndDialog();
            }
            DialogDone(a_self->GetFormID());
        }

        bool LodestarOpenMessage(Quest* a_self, std::string a_text, bool a_withCancel, std::string a_accept, std::string a_cancel)
        {
            return a_self && OpenMessage(a_self->GetFormID(), std::move(a_text), a_withCancel, std::move(a_accept), std::move(a_cancel));
        }

        bool LodestarMessageOpen(Quest*) { return MessageOpen(); }
        bool LodestarMessageResult(Quest*) { return MessageResult(); }
    }

    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) {
            return false;
        }
        // Callable from tasklets: these work only on Lodestar's own pages, under the lock, and tell the menu through
        // the task queue, so a script need not wait for the game's next frame for each. Without it every option a
        // page adds cost a frame (SkyUI built its pages in Papyrus arrays), and a 25-option page took half a second
        // to come back after a toggle. Lodestar_Register reads the script and the quest's file: it waits as before.
        const auto bind = [&](std::string_view a_name, auto a_function) { a_vm->RegisterFunction(a_name, kClass, a_function, true); };

        bind("SetCursorFillMode", SetCursorFillMode);
        bind("SetCursorPosition", SetCursorPosition);
        bind("AddEmptyOption", AddEmptyOption);
        bind("AddHeaderOption", AddHeaderOption);
        bind("AddTextOption", AddTextOption);
        bind("AddToggleOption", AddToggleOption);
        bind("AddSliderOption", AddSliderOption);
        bind("AddMenuOption", AddMenuOption);
        bind("AddColorOption", AddColorOption);
        bind("AddKeyMapOption", AddKeyMapOption);
        bind("AddInputOption", AddInputOption);
        bind("AddTextOptionST", AddTextOptionST);
        bind("AddToggleOptionST", AddToggleOptionST);
        bind("AddSliderOptionST", AddSliderOptionST);
        bind("AddMenuOptionST", AddMenuOptionST);
        bind("AddColorOptionST", AddColorOptionST);
        bind("AddKeyMapOptionST", AddKeyMapOptionST);
        bind("AddInputOptionST", AddInputOptionST);
        bind("AddOption", AddOption);
        bind("AddOptionST", AddOptionST);
        bind("LoadCustomContent", LoadCustomContent);
        bind("UnloadCustomContent", UnloadCustomContent);

        bind("SetTitleText", SetTitleText);
        bind("SetInfoText", SetInfoText);
        bind("SetOptionFlags", SetOptionFlags);
        bind("SetTextOptionValue", SetTextOptionValue);
        bind("SetToggleOptionValue", SetToggleOptionValue);
        bind("SetSliderOptionValue", SetSliderOptionValue);
        bind("SetMenuOptionValue", SetMenuOptionValue);
        bind("SetColorOptionValue", SetColorOptionValue);
        bind("SetKeyMapOptionValue", SetKeyMapOptionValue);
        bind("SetInputOptionValue", SetInputOptionValue);
        bind("SetOptionValues", SetOptionValues);
        bind("SetOptionStrValue", SetOptionStrValue);
        bind("SetOptionNumValue", SetOptionNumValue);

        bind("SetSliderDialogStartValue", SetSliderDialogStartValue);
        bind("SetSliderDialogDefaultValue", SetSliderDialogDefaultValue);
        bind("SetSliderDialogRange", SetSliderDialogRange);
        bind("SetSliderDialogInterval", SetSliderDialogInterval);
        bind("Lodestar_SetMenuDialogOptions", SetMenuDialogOptions);
        bind("SetMenuDialogStartIndex", SetMenuDialogStartIndex);
        bind("SetMenuDialogDefaultIndex", SetMenuDialogDefaultIndex);
        bind("SetColorDialogStartColor", SetColorDialogStartColor);
        bind("SetColorDialogDefaultColor", SetColorDialogDefaultColor);
        bind("SetInputDialogStartText", SetInputDialogStartText);

        bind("ClearOptionBuffers", ClearOptionBuffers);
        bind("WriteOptionBuffers", WriteOptionBuffers);

        a_vm->RegisterFunction("Lodestar_Register", kClass, Register);
        bind("Lodestar_MenuOpen", MenuOpen);
        bind("Lodestar_ForcePageReset", ForcePageReset);
        bind("Lodestar_CurrentPage", CurrentPage);
        bind("Lodestar_PageNumber", PageNumber);
        bind("Lodestar_BeginPage", BeginPage);
        bind("Lodestar_EndPage", EndPage);
        bind("Lodestar_StateOfIndex", StateOfIndex);
        bind("Lodestar_OptionOfState", OptionOfState);
        bind("Lodestar_BeginHighlight", BeginHighlight);
        bind("Lodestar_EndHighlight", EndHighlight);
        bind("Lodestar_BeginDialog", BeginDialog);
        bind("Lodestar_EndDialog", EndDialog);
        bind("Lodestar_OpenMessage", LodestarOpenMessage);
        bind("Lodestar_MessageOpen", LodestarMessageOpen);
        bind("Lodestar_MessageResult", LodestarMessageResult);

        SKSE::log::info("[mcm] SKI_ConfigBase's native functions are bound");
        return RegisterHelperNatives(a_vm);
    }
}
