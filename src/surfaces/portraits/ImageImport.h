#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "surfaces/portraits/CustomImport.h"

// DirectXTex / WIC image decoding, square portrait baking (512x512 sRGB PNG), and off-thread
// thumbnail/preview/directory worker for the Custom Portraits screen.
namespace Lodestar::Portraits::ImageImport
{
    struct EncodedPreview
    {
        bool          ok = false;
        std::string   dataUrl;  // "data:image/png;base64,..."
        std::uint32_t width = 0;   // original image width
        std::uint32_t height = 0;  // original image height
        std::string   error;
    };

    struct BakedPortrait
    {
        bool                      ok = false;
        std::uint64_t             fingerprint = 0;
        std::uint32_t             width = 0;
        std::uint32_t             height = 0;
        std::vector<std::uint8_t> rgba;  // 512x512 sRGB-encoded RGBA8
        std::string               error;
    };

    // Decodes a_sourcePath (WIC, DDS, or TGA), scales to fit inside a_maxSide, and encodes as an sRGB PNG data URL.
    // Must be called on a thread with COM initialized (COINIT_MULTITHREADED).
    [[nodiscard]] EncodedPreview DecodePreview(const std::filesystem::path& a_sourcePath, std::uint32_t a_maxSide);

    // Decodes a_sourcePath, crops using ComputeCustomCrop(..., a_crop), resizes to 512x512 RGBA8, and hashes the pixels.
    // Must be called on a thread with COM initialized.
    [[nodiscard]] BakedPortrait BakePortrait(const std::filesystem::path& a_sourcePath, ImportCrop a_crop);

    // Asynchronous directory listing, thumbnail batching, and full preview decoding for Custom Portraits UI.
    // Callbacks are always delivered on the game thread via SKSE::GetTaskInterface()->AddTask.
    void RequestList(std::uint64_t a_reqId, std::string a_path, BrowseSort a_sort,
        std::function<void(std::uint64_t, DirectoryListing)> a_onDone);

    void RequestThumbnails(std::uint64_t a_reqId, std::vector<std::string> a_paths,
        std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onEach);

    void RequestPreview(std::uint64_t a_reqId, std::string a_path,
        std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onDone);

    // Cancels pending thumbnail/preview/list jobs (e.g. when switching folders or closing Journal).
    void CancelBrowse();
    void CancelThumbnails();
    void CancelAll();
}
