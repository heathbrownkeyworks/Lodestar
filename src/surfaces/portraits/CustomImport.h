#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// Pure custom-portrait framing, image-file filtering, and directory browsing helpers.
// No game or DirectXTex headers, so every rule is unit tested in tests/PortraitsTests.cpp.
namespace Lodestar::Portraits
{
    struct ImportCrop
    {
        float zoom = 1.0f;     // [1.0, 3.0]: 1.0 fits the shorter dimension into the square
        float offsetX = 0.0f;  // [-1.0, 1.0]: -1 left edge, 0 center, +1 right edge
        float offsetY = 0.0f;  // [-1.0, 1.0]: -1 top edge, 0 center, +1 bottom edge
    };

    struct PixelSquare
    {
        std::uint32_t left = 0;
        std::uint32_t top = 0;
        std::uint32_t side = 0;

        bool operator==(const PixelSquare&) const = default;
    };

    inline constexpr float         kCustomZoomMin = 1.0f;
    inline constexpr float         kCustomZoomMax = 3.0f;
    inline constexpr std::uint32_t kCustomOutputSide = 512;
    inline constexpr std::uint32_t kCustomThumbSide = 128;
    inline constexpr std::uint32_t kCustomPreviewSide = 512;
    inline constexpr std::uint64_t kCustomMaxFileBytes = 50ull * 1024ull * 1024ull;
    inline constexpr std::uint32_t kCustomMaxDimension = 16384;

    // Clamps crop parameters to valid bounds (replacing NaN/Inf with defaults).
    [[nodiscard]] ImportCrop SanitizeCrop(ImportCrop a_crop);

    // Computes the exact top-down square crop region in source pixels for a source image of (a_width, a_height).
    // Returns {0, 0, 0} if either dimension is 0.
    [[nodiscard]] PixelSquare ComputeCustomCrop(std::uint32_t a_width, std::uint32_t a_height, ImportCrop a_crop);

    // True for image extensions that Custom Portraits can decode via WIC or DirectXTex (case-insensitive).
    [[nodiscard]] bool IsSupportedImageExtension(std::string_view a_ext);

    // True for files with a supported image extension.
    [[nodiscard]] bool IsSupportedImagePath(const std::filesystem::path& a_path);

    // 64-bit non-zero FNV-1a fingerprint derived from custom portrait RGBA pixels, distinct from live-look hashes.
    [[nodiscard]] std::uint64_t CustomImageFingerprint(const std::uint8_t* a_rgba, std::size_t a_size);

    enum class BrowseSort
    {
        kName,
        kNewest,
    };

    struct PlaceEntry
    {
        std::string id;
        std::string label;
        std::string path;
        std::string kind;  // "folder" or "drive"
    };

    struct CrumbEntry
    {
        std::string label;
        std::string path;
    };

    struct BrowseEntry
    {
        std::string   name;
        std::string   path;
        std::string   kind;  // "dir", "drive", or "image"
        std::string   ext;   // uppercase without leading dot for images, e.g. "PNG"
        std::uint64_t size = 0;
        std::int64_t  modified = 0;
    };

    struct DirectoryListing
    {
        std::string              path;
        std::string              parent;  // "" when viewing drives root; "::drives::" when parent of a drive root
        bool                     isDrives = false;
        std::vector<CrumbEntry>  crumbs;
        std::vector<BrowseEntry> entries;
        std::string              error;
    };

    inline constexpr std::string_view kDrivesToken = "::drives::";

    // Splits an absolute Windows path into clickable breadcrumb segments.
    [[nodiscard]] std::vector<CrumbEntry> PathBreadcrumbs(const std::filesystem::path& a_path);

    // Computes the parent path for navigation, or kDrivesToken when already at a drive root.
    [[nodiscard]] std::string ParentNavigationPath(const std::filesystem::path& a_path);

    // Lists subdirectories and supported image files in a_dir (never throws).
    // When a_dirPath is empty or kDrivesToken, returns the list of available Windows drives.
    [[nodiscard]] DirectoryListing ListDirectory(std::string_view a_dirPath, BrowseSort a_sort = BrowseSort::kName);

    // Quick-access places (Pictures, Desktop, Downloads, Documents, Skyrim folder, Portraits folder, and drives).
    [[nodiscard]] std::vector<PlaceEntry> QuickPlaces(const std::filesystem::path& a_portraitsFolder);
}
