#include "surfaces/journal/Tabs.h"

#include "core/Actions.h"
#include "core/InputMap.h"
#include "core/KeyNames.h"
#include "core/SettingsFile.h"
#include "core/Theme.h"
#include "surfaces/cheats/Model.h"
#include "surfaces/portraits/CustomImport.h"
#include "surfaces/portraits/ImageImport.h"
#include "surfaces/portraits/Portraits.h"
#include "surfaces/quickloot/Model.h"
#include "surfaces/widgets/Widgets.h"

// The system tab's Lodestar Settings page: every setting of Lodestar's, on a page for each of its parts (the part
// of the page, LodestarSettings.svelte, says which sections each page shows). General has the UI scale, Core's
// "scale" (Theme.h), which every page takes as soon as it changes and the settings file keeps. Every other
// setting is one the settings store describes (SettingsStore::Panel): each surface's on/off switch, and its own
// settings. The Journal's own switch is not among them: off, it would take away the way back to this page. The
// General page also has an entry, under the theme, that closes the Journal and opens the arrange view, where the
// HUD's parts and mods' widgets are moved (surfaces/widgets, Arrange.cpp).
namespace Lodestar::Journal::LodestarSettings
{
    namespace
    {
        Core::SettingsStore* g_settings = nullptr;
        std::string          g_lastBrowsePath;

        // The player and each party follower, so Lodestar Settings can offer per-character portrait retake.
        Core::Json PortraitEntries()
        {
            Core::Json list = Core::Json::array();
            if (!Portraits::On()) {
                return list;
            }
            const auto all = Portraits::PartyPortraits();
            for (std::size_t i = 0; i < all.size(); ++i) {
                const auto& p = all[i];
                list.push_back({ { "form", p.form }, { "name", p.name }, { "file", p.file }, { "player", i == 0 }, { "nearby", p.nearby },
                    { "pending", p.pending }, { "locked", p.locked }, { "custom", p.custom } });
            }
            return list;
        }

        // What the page shows: the UI scale with its bounds, the described settings with their values now, and the
        // party portraits list for per-character retake.
        Core::Json Answer()
        {
            const Core::Json core = g_settings->Get("core");
            return { { "values", { { "scale", Core::ScaleOf(core.value("scale", Core::Json{})) }, { "scaleMin", Core::kUiScaleMin },
                                     { "scaleMax", Core::kUiScaleMax }, { "scaleStep", Core::kUiScaleStep } } },
                { "settings", g_settings->Panel() }, { "portraits", PortraitEntries() } };
        }

        std::string StringOf(const Core::Json& a_json, const char* a_key)
        {
            const auto it = a_json.is_object() ? a_json.find(a_key) : a_json.end();
            return it != a_json.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }

        // The described field a_key of a_section, or null.
        Core::Json FieldOf(const Core::Json& a_panel, std::string_view a_section, std::string_view a_key)
        {
            for (const auto& section : a_panel) {
                if (StringOf(section, "section") != a_section || !section.contains("fields")) {
                    continue;
                }
                for (const auto& field : section["fields"]) {
                    if (StringOf(field, "key") == a_key) {
                        return field;
                    }
                }
            }
            return nullptr;
        }

        // The value of the section's other key setting, which a key may not share: empty for none.
        std::string OtherKey(const Core::Json& a_panel, std::string_view a_section, std::string_view a_key)
        {
            for (const auto& section : a_panel) {
                if (StringOf(section, "section") != a_section || !section.contains("fields")) {
                    continue;
                }
                for (const auto& field : section["fields"]) {
                    if (StringOf(field, "kind") == "key" && StringOf(field, "key") != a_key && field.contains("value") && field["value"].is_string()) {
                        return field["value"].get<std::string>();
                    }
                }
            }
            return {};
        }

        // The key setting waiting for a press, while one is.
        struct Reading
        {
            std::string section;
            std::string key;
            bool        combo = false;  // the field is described "combo": true, so Shift, Ctrl and Alt held with the key count
        };
        std::mutex             g_readLock;
        std::optional<Reading> g_reading;

        // The press read (a key's name; empty for a pad's or the mouse's) becomes the setting's value unless it
        // is refused, the page takes the keyboard back and is told. Game thread, on a task of its own: the sink
        // is taken off the input source here, never while the source is sending it an event.
        void Read(std::string a_name);

        // Whether the scan code is a Shift, Ctrl or Alt key, either side.
        bool IsModifier(std::uint32_t a_code)
        {
            return a_code == 0x2A || a_code == 0x36 || a_code == 0x1D || a_code == 0x9D || a_code == 0x38 || a_code == 0xB8;
        }

        // The name a press reads as: the key's name, or for a combination field the key with the Shift, Ctrl and
        // Alt keys held now (the system's key state, left and right alike), as Model::TextOf writes it.
        std::string NameOfPress(std::uint32_t a_code, bool a_combo)
        {
            const std::string key{ Core::KeyName(a_code) };
            if (!a_combo || key.empty()) {
                return key;
            }
            // The keyboard device's own IsPressed does not link (its vtable is not in CommonLib's build), so the
            // system's key state is asked; its virtual keys cover the left and the right key alike.
            const auto held = [](int a_virtualKey) { return (::GetAsyncKeyState(a_virtualKey) & 0x8000) != 0; };
            Cheats::Model::Combo combo{ 0, key };
            if (held(VK_SHIFT)) {
                combo.modifiers |= Cheats::Model::kShift;
            }
            if (held(VK_CONTROL)) {
                combo.modifiers |= Cheats::Model::kCtrl;
            }
            if (held(VK_MENU)) {
                combo.modifiers |= Cheats::Model::kAlt;
            }
            return Cheats::Model::TextOf(combo);
        }

        // Reads the next press while the page has lent the game the keyboard and the pad.
        class KeyRead final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_event || !waiting.load()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const bool wantCombo = combo.load();
                for (const RE::InputEvent* event = *a_event; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button || !button->IsDown()) {
                        continue;
                    }
                    // A combination is read at the press of its key, not of its modifiers: those are only looked at.
                    if (wantCombo && button->GetDevice() == RE::INPUT_DEVICE::kKeyboard && IsModifier(button->GetIDCode())) {
                        continue;
                    }
                    if (!waiting.exchange(false)) {
                        break;
                    }
                    // A press after the Journal closed (Tab in the game's own menu) is play, not a key to bind.
                    auto*       ui = RE::UI::GetSingleton();
                    const bool  open = ui && ui->IsMenuOpen(RE::JournalMenu::MENU_NAME);
                    std::string name = open && button->GetDevice() == RE::INPUT_DEVICE::kKeyboard ?
                                           NameOfPress(button->GetIDCode(), wantCombo) :
                                           std::string{};
                    SKSE::GetTaskInterface()->AddTask([name = std::move(name)] { Read(name); });
                    break;
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            std::atomic_bool waiting{ false };
            std::atomic_bool combo{ false };
        };

        KeyRead g_keyRead;

        void Read(std::string a_name)
        {
            if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                devices->RemoveEventSink(&g_keyRead);
            }
            g_keyRead.waiting = false;
            std::optional<Reading> reading;
            {
                const std::scoped_lock lock{ g_readLock };
                reading = std::move(g_reading);
                g_reading.reset();
            }
            if (reading) {
                if (auto* controls = RE::ControlMap::GetSingleton()) {
                    controls->AllowTextInput(false);
                }
            }
            if (!reading || !g_settings) {
                return;
            }

            const Core::Json         panel = g_settings->Panel();
            const auto*              events = RE::UserEvents::GetSingleton();
            const Core::Json         bound = events ? Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->activate) : Core::Json::array();
            std::vector<std::string> activate;
            for (const auto& key : bound) {
                if (key.is_string()) {
                    activate.push_back(key.get<std::string>());
                }
            }
            // A combination's key is what Escape would be; Activate's keys are refused only as a plain key.
            const auto combo = reading->combo ? Cheats::Model::ParseCombo(a_name) : std::nullopt;
            const bool plain = !combo || combo->modifiers == 0;
            if (a_name.empty() || a_name == "Escape" || (combo && combo->key == "Escape")) {
                SKSE::log::debug("[journal] {}.{}: no key read (Escape, a pad's or the mouse's): unchanged", reading->section, reading->key);
            } else if (QuickLoot::Refused(a_name, plain ? activate : std::vector<std::string>{}, OtherKey(panel, reading->section, reading->key))) {
                SKSE::log::info("[journal] {}.{}: {} is refused: it is Activate's or the section's other key", reading->section, reading->key, a_name);
            } else if (g_settings->Set(reading->section, reading->key, a_name)) {
                SKSE::log::info("[journal] {}.{} is now {}", reading->section, reading->key, a_name);
                Core::SettingsFile::Save();
            }
            Shell().TakeKeys();
            System::TellPage("lodestar", Answer());
        }

        // "readkey|{ section, key }": a key setting waits for the next press.
        void ReadKey(std::string_view a_which)
        {
            const Core::Json  which = Core::Json::parse(a_which, nullptr, false);
            const std::string section = StringOf(which, "section");
            const std::string key = StringOf(which, "key");
            const Core::Json  field = FieldOf(g_settings->Panel(), section, key);
            auto*             devices = RE::BSInputDeviceManager::GetSingleton();
            const bool        isCombo = field.is_object() && field.contains("combo") && field["combo"].is_boolean() && field["combo"].get<bool>();
            {
                const std::scoped_lock lock{ g_readLock };
                if (g_reading || !devices || !field.is_object() || StringOf(field, "kind") != "key") {
                    System::TellPage("lodestar", Answer());
                    return;
                }
                g_reading = Reading{ section, key, isCombo };
            }
            g_keyRead.combo = isCombo;
            g_keyRead.waiting = true;
            devices->AddEventSink(&g_keyRead);
            // As a text field has it, the game's own Journal under the page does not act on the key pressed:
            // Tab would close it, Enter would accept what its movie has selected.
            if (auto* controls = RE::ControlMap::GetSingleton()) {
                controls->AllowTextInput(true);
            }
            Shell().LendKeys();
        }
        // Custom Portraits screen messages ("cp|...").
        void OnCustomPortraits(std::string_view a_rest)
        {
            if (a_rest == "places") {
                const auto places = Portraits::QuickPlaces(Portraits::PortraitsFolder());
                Core::Json arr = Core::Json::array();
                for (const auto& place : places) {
                    arr.push_back({ { "id", place.id }, { "label", place.label }, { "path", place.path }, { "kind", place.kind } });
                }
                std::string startPath = g_lastBrowsePath;
                if (startPath.empty() && !places.empty()) {
                    startPath = places.front().path;
                }
                System::TellPage("lodestar",
                    { { "portraits", PortraitEntries() }, { "cp", { { "kind", "places" }, { "places", std::move(arr) }, { "startPath", startPath } } } });
                return;
            }
            if (a_rest == "cancel") {
                Portraits::ImageImport::CancelAll();
                return;
            }
            if (a_rest.starts_with("list|")) {
                const Core::Json req = Core::Json::parse(a_rest.substr(5), nullptr, false);
                if (!req.is_object()) {
                    return;
                }
                const std::uint64_t       reqId = req.value("req", std::uint64_t{ 0 });
                const std::string         path = StringOf(req, "path");
                const std::string         sortName = StringOf(req, "sort");
                const Portraits::BrowseSort sort = sortName == "newest" ? Portraits::BrowseSort::kNewest : Portraits::BrowseSort::kName;
                Portraits::ImageImport::CancelThumbnails();
                Portraits::ImageImport::RequestList(reqId, path, sort, [](std::uint64_t a_reqId, Portraits::DirectoryListing a_listing) {
                    if (a_listing.error.empty() && !a_listing.path.empty()) {
                        g_lastBrowsePath = a_listing.path;
                    }
                    Core::Json crumbs = Core::Json::array();
                    for (const auto& c : a_listing.crumbs) {
                        crumbs.push_back({ { "label", c.label }, { "path", c.path } });
                    }
                    Core::Json entries = Core::Json::array();
                    for (const auto& e : a_listing.entries) {
                        entries.push_back({ { "name", e.name }, { "path", e.path }, { "kind", e.kind }, { "ext", e.ext }, { "size", e.size },
                            { "modified", e.modified } });
                    }
                    System::TellPage("lodestar",
                        { { "cp", { { "kind", "list" }, { "req", a_reqId }, { "path", a_listing.path }, { "parent", a_listing.parent },
                                      { "isDrives", a_listing.isDrives }, { "crumbs", std::move(crumbs) }, { "entries", std::move(entries) },
                                      { "error", a_listing.error } } } });
                });
                return;
            }
            if (a_rest.starts_with("thumbs|")) {
                const Core::Json req = Core::Json::parse(a_rest.substr(7), nullptr, false);
                if (!req.is_object()) {
                    return;
                }
                const std::uint64_t      reqId = req.value("req", std::uint64_t{ 0 });
                std::vector<std::string> paths;
                if (const auto it = req.find("paths"); it != req.end() && it->is_array()) {
                    constexpr std::size_t kMaxBatch = 64;
                    paths.reserve((std::min)(it->size(), kMaxBatch));
                    for (const auto& item : *it) {
                        if (item.is_string() && paths.size() < kMaxBatch) {
                            paths.push_back(item.get<std::string>());
                        }
                    }
                }
                Portraits::ImageImport::RequestThumbnails(reqId, std::move(paths),
                    [](std::uint64_t a_reqId, std::string a_path, Portraits::ImageImport::EncodedPreview a_thumb) {
                        System::TellPage("lodestar",
                            { { "cp", { { "kind", "thumb" }, { "req", a_reqId }, { "path", a_path }, { "ok", a_thumb.ok }, { "src", a_thumb.dataUrl },
                                          { "width", a_thumb.width }, { "height", a_thumb.height } } } });
                    });
                return;
            }
            if (a_rest.starts_with("preview|")) {
                const Core::Json req = Core::Json::parse(a_rest.substr(8), nullptr, false);
                if (!req.is_object()) {
                    return;
                }
                const std::uint64_t reqId = req.value("req", std::uint64_t{ 0 });
                const std::string   path = StringOf(req, "path");
                if (path.empty()) {
                    return;
                }
                Portraits::ImageImport::RequestPreview(reqId, path,
                    [](std::uint64_t a_reqId, std::string a_path, Portraits::ImageImport::EncodedPreview a_preview) {
                        if (!a_preview.ok) {
                            SKSE::log::warn("[portraits] preview failed for {}: {}", a_path, a_preview.error);
                        }
                        System::TellPage("lodestar",
                            { { "cp", { { "kind", "preview" }, { "req", a_reqId }, { "path", a_path }, { "ok", a_preview.ok }, { "src", a_preview.dataUrl },
                                          { "width", a_preview.width }, { "height", a_preview.height }, { "error", a_preview.error } } } });
                    });
                return;
            }
            if (a_rest.starts_with("import|")) {
                const Core::Json req = Core::Json::parse(a_rest.substr(7), nullptr, false);
                if (!req.is_object()) {
                    return;
                }
                const auto formIt = req.find("form");
                const auto path = StringOf(req, "path");
                if (formIt == req.end() || !formIt->is_number_unsigned() || path.empty()) {
                    System::TellPage("lodestar",
                        { { "cp", { { "kind", "imported" }, { "ok", false }, { "error", "Missing character or image path." } } } });
                    return;
                }
                const std::uint32_t form = formIt->get<std::uint32_t>();
                Portraits::ImportCrop crop;
                crop.zoom = req.value("zoom", 1.0f);
                crop.offsetX = req.value("offsetX", 0.0f);
                crop.offsetY = req.value("offsetY", 0.0f);
                const std::filesystem::path fsPath{ std::u8string{ reinterpret_cast<const char8_t*>(path.data()), path.size() } };
                Portraits::ImportCustom(form, fsPath, crop, [](Portraits::ImportResult a_res) {
                    Core::Json msg = Answer();
                    msg["cp"] = { { "kind", "imported" }, { "ok", a_res.ok }, { "form", a_res.form }, { "file", a_res.file }, { "error", a_res.error } };
                    System::TellPage("lodestar", std::move(msg));
                });
                return;
            }
        }
    }

    void Cancel()
    {
        Portraits::ImageImport::CancelAll();
        g_keyRead.waiting = false;
        if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
            devices->RemoveEventSink(&g_keyRead);
        }
        bool had = false;
        {
            const std::scoped_lock lock{ g_readLock };
            had = g_reading.has_value();
            g_reading.reset();
        }
        if (had) {
            if (auto* controls = RE::ControlMap::GetSingleton()) {
                controls->AllowTextInput(false);
            }
        }
    }

    void Use(Core::SettingsStore& a_settings)
    {
        g_settings = &a_settings;
    }

    // What the page's part sends, each answered { "values": { "scale", "scaleMin", "scaleMax", "scaleStep" },
    // "settings": SettingsStore::Panel() } but where it says not:
    //   "open"                the page has come up
    //   "set|scale|<number>"  the UI scale, put inside its bounds and on its step: every page is sent it at once
    //                         (Host::SetScale, from Core's settings listener) and the settings file keeps it
    //   "set|{ section, key, value }"  one described setting: it takes effect at once (a switch starts or stops
    //                         its surface, through the surfaces' registry) and the settings file keeps it
    //   "readkey|{ section, key }"  a key setting: the page lends the game the keyboard and the pad, and the
    //                         next keyboard press becomes its value unless it is refused (QuickLoot::Refused:
    //                         Activate's key or the section's other key); Escape, a pad's or the mouse's press
    //                         leaves it. A field described "combo": true takes the Shift, Ctrl and Alt held with
    //                         the key too, and its value is the text Cheats::Model::TextOf writes ("Shift+Digit5");
    //                         a press of a modifier alone is not read, and Activate's keys are refused only plain. Answered once the press is read, and at once for any other field
    // A change is not answered: the page has the value already, and an answer to one press could come after the
    // next and put the setting back.
    //   "act|{ section, key }"  an action field (kind "action", a button): the deed its section added for that
    //                         key (Core::Actions) runs, and the answer comes whether it ran or not
    //   "retake|{ form }"     retakes one character's portrait (player 0x14 or a party follower), and answers as for "open"
    //   "lock|{ form, locked }" locks or unlocks one character's portrait so appearance changes and RetakeAll leave it alone, and answers as for "open"
    //   "arrange"             the Journal closes and the arrange view opens; not answered. When the view cannot
    //                         open (its page is not ready), the Journal stays and the settings are the answer
    void OnPage(std::string_view a_message)
    {
        if (!g_settings) {
            return;
        }
        if (a_message == "arrange") {
            if (Widgets::Arrange()) {
                // CloseMenu, as the Journal's own way out calls it: on the system tab, with the quest selected.
                RE::GFxValue values[3];
                values[0] = 2.0;
                Quests::Selected(values[1], values[2]);
                Menu().Call("CloseMenu", values);
                return;
            }
        } else if (a_message.starts_with("set|scale|")) {
            const Core::Json value = Core::Json::parse(a_message.substr(10), nullptr, false);
            if (value.is_number() && g_settings->Set("core", "scale", Core::ScaleOf(value))) {
                Core::SettingsFile::Save();
            }
            return;
        } else if (a_message.starts_with("act|")) {
            const Core::Json which = Core::Json::parse(a_message.substr(4), nullptr, false);
            if (which.is_object()) {
                const auto section = which.find("section");
                const auto key = which.find("key");
                if (section != which.end() && section->is_string() && key != which.end() && key->is_string()) {
                    Core::Actions::Run(section->get<std::string>(), key->get<std::string>());
                }
            }
        } else if (a_message.starts_with("retake|")) {
            const Core::Json which = Core::Json::parse(a_message.substr(7), nullptr, false);
            if (which.is_object()) {
                const auto form = which.find("form");
                if (form != which.end() && form->is_number_unsigned()) {
                    Portraits::Retake(form->get<std::uint32_t>());
                }
            }
        } else if (a_message.starts_with("unlockRetake|")) {
            const Core::Json which = Core::Json::parse(a_message.substr(13), nullptr, false);
            if (which.is_object()) {
                const auto form = which.find("form");
                if (form != which.end() && form->is_number_unsigned()) {
                    const auto formId = form->get<std::uint32_t>();
                    const bool ok = Portraits::UnlockAndRetake(formId);
                    Core::Json msg = Answer();
                    msg["cp"] = { { "kind", "retaken" }, { "ok", ok }, { "form", formId } };
                    System::TellPage("lodestar", std::move(msg));
                    return;
                }
            }
        } else if (a_message.starts_with("cp|")) {
            OnCustomPortraits(a_message.substr(3));
            return;
        } else if (a_message.starts_with("lock|")) {
            const Core::Json which = Core::Json::parse(a_message.substr(5), nullptr, false);
            if (which.is_object()) {
                const auto form = which.find("form");
                const auto locked = which.find("locked");
                if (form != which.end() && form->is_number_unsigned() && locked != which.end() && locked->is_boolean()) {
                    Portraits::SetLocked(form->get<std::uint32_t>(), locked->get<bool>());
                }
            }
        } else if (a_message.starts_with("readkey|")) {
            ReadKey(a_message.substr(8));
            return;
        } else if (a_message.starts_with("set|")) {
            const Core::Json change = Core::Json::parse(a_message.substr(4), nullptr, false);
            if (!change.is_object()) {
                return;
            }
            const auto sectionIt = change.find("section");
            const auto keyIt = change.find("key");
            if (sectionIt == change.end() || !sectionIt->is_string() || keyIt == change.end() || !keyIt->is_string()) {
                return;
            }
            const std::string& section = sectionIt->get_ref<const std::string&>();
            const auto         valIt = change.find("value");
            // Not the Journal's own switch: the page never offers it, and off it would take this page away.
            if (section != "journal" &&
                g_settings->Set(section, keyIt->get_ref<const std::string&>(), valIt != change.end() ? *valIt : Core::Json{})) {
                Core::SettingsFile::Save();
            }
            return;
        } else if (a_message != "open") {
            return;
        }
        System::TellPage("lodestar", Answer());
    }
}
