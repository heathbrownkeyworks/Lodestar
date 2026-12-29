#include "surfaces/mcm/Logo.h"

#include <DirectXTex.h>
#include <unordered_map>

namespace Lodestar::Mcm
{
    namespace
    {
        std::unordered_map<std::string, std::optional<Logo>> g_logos;  // by the source's path in lower case

        std::string Lower(std::string_view a_text)
        {
            std::string text{ a_text };
            for (auto& c : text) {
                c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return text;
        }

        std::string Base64(const std::uint8_t* a_data, std::size_t a_size)
        {
            constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string out;
            out.reserve((a_size + 2) / 3 * 4);
            for (std::size_t i = 0; i < a_size; i += 3) {
                const std::uint32_t n = (a_data[i] << 16) | (i + 1 < a_size ? a_data[i + 1] << 8 : 0) | (i + 2 < a_size ? a_data[i + 2] : 0);
                out += kDigits[(n >> 18) & 63];
                out += kDigits[(n >> 12) & 63];
                out += i + 1 < a_size ? kDigits[(n >> 6) & 63] : '=';
                out += i + 2 < a_size ? kDigits[n & 63] : '=';
            }
            return out;
        }

        // The file's bytes, through the game's files: a loose file, or one in an archive.
        std::optional<std::vector<std::uint8_t>> Read(const std::string& a_path)
        {
            // No logo is anywhere near this: a file this size is not one.
            constexpr std::uint32_t kLargest = 32u << 20;
            RE::BSResourceNiBinaryStream stream{ a_path };
            if (!stream.good() || !stream.stream || !stream.stream->totalSize || stream.stream->totalSize > kLargest) {
                return std::nullopt;
            }
            std::vector<std::uint8_t> bytes(stream.stream->totalSize);
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::uint32_t>(bytes.size()))) {
                return std::nullopt;
            }
            return bytes;
        }

        // A .dds as a PNG: its first image, decompressed or converted to 8 bits a channel. The game thread has COM
        // already; it is started here only if it has not.
        std::optional<Logo> Decode(const std::vector<std::uint8_t>& a_dds, const std::string& a_path)
        {
            DirectX::TexMetadata  meta{};
            DirectX::ScratchImage image;
            if (FAILED(DirectX::LoadFromDDSMemory(a_dds.data(), a_dds.size(), DirectX::DDS_FLAGS_NONE, &meta, image))) {
                SKSE::log::warn("[mcm] the logo {} is not a .dds the plugin can read", a_path);
                return std::nullopt;
            }
            const auto            target = DirectX::IsSRGB(meta.format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
            DirectX::ScratchImage rgba;
            const auto*           first = image.GetImage(0, 0, 0);
            if (!first) {
                SKSE::log::warn("[mcm] the logo {} has no image data", a_path);
                return std::nullopt;
            }
            HRESULT               result = S_OK;
            if (meta.format == target) {
                result = rgba.InitializeFromImage(*first);
            } else if (DirectX::IsCompressed(meta.format)) {
                result = DirectX::Decompress(*first, target, rgba);
            } else {
                result = DirectX::Convert(*first, target, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba);
            }
            if (FAILED(result)) {
                SKSE::log::warn("[mcm] the logo {} could not be decoded ({:08X})", a_path, static_cast<std::uint32_t>(result));
                return std::nullopt;
            }
            const auto* out = rgba.GetImage(0, 0, 0);
            if (!out) {
                SKSE::log::warn("[mcm] the logo {} produced no RGBA image", a_path);
                return std::nullopt;
            }

            const HRESULT   com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            DirectX::Blob   png;
            const HRESULT   saved = DirectX::SaveToWICMemory(*out, DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), png);
            if (SUCCEEDED(com)) {
                CoUninitialize();
            }
            if (FAILED(saved)) {
                SKSE::log::warn("[mcm] the logo {} could not be made a PNG ({:08X})", a_path, static_cast<std::uint32_t>(saved));
                return std::nullopt;
            }
            Logo logo;
            logo.url = "data:image/png;base64," + Base64(static_cast<const std::uint8_t*>(png.GetBufferPointer()), png.GetBufferSize());
            logo.width = static_cast<int>(meta.width);
            logo.height = static_cast<int>(meta.height);
            SKSE::log::info("[mcm] the logo {} ({}x{}) is ready for the page", a_path, logo.width, logo.height);
            return logo;
        }
    }

    std::optional<Logo> LogoOf(std::string_view a_source)
    {
        auto key = Lower(a_source);
        if (key.starts_with("interface\\")) {
            key.erase(0, 10);
        }
        // A path under Interface only: none that climbs out of it, names a drive or starts at a root.
        if (key.empty() || key.ends_with(".swf") || key.find("..") != std::string::npos || key.find(':') != std::string::npos || key.starts_with('\\')) {
            return std::nullopt;
        }
        if (const auto found = g_logos.find(key); found != g_logos.end()) {
            return found->second;
        }
        const auto path = "Interface\\" + key;
        std::optional<Logo> logo;
        if (const auto bytes = Read(path)) {
            logo = Decode(*bytes, path);
        } else {
            SKSE::log::warn("[mcm] the logo {} is not in the game's files", path);
        }
        return g_logos.emplace(std::move(key), std::move(logo)).first->second;
    }
}
