#include "core/LoreBox.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "core/LoreBoxRules.h"

namespace Lodestar::LoreBox
{
    namespace
    {
        std::atomic_bool                             g_enabled = true;
        std::atomic_bool                             g_worldPrompt = true;
        std::once_flag                               g_loadStarted;
        std::atomic_bool                             g_ready{ false };
        std::mutex                                   g_entriesLock;
        std::unordered_map<std::string, std::string> g_entries;  // "lorebox_<name>" -> cleaned UTF-8 prose; immutable once g_ready
        std::jthread                                 g_loader;

        std::string GameLanguage()
        {
            if (auto* ini = RE::INISettingCollection::GetSingleton()) {
                if (const auto* lang = ini->GetSetting("sLanguage:General")) {
                    if (const char* text = lang->GetString(); text && text[0] != '\0') {
                        return LoreBoxRules::LowerAscii(text);
                    }
                }
            }
            return "english";
        }

        void ScanLanguage(const std::filesystem::path& a_dir, std::string_view a_lang,
            std::unordered_map<std::string, std::string>& a_out, std::size_t& a_files,
            const std::stop_token& a_stop)
        {
            const std::string                  suffix = "_" + std::string{ a_lang } + ".txt";
            std::error_code                    ec;
            std::vector<std::filesystem::path> paths;
            for (std::filesystem::directory_iterator it{ a_dir, ec }, end; !ec && it != end; it.increment(ec)) {
                if (a_stop.stop_requested()) {
                    return;
                }
                std::error_code fileEc;
                if (!it->is_regular_file(fileEc) || fileEc) {
                    continue;
                }
                const auto        u8 = it->path().filename().u8string();
                const std::string name(reinterpret_cast<const char*>(u8.data()), u8.size());
                if (LoreBoxRules::EndsWithCI(name, suffix)) {
                    paths.push_back(it->path());
                }
            }
            std::ranges::sort(paths);
            std::vector<std::uint8_t> bytes;
            for (const auto& path : paths) {
                if (a_stop.stop_requested()) {
                    return;
                }
                std::ifstream in{ path, std::ios::binary | std::ios::ate };
                if (!in.good()) {
                    continue;
                }
                const auto endPos = in.tellg();
                if (endPos <= 0) {
                    continue;
                }
                const auto size = static_cast<std::size_t>(endPos);
                in.seekg(0, std::ios::beg);
                bytes.resize(size);
                in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
                const auto got = in.gcount();
                if (got <= 0) {
                    continue;
                }
                bytes.resize(static_cast<std::size_t>(got));
                const std::string utf8 = LoreBoxRules::DecodeTranslationFile(bytes);
                if (LoreBoxRules::ParseTranslations(utf8, a_out) > 0) {
                    ++a_files;
                }
            }
        }

        std::filesystem::path TranslationsDir()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            return std::filesystem::path(exe).parent_path() / L"Data" / L"Interface" / L"Translations";
        }

        void LoadWorker(std::stop_token a_stop, std::filesystem::path a_dir, std::string a_lang)
        {
            try {
                std::unordered_map<std::string, std::string> loaded;
                std::size_t                                  files = 0;
                std::error_code                              ec;
                if (std::filesystem::is_directory(a_dir, ec) && !ec) {
                    ScanLanguage(a_dir, a_lang, loaded, files, a_stop);
                    if (!a_stop.stop_requested() && a_lang != "english") {
                        ScanLanguage(a_dir, "english", loaded, files, a_stop);
                    }
                }
                if (a_stop.stop_requested()) {
                    return;
                }
                const std::size_t count = loaded.size();
                {
                    const std::scoped_lock lock{ g_entriesLock };
                    g_entries = std::move(loaded);
                }
                g_ready.store(true, std::memory_order_release);
                if (count > 0) {
                    SKSE::log::info("[lore] loaded {} LoreBox entries from {} translation file(s) (language: {})", count, files, a_lang);
                }
            } catch (const std::exception& e) {
                g_ready.store(true, std::memory_order_release);
                SKSE::log::warn("[lore] failed while scanning translations: {}", e.what());
            }
        }

        // Game thread: snapshots paths and game language on the game thread, then scans off-thread so first
        // hover never stalls a frame.
        void StartLoadAsync()
        {
            std::call_once(g_loadStarted, [] {
                std::filesystem::path dir = TranslationsDir();
                std::string           lang = GameLanguage();
                g_loader = std::jthread(LoadWorker, std::move(dir), std::move(lang));
            });
        }

        void LookupKey(std::string_view a_key, std::vector<std::string>& a_found)
        {
            if (a_key.empty()) {
                return;
            }
            const auto it = g_entries.find(LoreBoxRules::LowerAscii(a_key));
            if (it != g_entries.end() && !it->second.empty()) {
                a_found.push_back(it->second);
            }
        }

        void CollectFromKeywords(const RE::BGSKeywordForm* a_kwForm, std::vector<std::string>& a_found)
        {
            if (!a_kwForm) {
                return;
            }
            a_kwForm->ForEachKeyword([&a_found](RE::BGSKeyword* a_kw) {
                if (a_kw) {
                    const char* edid = a_kw->GetFormEditorID();
                    if (edid && LoreBoxRules::StartsWithCI(edid, "LoreBox_")) {
                        LookupKey(edid, a_found);
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }

        void CollectFromMagicItem(const RE::MagicItem* a_magic, std::vector<std::string>& a_found)
        {
            if (!a_magic) {
                return;
            }
            CollectFromKeywords(a_magic->As<RE::BGSKeywordForm>(), a_found);
            for (const auto* effect : a_magic->effects) {
                if (effect && effect->baseEffect) {
                    CollectFromKeywords(effect->baseEffect, a_found);
                }
            }
        }

        void ApplySettings(const Core::Json& a_settings)
        {
            g_worldPrompt = a_settings.value("worldPrompt", true);
        }

        class LoreBoxSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "lore"; }
            Core::Json       Defaults() const override { return { { "worldPrompt", true } }; }
            Core::Json       Panel() const override
            {
                return { { "title", "Item and spell lore" },
                    { "fields", Core::Json::array({ { { "key", "worldPrompt" }, { "label", "Show on world prompts" } } }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                ApplySettings(a_settings);
                g_enabled = true;
                StartLoadAsync();
                return true;
            }

            void Disable() override
            {
                g_enabled = false;
            }

            void Configure(const Core::Json& a_settings) override { ApplySettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<LoreBoxSurface>();
    }

    bool Enabled()
    {
        return g_enabled.load(std::memory_order_relaxed);
    }

    bool ShowOnWorldPrompt()
    {
        return g_enabled.load(std::memory_order_relaxed) && g_worldPrompt.load(std::memory_order_relaxed);
    }

    std::string ForForm(const RE::TESForm* a_form, const RE::ExtraDataList* a_extra)
    {
        if (!a_form || !Enabled()) {
            return {};
        }
        StartLoadAsync();
        if (!g_ready.load(std::memory_order_acquire) || g_entries.empty()) {
            return {};
        }

        std::vector<std::string> found;

        // 1. Direct keywords on the form (armors, weapons, ingredients, books, misc, potions, spells, etc.).
        if (const auto* kw = a_form->As<RE::BGSKeywordForm>()) {
            CollectFromKeywords(kw, found);
        }

        // 2. MagicItem effects (spells, scrolls, potions/alchemy, enchantments).
        if (const auto* magic = a_form->As<RE::MagicItem>()) {
            CollectFromMagicItem(magic, found);
        }

        // 3. Base or extra enchantment on weapons / armor.
        if (const auto* enchantable = a_form->As<RE::TESEnchantableForm>(); enchantable && enchantable->formEnchanting) {
            CollectFromMagicItem(enchantable->formEnchanting, found);
        }
        if (a_extra) {
            if (const auto* extraEnch = a_extra->GetByType<RE::ExtraEnchantment>(); extraEnch && extraEnch->enchantment) {
                CollectFromMagicItem(extraEnch->enchantment, found);
            }
        }

        // 4. Shout words' underlying spells (e.g. LoreBox spell packs targeting shouts).
        if (const auto* shout = a_form->As<RE::TESShout>()) {
            for (const auto& var : shout->variations) {
                if (var.spell) {
                    CollectFromMagicItem(var.spell, found);
                }
            }
        }

        // 5. EffectSetting directly (e.g. Enchanting menu effect entries).
        if (const auto* mgef = a_form->As<RE::EffectSetting>()) {
            CollectFromKeywords(mgef, found);
        }

        // 6. Direct EditorID fallback ($LoreBox_<FormEditorID>) if no keyword matched.
        if (found.empty()) {
            if (const char* edid = a_form->GetFormEditorID(); edid && edid[0] != '\0') {
                LookupKey(std::string{ "LoreBox_" } + edid, found);
            }
        }

        return LoreBoxRules::JoinLore(found);
    }
}
