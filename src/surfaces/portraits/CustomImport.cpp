#include "surfaces/portraits/CustomImport.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <system_error>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <Windows.h>
    #include <ShlObj.h>
#endif

namespace Lodestar::Portraits
{
    namespace
    {
        namespace fs = std::filesystem;

        std::string Utf8(const fs::path& a_path)
        {
            const auto text = a_path.u8string();
            return { reinterpret_cast<const char*>(text.data()), text.size() };
        }

        fs::path FromUtf8(std::string_view a_text)
        {
            return fs::path{ std::u8string{ reinterpret_cast<const char8_t*>(a_text.data()), a_text.size() } };
        }

        std::string LowerAscii(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (const unsigned char c : a_text) {
                out.push_back(static_cast<char>(std::tolower(c)));
            }
            return out;
        }

        std::string UpperAscii(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (const unsigned char c : a_text) {
                out.push_back(static_cast<char>(std::toupper(c)));
            }
            return out;
        }

        bool CaseInsensitiveLess(std::string_view a_lhs, std::string_view a_rhs)
        {
            const std::size_t n = (std::min)(a_lhs.size(), a_rhs.size());
            for (std::size_t i = 0; i < n; ++i) {
                const unsigned char lc = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a_lhs[i])));
                const unsigned char rc = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a_rhs[i])));
                if (lc != rc) {
                    return lc < rc;
                }
            }
            return a_lhs.size() < a_rhs.size();
        }

        bool IsHiddenOrSystem(const fs::path& a_path, std::string_view a_name)
        {
            if (a_name.empty() || a_name.front() == '.' || a_name.front() == '$') {
                return true;
            }
#ifdef _WIN32
            const DWORD attrs = GetFileAttributesW(a_path.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0) {
                return true;
            }
#else
            (void)a_path;
#endif
            return false;
        }

        std::vector<BrowseEntry> EnumerateDrives()
        {
            std::vector<BrowseEntry> out;
#ifdef _WIN32
            DWORD oldMode = 0;
            SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &oldMode);
            wchar_t buffer[512]{};
            const DWORD len = GetLogicalDriveStringsW(static_cast<DWORD>(std::size(buffer) - 1), buffer);
            for (const wchar_t* p = buffer; len > 0 && *p; p += wcslen(p) + 1) {
                const UINT type = GetDriveTypeW(p);
                if (type == DRIVE_UNKNOWN || type == DRIVE_NO_ROOT_DIR) {
                    continue;
                }
                const fs::path drivePath{ p };
                std::error_code ec;
                if (!fs::exists(drivePath, ec) || ec) {
                    continue;
                }
                std::string label = Utf8(drivePath);
                wchar_t     volName[MAX_PATH]{};
                if (GetVolumeInformationW(p, volName, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0) && volName[0] != L'\0') {
                    std::string vol = Utf8(fs::path{ volName });
                    if (!vol.empty()) {
                        std::string root = label;
                        if (root.ends_with('\\') || root.ends_with('/')) {
                            root.pop_back();
                        }
                        label = vol + " (" + root + ")";
                    }
                }
                out.push_back({ std::move(label), Utf8(drivePath), "drive", "", 0, 0 });
            }
            SetThreadErrorMode(oldMode, nullptr);
#endif
            return out;
        }

#ifdef _WIN32
        std::string KnownFolder(const KNOWNFOLDERID& a_id)
        {
            PWSTR wide = nullptr;
            if (FAILED(SHGetKnownFolderPath(a_id, KF_FLAG_DEFAULT, nullptr, &wide)) || !wide) {
                return {};
            }
            fs::path path{ wide };
            CoTaskMemFree(wide);
            std::error_code ec;
            if (!fs::is_directory(path, ec) || ec) {
                return {};
            }
            return Utf8(path.lexically_normal());
        }
#endif
    }

    ImportCrop SanitizeCrop(ImportCrop a_crop)
    {
        if (!std::isfinite(a_crop.zoom)) {
            a_crop.zoom = kCustomZoomMin;
        }
        if (!std::isfinite(a_crop.offsetX)) {
            a_crop.offsetX = 0.0f;
        }
        if (!std::isfinite(a_crop.offsetY)) {
            a_crop.offsetY = 0.0f;
        }
        a_crop.zoom = std::clamp(a_crop.zoom, kCustomZoomMin, kCustomZoomMax);
        a_crop.offsetX = std::clamp(a_crop.offsetX, -1.0f, 1.0f);
        a_crop.offsetY = std::clamp(a_crop.offsetY, -1.0f, 1.0f);
        return a_crop;
    }

    PixelSquare ComputeCustomCrop(std::uint32_t a_width, std::uint32_t a_height, ImportCrop a_crop)
    {
        if (a_width == 0 || a_height == 0) {
            return {};
        }
        const auto          crop = SanitizeCrop(a_crop);
        const std::uint32_t baseSide = (std::min)(a_width, a_height);
        const auto          rawSide = static_cast<std::int64_t>(std::lround(static_cast<double>(baseSide) / static_cast<double>(crop.zoom)));
        const std::uint32_t side = static_cast<std::uint32_t>(std::clamp<std::int64_t>(rawSide, 1, static_cast<std::int64_t>(baseSide)));
        const std::uint32_t maxPanX = a_width - side;
        const std::uint32_t maxPanY = a_height - side;
        const double        normX = (static_cast<double>(crop.offsetX) + 1.0) * 0.5;
        const double        normY = (static_cast<double>(crop.offsetY) + 1.0) * 0.5;
        const std::uint32_t left = static_cast<std::uint32_t>(std::clamp<std::int64_t>(
            static_cast<std::int64_t>(std::lround(static_cast<double>(maxPanX) * normX)), 0, static_cast<std::int64_t>(maxPanX)));
        const std::uint32_t top = static_cast<std::uint32_t>(std::clamp<std::int64_t>(
            static_cast<std::int64_t>(std::lround(static_cast<double>(maxPanY) * normY)), 0, static_cast<std::int64_t>(maxPanY)));
        return { left, top, side };
    }

    bool IsSupportedImageExtension(std::string_view a_ext)
    {
        if (a_ext.empty()) {
            return false;
        }
        const std::string lower = LowerAscii(a_ext.front() == '.' ? a_ext.substr(1) : a_ext);
        static constexpr std::array<std::string_view, 10> kSupported{
            "png", "jpg", "jpeg", "bmp", "gif", "tif", "tiff", "dds", "tga", "webp"
        };
        return std::ranges::find(kSupported, lower) != kSupported.end();
    }

    bool IsSupportedImagePath(const std::filesystem::path& a_path)
    {
        return IsSupportedImageExtension(Utf8(a_path.extension()));
    }

    std::uint64_t CustomImageFingerprint(const std::uint8_t* a_rgba, std::size_t a_size)
    {
        std::uint64_t hash = 0xCBF29CE484222325ull;
        constexpr std::string_view kTag = "lodestar-custom-portrait|v1|";
        for (const unsigned char c : kTag) {
            hash ^= c;
            hash *= 0x100000001B3ull;
        }
        if (a_rgba && a_size > 0) {
            for (std::size_t i = 0; i < a_size; ++i) {
                hash ^= a_rgba[i];
                hash *= 0x100000001B3ull;
            }
        }
        return hash ? hash : 1;
    }

    std::vector<CrumbEntry> PathBreadcrumbs(const std::filesystem::path& a_path)
    {
        std::vector<CrumbEntry> crumbs;
        if (a_path.empty()) {
            return crumbs;
        }
        const fs::path norm = a_path.lexically_normal();
        fs::path       accum;
        for (const auto& part : norm) {
            const std::string text = Utf8(part);
            if (text.empty() || text == "\\" || text == "/") {
                if (!accum.empty() && part == norm.root_directory()) {
                    accum /= part;
                    if (!crumbs.empty()) {
                        crumbs.back().path = Utf8(accum);
                    }
                }
                continue;
            }
            if (text == ".") {
                continue;
            }
            accum /= part;
            crumbs.push_back({ text, Utf8(accum) });
        }
        return crumbs;
    }

    std::string ParentNavigationPath(const std::filesystem::path& a_path)
    {
        if (a_path.empty()) {
            return std::string{ kDrivesToken };
        }
        fs::path norm = a_path.lexically_normal();
        // Strip trailing separator unless at root (e.g. "C:\").
        if (norm.has_relative_path() && !norm.has_filename()) {
            norm = norm.parent_path();
        }
        const fs::path parent = norm.parent_path();
        if (parent.empty() || parent == norm) {
            return std::string{ kDrivesToken };
        }
        return Utf8(parent);
    }

    DirectoryListing ListDirectory(std::string_view a_dirPath, BrowseSort a_sort)
    {
        DirectoryListing result;
        if (a_dirPath.empty() || a_dirPath == kDrivesToken) {
            result.path = std::string{ kDrivesToken };
            result.isDrives = true;
            result.entries = EnumerateDrives();
            return result;
        }

        fs::path dir = FromUtf8(a_dirPath);
        std::error_code ec;
        if (!dir.is_absolute()) {
            const fs::path abs = fs::absolute(dir, ec);
            if (!ec) {
                dir = abs;
            }
            ec.clear();
        }
        dir = dir.lexically_normal();
        if (dir.has_relative_path() && !dir.has_filename()) {
            dir = dir.parent_path();
        }

        result.path = Utf8(dir);
        result.parent = ParentNavigationPath(dir);
        result.crumbs = PathBreadcrumbs(dir);

        if (!fs::exists(dir, ec) || ec) {
            result.error = "Folder not found.";
            return result;
        }
        if (!fs::is_directory(dir, ec) || ec) {
            result.error = "Path is not a folder.";
            return result;
        }

        std::vector<BrowseEntry> dirs;
        std::vector<BrowseEntry> images;

        fs::directory_iterator it{ dir, fs::directory_options::skip_permission_denied, ec };
        if (ec) {
            result.error = "Could not open folder: " + ec.message();
            return result;
        }

        constexpr std::size_t kMaxEntries = 2000;
        for (; it != fs::directory_iterator{}; it.increment(ec)) {
            if (ec) {
                ec.clear();
                break;
            }
            const auto& entryPath = it->path();
            const auto  name = Utf8(entryPath.filename());
            if (IsHiddenOrSystem(entryPath, name)) {
                continue;
            }

            std::error_code typeEc;
            if (it->is_directory(typeEc) && !typeEc) {
                if (dirs.size() + images.size() >= kMaxEntries) {
                    continue;
                }
                dirs.push_back({ name, Utf8(entryPath), "dir", "", 0, 0 });
                continue;
            }
            typeEc.clear();
            if (!it->is_regular_file(typeEc) || typeEc) {
                continue;
            }
            const std::string extRaw = Utf8(entryPath.extension());
            if (!IsSupportedImageExtension(extRaw)) {
                continue;
            }
            if (dirs.size() + images.size() >= kMaxEntries) {
                continue;
            }

            std::uint64_t size = 0;
            std::error_code sizeEc;
            const auto fileSize = it->file_size(sizeEc);
            if (!sizeEc) {
                size = fileSize;
            }

            std::int64_t modified = 0;
            std::error_code timeEc;
            const auto written = it->last_write_time(timeEc);
            if (!timeEc) {
                const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(written);
                modified = std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
            }

            std::string extUpper = extRaw.starts_with('.') ? UpperAscii(std::string_view{ extRaw }.substr(1)) : UpperAscii(extRaw);
            images.push_back({ name, Utf8(entryPath), "image", std::move(extUpper), size, modified });
        }

        std::ranges::sort(dirs, [](const BrowseEntry& a, const BrowseEntry& b) { return CaseInsensitiveLess(a.name, b.name); });
        if (a_sort == BrowseSort::kNewest) {
            std::ranges::sort(images, [](const BrowseEntry& a, const BrowseEntry& b) {
                return a.modified != b.modified ? a.modified > b.modified : CaseInsensitiveLess(a.name, b.name);
            });
        } else {
            std::ranges::sort(images, [](const BrowseEntry& a, const BrowseEntry& b) { return CaseInsensitiveLess(a.name, b.name); });
        }

        result.entries.reserve(dirs.size() + images.size());
        for (auto& d : dirs) {
            result.entries.push_back(std::move(d));
        }
        for (auto& img : images) {
            result.entries.push_back(std::move(img));
        }
        return result;
    }

    std::vector<PlaceEntry> QuickPlaces(const std::filesystem::path& a_portraitsFolder)
    {
        std::vector<PlaceEntry> places;
        auto addFolder = [&](std::string a_id, std::string a_label, const std::string& a_path) {
            if (a_path.empty()) {
                return;
            }
            const std::string lower = LowerAscii(a_path);
            for (const auto& existing : places) {
                if (LowerAscii(existing.path) == lower) {
                    return;
                }
            }
            places.push_back({ std::move(a_id), std::move(a_label), a_path, "folder" });
        };

#ifdef _WIN32
        addFolder("pictures", "Pictures", KnownFolder(FOLDERID_Pictures));
        addFolder("desktop", "Desktop", KnownFolder(FOLDERID_Desktop));
        addFolder("downloads", "Downloads", KnownFolder(FOLDERID_Downloads));
        const std::string docs = KnownFolder(FOLDERID_Documents);
        if (!docs.empty()) {
            const fs::path skyrimShots = FromUtf8(docs) / "My Games" / "Skyrim Special Edition" / "Screenshots";
            std::error_code ec;
            if (fs::is_directory(skyrimShots, ec) && !ec) {
                addFolder("screenshots", "Screenshots", Utf8(skyrimShots.lexically_normal()));
            }
        }
        addFolder("documents", "Documents", docs);

        std::error_code cwdEc;
        const fs::path  cwd = fs::current_path(cwdEc);
        if (!cwdEc && fs::is_directory(cwd, cwdEc)) {
            addFolder("skyrim", "Skyrim", Utf8(cwd.lexically_normal()));
        }
#endif
        if (!a_portraitsFolder.empty()) {
            std::error_code ec;
            const fs::path  abs = fs::absolute(a_portraitsFolder, ec);
            if (!ec && fs::is_directory(abs, ec)) {
                addFolder("portraits", "Portraits", Utf8(abs.lexically_normal()));
            }
        }

        places.push_back({ "drives", "This PC", std::string{ kDrivesToken }, "drive" });
        return places;
    }
}
