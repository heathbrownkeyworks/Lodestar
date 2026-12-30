#include "surfaces/book/Book.h"

#include "core/Frame.h"
#include "core/MenuShell.h"
#include "core/SettingsFile.h"
#include "core/Takeover.h"
#include "surfaces/book/Model.h"
#include "surfaces/hud/Prompt.h"

#undef PlaySound  // Windows macro collides with RE::PlaySound

#include <DirectXTex.h>
#include <atomic>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Lodestar::Book
{
    namespace
    {
        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::BookMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "book", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        std::mutex           g_prefLock;
        std::string          g_textSize = "md";
        std::string          g_paperTone = "warm";
        Core::SettingsStore* g_settings = nullptr;

        class Ticker final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override;
        };
        Ticker           g_ticker;
        std::atomic_bool g_open{ false };

        // Cull only leaf BSGeometry meshes so BookMenu's animation graph stays intact.
        void CullGeometryOnly(RE::NiAVObject* a_obj, bool a_culled)
        {
            if (!a_obj) {
                return;
            }
            if (a_obj->AsGeometry()) {
                a_obj->SetAppCulled(a_culled);
                return;
            }
            a_obj->SetAppCulled(false);
            if (auto* node = a_obj->AsNode()) {
                for (const auto& child : node->GetChildren()) {
                    if (child) {
                        CullGeometryOnly(child.get(), a_culled);
                    }
                }
            }
        }

        void SetBook3DCulled(bool a_culled)
        {
            auto* ui = RE::UI::GetSingleton();
            auto  menu = ui ? ui->GetMenu<RE::BookMenu>() : nullptr;
            if (!menu) {
                return;
            }
            auto& data = menu->GetRuntimeData();
            if (data.bookModel) {
                CullGeometryOnly(data.bookModel.get(), a_culled);
            }
            if (data.pageTextGeo) {
                data.pageTextGeo->SetAppCulled(a_culled);
            }
        }

        std::atomic_bool g_taken{ false };

        struct LoadedImage
        {
            std::string url;
            int         width = 0;
            int         height = 0;
        };

        constexpr std::size_t   kMaxImageCache = 64;
        constexpr std::uint32_t kMaxImageBytes = 16u << 20;
        constexpr std::size_t   kMaxDdsSide = 1024;

        std::mutex                                           g_pendingLock;
        std::vector<std::string>                             g_pendingImages;
        std::unordered_map<std::string, std::optional<LoadedImage>> g_imageCache;

        std::string Base64(const std::uint8_t* a_data, std::size_t a_size)
        {
            constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string    out;
            out.reserve((a_size + 2) / 3 * 4);
            for (std::size_t i = 0; i < a_size; i += 3) {
                const std::uint32_t n = (static_cast<std::uint32_t>(a_data[i]) << 16) |
                                        (i + 1 < a_size ? static_cast<std::uint32_t>(a_data[i + 1]) << 8 : 0u) |
                                        (i + 2 < a_size ? static_cast<std::uint32_t>(a_data[i + 2]) : 0u);
                out += kDigits[(n >> 18) & 63];
                out += kDigits[(n >> 12) & 63];
                out += i + 1 < a_size ? kDigits[(n >> 6) & 63] : '=';
                out += i + 2 < a_size ? kDigits[n & 63] : '=';
            }
            return out;
        }

        std::optional<std::vector<std::uint8_t>> ReadResourceBytes(const std::string& a_path)
        {
            RE::BSResourceNiBinaryStream stream{ a_path };
            if (!stream.good() || !stream.stream || !stream.stream->totalSize || stream.stream->totalSize > kMaxImageBytes) {
                return std::nullopt;
            }
            const auto                size = static_cast<std::size_t>(stream.stream->totalSize);
            std::vector<std::uint8_t> bytes(size);
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::uint32_t>(size))) {
                return std::nullopt;
            }
            return bytes;
        }

        std::optional<std::vector<std::uint8_t>> TryReadBookImageBytes(const std::string& a_key, std::string& a_resolvedPath)
        {
            std::vector<std::string> candidates;
            auto                     addWithAlt = [&](const std::string& a_base) {
                candidates.push_back(a_base);
                if (a_base.ends_with(".png")) {
                    candidates.push_back(a_base.substr(0, a_base.size() - 4) + ".dds");
                } else if (a_base.ends_with(".dds")) {
                    candidates.push_back(a_base.substr(0, a_base.size() - 4) + ".png");
                }
            };
            addWithAlt(a_key);
            if (!a_key.starts_with("textures\\")) {
                addWithAlt("textures\\" + a_key);
            }
            for (const auto& candidate : candidates) {
                if (auto bytes = ReadResourceBytes(candidate)) {
                    a_resolvedPath = candidate;
                    return bytes;
                }
            }
            return std::nullopt;
        }

        std::uint32_t ReadBE32(const std::uint8_t* a_p)
        {
            return (static_cast<std::uint32_t>(a_p[0]) << 24) |
                   (static_cast<std::uint32_t>(a_p[1]) << 16) |
                   (static_cast<std::uint32_t>(a_p[2]) << 8) |
                   static_cast<std::uint32_t>(a_p[3]);
        }

        std::optional<LoadedImage> DecodeBookImage(const std::vector<std::uint8_t>& a_bytes, const std::string& a_path)
        {
            // PNG magic: \x89PNG\r\n\x1a\n
            if (a_bytes.size() >= 24 && a_bytes[0] == 0x89 && a_bytes[1] == 0x50 && a_bytes[2] == 0x4E && a_bytes[3] == 0x47 &&
                a_bytes[4] == 0x0D && a_bytes[5] == 0x0A && a_bytes[6] == 0x1A && a_bytes[7] == 0x0A) {
                LoadedImage img;
                if (a_bytes[12] == 'I' && a_bytes[13] == 'H' && a_bytes[14] == 'D' && a_bytes[15] == 'R') {
                    img.width = static_cast<int>(ReadBE32(a_bytes.data() + 16));
                    img.height = static_cast<int>(ReadBE32(a_bytes.data() + 20));
                }
                img.url = "data:image/png;base64," + Base64(a_bytes.data(), a_bytes.size());
                return img;
            }

            // JPEG magic: FF D8 FF
            if (a_bytes.size() >= 3 && a_bytes[0] == 0xFF && a_bytes[1] == 0xD8 && a_bytes[2] == 0xFF) {
                LoadedImage img;
                img.url = "data:image/jpeg;base64," + Base64(a_bytes.data(), a_bytes.size());
                return img;
            }

            // DDS magic: "DDS "
            if (a_bytes.size() >= 4 && a_bytes[0] == 'D' && a_bytes[1] == 'D' && a_bytes[2] == 'S' && a_bytes[3] == ' ') {
                DirectX::TexMetadata  meta{};
                DirectX::ScratchImage image;
                if (FAILED(DirectX::LoadFromDDSMemory(a_bytes.data(), a_bytes.size(), DirectX::DDS_FLAGS_NONE, &meta, image))) {
                    SKSE::log::warn("[book] could not load DDS image {}", a_path);
                    return std::nullopt;
                }
                const auto* first = image.GetImage(0, 0, 0);
                if (!first) {
                    SKSE::log::warn("[book] DDS image {} has no pixel data", a_path);
                    return std::nullopt;
                }
                const auto            target = DirectX::IsSRGB(meta.format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
                DirectX::ScratchImage rgba;
                HRESULT               result = S_OK;
                if (meta.format == target) {
                    result = rgba.InitializeFromImage(*first);
                } else if (DirectX::IsCompressed(meta.format)) {
                    result = DirectX::Decompress(*first, target, rgba);
                } else {
                    result = DirectX::Convert(*first, target, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba);
                }
                if (FAILED(result)) {
                    SKSE::log::warn("[book] could not convert DDS image {} ({:08X})", a_path, static_cast<std::uint32_t>(result));
                    return std::nullopt;
                }
                const DirectX::Image* out = rgba.GetImage(0, 0, 0);
                if (!out) {
                    return std::nullopt;
                }
                DirectX::ScratchImage smaller;
                const std::size_t     longest = (std::max)(meta.width, meta.height);
                if (longest > kMaxDdsSide) {
                    const std::size_t width = (std::max)(std::size_t{ 1 }, meta.width * kMaxDdsSide / longest);
                    const std::size_t height = (std::max)(std::size_t{ 1 }, meta.height * kMaxDdsSide / longest);
                    if (SUCCEEDED(DirectX::Resize(*out, width, height, DirectX::TEX_FILTER_DEFAULT, smaller))) {
                        if (const auto* resized = smaller.GetImage(0, 0, 0)) {
                            out = resized;
                        }
                    }
                }
                const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                DirectX::Blob png;
                const HRESULT saved = DirectX::SaveToWICMemory(*out, DirectX::WIC_FLAGS_FORCE_SRGB, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), png);
                if (SUCCEEDED(com)) {
                    CoUninitialize();
                }
                if (FAILED(saved)) {
                    SKSE::log::warn("[book] could not encode DDS image {} to PNG ({:08X})", a_path, static_cast<std::uint32_t>(saved));
                    return std::nullopt;
                }
                LoadedImage img;
                img.width = static_cast<int>(out->width);
                img.height = static_cast<int>(out->height);
                img.url = "data:image/png;base64," + Base64(static_cast<const std::uint8_t*>(png.GetBufferPointer()), png.GetBufferSize());
                return img;
            }

            SKSE::log::warn("[book] unsupported image format for {}", a_path);
            return std::nullopt;
        }

        // Game thread only (RE::BSResourceNiBinaryStream).
        std::optional<LoadedImage> ResolveBookImage(const std::string& a_key)
        {
            if (const auto found = g_imageCache.find(a_key); found != g_imageCache.end()) {
                return found->second;
            }
            if (g_imageCache.size() >= kMaxImageCache) {
                g_imageCache.clear();
            }
            std::string                resolved;
            std::optional<LoadedImage> loaded;
            if (const auto bytes = TryReadBookImageBytes(a_key, resolved)) {
                loaded = DecodeBookImage(*bytes, resolved);
            } else {
                SKSE::log::debug("[book] image not found in game resources: {}", a_key);
            }
            return g_imageCache.emplace(a_key, std::move(loaded)).first->second;
        }

        void Ticker::OnFrame()
        {
            if (!g_open.load()) {
                return;
            }
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::BookMenu::MENU_NAME)) {
                g_open = false;
                Core::Frame::Unuse(g_ticker);
                return;
            }
            if (!g_shadow.Hidden() || !Core::Host::MenusShowing()) {
                SetBook3DCulled(false);
                g_open = false;
                Core::Frame::Unuse(g_ticker);
                return;
            }
            SetBook3DCulled(true);
            g_shadow.HideAgain();
        }

        Core::Json Client::State()
        {
            g_open = true;
            g_taken = false;
            Core::Frame::Use(g_ticker);
            SetBook3DCulled(true);

            auto*      book = RE::BookMenu::GetTargetForm();
            const auto targetRef = RE::BookMenu::GetTargetReference();
            auto*      ui = RE::UI::GetSingleton();
            auto       menu = ui ? ui->GetMenu<RE::BookMenu>() : nullptr;
            auto*      player = RE::PlayerCharacter::GetSingleton();

            std::string title;
            if (targetRef) {
                if (const char* name = targetRef->GetDisplayFullName(); name && *name) {
                    title = name;
                }
            }
            if (title.empty() && book) {
                if (auto* disp = RE::BookMenu::GetDisplayData()) {
                    if (const char* name = disp->GetDisplayName(book, 0.0f); name && *name) {
                        title = name;
                    }
                }
                if (title.empty()) {
                    if (const char* name = book->GetName(); name && *name) {
                        title = name;
                    }
                }
            }

            std::string rawText;
            const auto& desc = RE::BookMenu::GetDescription();
            if (!desc.empty()) {
                rawText = desc.c_str();
            } else if (book) {
                RE::BSString fallback;
                book->GetDescription(fallback, nullptr);
                if (!fallback.empty()) {
                    rawText = fallback.c_str();
                }
            }

            Model::ClassifyInput classify;
            classify.menuIsNote = menu ? menu->GetRuntimeData().isNote : false;
            if (book) {
                classify.isNoteScroll = book->IsNoteScroll();
                classify.teachesSkill = book->TeachesSkill();
                classify.teachesSpell = book->TeachesSpell();
                if (book->pickupSound) {
                    classify.pickupSoundFormID = book->pickupSound->GetFormID();
                }
                if (const char* m = book->GetModel(); m && *m) {
                    classify.worldModel = m;
                }
                if (book->inventoryModel) {
                    if (const char* im = book->inventoryModel->GetModel(); im && *im) {
                        classify.inventoryModel = im;
                    }
                }
            }
            classify.title = title;

            const auto kind = Model::ClassifyBook(classify);
            const bool isNote = (kind == Model::Kind::Note);

            const bool canTake = targetRef != nullptr && book && book->CanBeTaken();
            const bool stolen = targetRef && player && (targetRef->IsCrimeToActivate() || targetRef->IsOffLimits());
            const bool stealBlocked = stolen && Prompt::StealRequiresSneaking() && player && !player->IsSneaking();
            const bool unread = book ? !book->IsRead() : false;

            std::string skill;
            if (book && book->TeachesSkill()) {
                skill = std::string{ Model::SkillName(static_cast<std::int32_t>(book->GetSkill())) };
            }

            std::string spell;
            if (book && book->TeachesSpell()) {
                if (auto* s = book->GetSpell()) {
                    if (const char* name = s->GetName(); name && *name) {
                        spell = name;
                    }
                }
            }

            const std::int32_t value = book ? book->GetGoldValue() : 0;
            const double       weight = book ? static_cast<double>(book->GetWeight()) : 0.0;

            std::string textSize;
            std::string paperTone;
            {
                const std::scoped_lock lock{ g_prefLock };
                textSize = g_textSize;
                paperTone = g_paperTone;
            }

            const std::string cleanText = Model::SanitizeBookText(rawText);
            auto              imageKeys = Model::ExtractBookImages(cleanText);
            const bool        hasImages = !imageKeys.empty();
            {
                const std::scoped_lock lock{ g_pendingLock };
                g_pendingImages = std::move(imageKeys);
            }

            return {
                { "title", title },
                { "text", cleanText },
                { "hasImages", hasImages },
                { "kind", std::string{ Model::KindName(kind) } },
                { "isNote", isNote },
                { "canTake", canTake },
                { "stolen", stolen },
                { "stealBlocked", stealBlocked },
                { "unread", unread },
                { "skill", skill },
                { "spell", spell },
                { "value", value },
                { "weight", weight },
                { "textSize", textSize },
                { "paperTone", paperTone },
            };
        }

        void Client::OnPage(std::string_view a_message)
        {
            if (a_message == "images") {
                std::vector<std::string> keys;
                {
                    const std::scoped_lock lock{ g_pendingLock };
                    keys = g_pendingImages;
                }
                Core::Json images = Core::Json::object();
                for (const auto& key : keys) {
                    if (const auto img = ResolveBookImage(key)) {
                        images[key] = {
                            { "url", img->url },
                            { "width", img->width },
                            { "height", img->height },
                        };
                    }
                }
                g_shell.Update({ { "images", std::move(images) } });
                return;
            }
            if (a_message.starts_with("turn|")) {
                RE::PlaySound("ITMGenericBookPageTurn");
                return;
            }
            if (a_message == "take") {
                if (g_taken.exchange(true)) {
                    return;
                }
                const auto targetRef = RE::BookMenu::GetTargetReference();
                auto*      book = RE::BookMenu::GetTargetForm();
                auto*      player = RE::PlayerCharacter::GetSingleton();
                if (targetRef && player && (!book || book->CanBeTaken())) {
                    const bool stolen = targetRef->IsCrimeToActivate() || targetRef->IsOffLimits();
                    if (stolen && Prompt::StealRequiresSneaking() && !player->IsSneaking()) {
                        g_taken = false;
                        return;
                    }
                    player->PickUpObject(targetRef.get(), 1, false, true);
                    Close();
                } else {
                    g_taken = false;
                }
                return;
            }
            if (a_message.starts_with("size|")) {
                const auto size = Model::NormalizeTextSize(a_message.substr(5));
                {
                    const std::scoped_lock lock{ g_prefLock };
                    g_textSize = size;
                }
                if (g_settings && g_settings->Set("book", "textSize", size)) {
                    Core::SettingsFile::Save();
                }
                return;
            }
            if (a_message.starts_with("paper|")) {
                const auto tone = Model::NormalizePaperTone(a_message.substr(6));
                {
                    const std::scoped_lock lock{ g_prefLock };
                    g_paperTone = tone;
                }
                if (g_settings && g_settings->Set("book", "paperTone", tone)) {
                    Core::SettingsFile::Save();
                }
                return;
            }
        }

        void Client::Close()
        {
            g_open = false;
            Core::Frame::Unuse(g_ticker);
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(RE::BookMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        bool Wants(RE::IMenu&)
        {
            return g_shell.Ready();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        class BookSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "book"; }

            Core::Json Defaults() const override
            {
                return {
                    { "textSize", "md" },
                    { "paperTone", "warm" },
                };
            }

            Core::Json Panel() const override
            {
                return {
                    { "title", "Books & Notes" },
                    { "fields", Core::Json::array({
                        {
                            { "key", "textSize" },
                            { "label", "Default text size" },
                            { "choices", Core::Json::array({
                                { { "value", "sm" }, { "label", "Small" } },
                                { { "value", "md" }, { "label", "Medium" } },
                                { { "value", "lg" }, { "label", "Large" } },
                            }) },
                        },
                        {
                            { "key", "paperTone" },
                            { "label", "Default paper tone" },
                            { "choices", Core::Json::array({
                                { { "value", "warm" }, { "label", "Warm Parchment" } },
                                { { "value", "night" }, { "label", "Smoked Night Vellum" } },
                            }) },
                        },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[book] not on VR");
                    return false;
                }
                Configure(a_settings);
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                return true;
            }

            void Disable() override
            {
                g_open = false;
                Core::Frame::Unuse(g_ticker);
                SetBook3DCulled(false);
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override
            {
                const std::scoped_lock lock{ g_prefLock };
                g_textSize = Model::NormalizeTextSize(a_settings.value("textSize", std::string{ "md" }));
                g_paperTone = Model::NormalizePaperTone(a_settings.value("paperTone", std::string{ "warm" }));
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<BookSurface>();
    }

    std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings)
    {
        g_settings = &a_settings;
        return std::make_unique<BookSurface>();
    }

    bool OpenReadOnly(RE::TESObjectBOOK* a_book, const RE::ExtraDataList* a_extra)
    {
        if (!a_book || a_book->TeachesSpell()) {
            return false;
        }
        if (a_extra) {
            RE::BookMenu::OpenMenuFromBaseForm(a_book, a_extra, RE::NiPoint3{}, RE::NiMatrix3{}, 1.0f, true);
        } else {
            RE::BookMenu::OpenMenuFromBaseForm(a_book);
        }
        return true;
    }
}
