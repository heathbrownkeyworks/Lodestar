#include "surfaces/portraits/ImageImport.h"

#include <DirectXTex.h>
#include <wincodec.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <list>
#include <mutex>
#include <stop_token>
#include <system_error>
#include <thread>
#include <unordered_map>

namespace Lodestar::Portraits::ImageImport
{
    namespace
    {
        namespace fs = std::filesystem;

        std::string LowerAscii(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (const unsigned char c : a_text) {
                out.push_back(static_cast<char>(std::tolower(c)));
            }
            return out;
        }

        fs::path FromUtf8(std::string_view a_text)
        {
            return fs::path{ std::u8string{ reinterpret_cast<const char8_t*>(a_text.data()), a_text.size() } };
        }

        std::string Utf8(const fs::path& a_path)
        {
            const auto text = a_path.u8string();
            return { reinterpret_cast<const char*>(text.data()), text.size() };
        }

        std::string Base64(const std::uint8_t* a_data, std::size_t a_size)
        {
            constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string    out;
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

        // Loads a supported image file into an RGBA8 ScratchImage (UNORM with sRGB pixel values intact).
        bool LoadRgba(const fs::path& a_sourcePath, DirectX::ScratchImage& a_rgbaOut, std::uint32_t& a_origW, std::uint32_t& a_origH, std::string& a_error)
        {
            std::error_code ec;
            if (!fs::is_regular_file(a_sourcePath, ec) || ec) {
                a_error = "Image file not found.";
                return false;
            }
            const auto fileSize = fs::file_size(a_sourcePath, ec);
            if (ec || fileSize == 0) {
                a_error = "Image file is empty or unreadable.";
                return false;
            }
            if (fileSize > kCustomMaxFileBytes) {
                a_error = "Image file is larger than 50 MB.";
                return false;
            }

            const std::string ext = LowerAscii(Utf8(a_sourcePath.extension()));
            if (!IsSupportedImageExtension(ext)) {
                a_error = "Unsupported image format.";
                return false;
            }

            DirectX::TexMetadata  meta{};
            DirectX::ScratchImage loaded;
            HRESULT               hr = E_FAIL;
            if (ext == ".dds") {
                hr = DirectX::LoadFromDDSFile(a_sourcePath.c_str(), DirectX::DDS_FLAGS_NONE, &meta, loaded);
            } else if (ext == ".tga") {
                hr = DirectX::LoadFromTGAFile(a_sourcePath.c_str(), DirectX::TGA_FLAGS_NONE, &meta, loaded);
            } else {
                // IGNORE_SRGB preserves exact encoded sRGB values in UNORM so we do not double-apply gamma when saving with FORCE_SRGB.
                hr = DirectX::LoadFromWICFile(a_sourcePath.c_str(), DirectX::WIC_FLAGS_FORCE_RGB | DirectX::WIC_FLAGS_IGNORE_SRGB, &meta, loaded);
            }
            if (FAILED(hr)) {
                a_error = "Could not decode image file.";
                return false;
            }
            if (meta.width == 0 || meta.height == 0 || meta.width > kCustomMaxDimension || meta.height > kCustomMaxDimension) {
                a_error = "Image dimensions are invalid or exceed 16384 px.";
                return false;
            }
            const auto* first = loaded.GetImage(0, 0, 0);
            if (!first) {
                a_error = "Image contains no readable pixel data.";
                return false;
            }

            a_origW = static_cast<std::uint32_t>(meta.width);
            a_origH = static_cast<std::uint32_t>(meta.height);

            constexpr DXGI_FORMAT kTarget = DXGI_FORMAT_R8G8B8A8_UNORM;
            if (first->format == kTarget) {
                hr = a_rgbaOut.InitializeFromImage(*first);
            } else if (DirectX::IsCompressed(first->format)) {
                DirectX::ScratchImage decompressed;
                hr = DirectX::Decompress(*first, DXGI_FORMAT_UNKNOWN, decompressed);
                if (SUCCEEDED(hr)) {
                    const auto* dec = decompressed.GetImage(0, 0, 0);
                    if (!dec) {
                        hr = E_FAIL;
                    } else if (dec->format == kTarget || dec->format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
                        hr = a_rgbaOut.InitializeFromImage(*dec);
                    } else {
                        hr = DirectX::Convert(*dec, kTarget, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, a_rgbaOut);
                    }
                }
            } else if (first->format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
                hr = a_rgbaOut.InitializeFromImage(*first);
            } else {
                hr = DirectX::Convert(*first, kTarget, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, a_rgbaOut);
            }
            if (FAILED(hr) || !a_rgbaOut.GetImage(0, 0, 0)) {
                a_error = "Could not convert image to RGBA.";
                return false;
            }
            a_rgbaOut.OverrideFormat(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
            return true;
        }

        // LRU cache for decoded thumbnails keyed by "<lower-path>|<size>|<mtime>".
        struct ThumbCacheKey
        {
            std::string   key;
            EncodedPreview value;
        };

        constexpr std::size_t kThumbCacheMax = 128;
        std::mutex            g_thumbCacheLock;
        std::list<ThumbCacheKey>                                          g_thumbLru;
        std::unordered_map<std::string, std::list<ThumbCacheKey>::iterator> g_thumbIndex;

        std::string MakeThumbCacheKey(const fs::path& a_path, std::uint32_t a_maxSide)
        {
            std::error_code ec;
            const auto      size = fs::file_size(a_path, ec);
            if (ec) {
                return {};
            }
            const auto mtime = fs::last_write_time(a_path, ec);
            if (ec) {
                return {};
            }
            return LowerAscii(Utf8(a_path)) + "|" + std::to_string(a_maxSide) + "|" + std::to_string(size) + "|" +
                   std::to_string(mtime.time_since_epoch().count());
        }

        std::optional<EncodedPreview> FindThumbCache(const std::string& a_key)
        {
            if (a_key.empty()) {
                return std::nullopt;
            }
            const std::scoped_lock lock{ g_thumbCacheLock };
            const auto             it = g_thumbIndex.find(a_key);
            if (it == g_thumbIndex.end()) {
                return std::nullopt;
            }
            g_thumbLru.splice(g_thumbLru.begin(), g_thumbLru, it->second);
            return it->second->value;
        }

        void PutThumbCache(const std::string& a_key, const EncodedPreview& a_value)
        {
            if (a_key.empty() || !a_value.ok) {
                return;
            }
            const std::scoped_lock lock{ g_thumbCacheLock };
            if (const auto it = g_thumbIndex.find(a_key); it != g_thumbIndex.end()) {
                it->second->value = a_value;
                g_thumbLru.splice(g_thumbLru.begin(), g_thumbLru, it->second);
                return;
            }
            if (g_thumbLru.size() >= kThumbCacheMax) {
                g_thumbIndex.erase(g_thumbLru.back().key);
                g_thumbLru.pop_back();
            }
            g_thumbLru.push_front({ a_key, a_value });
            g_thumbIndex[a_key] = g_thumbLru.begin();
        }

        // Dedicated background worker for Custom Portraits browsing & previewing so it never blocks
        // live portrait capture writes or the game thread.
        class BrowseWorker
        {
        public:
            ~BrowseWorker() { Stop(); }

            void EnqueueList(std::uint64_t a_reqId, std::string a_path, BrowseSort a_sort,
                std::function<void(std::uint64_t, DirectoryListing)> a_onDone)
            {
                const std::uint64_t gen = _browseGen.fetch_add(1, std::memory_order_acq_rel) + 1;
                std::scoped_lock    lock{ _mutex };
                if (_stopping) {
                    return;
                }
                EnsureStarted();
                // Drop stale pending list jobs; only the latest navigation matters.
                _listJob = ListJob{ gen, a_reqId, std::move(a_path), a_sort, std::move(a_onDone) };
                _cv.notify_one();
            }

            void EnqueueThumbnails(std::uint64_t a_reqId, std::vector<std::string> a_paths,
                std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onEach)
            {
                const std::uint64_t gen = _thumbGen.fetch_add(1, std::memory_order_acq_rel) + 1;
                std::scoped_lock    lock{ _mutex };
                if (_stopping) {
                    return;
                }
                EnsureStarted();
                _thumbJobs.clear();
                for (auto& path : a_paths) {
                    _thumbJobs.push_back(ThumbJob{ gen, a_reqId, std::move(path), a_onEach });
                }
                _cv.notify_one();
            }

            void EnqueuePreview(std::uint64_t a_reqId, std::string a_path,
                std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onDone)
            {
                const std::uint64_t gen = _previewGen.fetch_add(1, std::memory_order_acq_rel) + 1;
                std::scoped_lock    lock{ _mutex };
                if (_stopping) {
                    return;
                }
                EnsureStarted();
                _previewJob = PreviewJob{ gen, a_reqId, std::move(a_path), std::move(a_onDone) };
                _cv.notify_one();
            }

            void CancelBrowse()
            {
                _browseGen.fetch_add(1, std::memory_order_acq_rel);
                std::scoped_lock lock{ _mutex };
                _listJob.reset();
            }

            void CancelThumbnails()
            {
                _thumbGen.fetch_add(1, std::memory_order_acq_rel);
                std::scoped_lock lock{ _mutex };
                _thumbJobs.clear();
            }

            void CancelAll()
            {
                _browseGen.fetch_add(1, std::memory_order_acq_rel);
                _thumbGen.fetch_add(1, std::memory_order_acq_rel);
                _previewGen.fetch_add(1, std::memory_order_acq_rel);
                std::scoped_lock lock{ _mutex };
                _listJob.reset();
                _previewJob.reset();
                _thumbJobs.clear();
            }

            void Stop()
            {
                {
                    std::scoped_lock lock{ _mutex };
                    if (_stopping) {
                        return;
                    }
                    _stopping = true;
                    _listJob.reset();
                    _previewJob.reset();
                    _thumbJobs.clear();
                }
                if (_thread.joinable()) {
                    _thread.request_stop();
                    _cv.notify_all();
                    _thread.join();
                }
            }

        private:
            struct ListJob
            {
                std::uint64_t                                        gen = 0;
                std::uint64_t                                        reqId = 0;
                std::string                                          path;
                BrowseSort                                           sort = BrowseSort::kName;
                std::function<void(std::uint64_t, DirectoryListing)> onDone;
            };

            struct PreviewJob
            {
                std::uint64_t                                                   gen = 0;
                std::uint64_t                                                   reqId = 0;
                std::string                                                     path;
                std::function<void(std::uint64_t, std::string, EncodedPreview)> onDone;
            };

            struct ThumbJob
            {
                std::uint64_t                                                   gen = 0;
                std::uint64_t                                                   reqId = 0;
                std::string                                                     path;
                std::function<void(std::uint64_t, std::string, EncodedPreview)> onEach;
            };

            void EnsureStarted()
            {
                if (!_thread.joinable()) {
                    _thread = std::jthread([this](std::stop_token a_stop) { Run(std::move(a_stop)); });
                }
            }

            void Run(std::stop_token a_stop)
            {
                const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                for (;;) {
                    std::optional<ListJob>    listJob;
                    std::optional<PreviewJob> previewJob;
                    std::optional<ThumbJob>   thumbJob;
                    {
                        std::unique_lock lock{ _mutex };
                        _cv.wait(lock, a_stop, [this] { return _stopping || _listJob.has_value() || _previewJob.has_value() || !_thumbJobs.empty(); });
                        if (_stopping || a_stop.stop_requested()) {
                            break;
                        }
                        // Priority: directory listing first, then active preview, then grid thumbnails.
                        if (_listJob) {
                            listJob = std::move(_listJob);
                            _listJob.reset();
                        } else if (_previewJob) {
                            previewJob = std::move(_previewJob);
                            _previewJob.reset();
                        } else if (!_thumbJobs.empty()) {
                            thumbJob = std::move(_thumbJobs.front());
                            _thumbJobs.pop_front();
                        }
                    }

                    if (listJob) {
                        if (listJob->gen != _browseGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        auto listing = std::make_shared<DirectoryListing>(ListDirectory(listJob->path, listJob->sort));
                        if (listJob->gen != _browseGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        if (auto* tasks = SKSE::GetTaskInterface()) {
                            auto cb = std::move(listJob->onDone);
                            const auto reqId = listJob->reqId;
                            const auto gen = listJob->gen;
                            tasks->AddTask([this, gen, reqId, listing = std::move(listing), cb = std::move(cb)] {
                                if (gen == _browseGen.load(std::memory_order_acquire) && cb) {
                                    cb(reqId, std::move(*listing));
                                }
                            });
                        }
                    } else if (previewJob) {
                        if (previewJob->gen != _previewGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        const auto fsPath = FromUtf8(previewJob->path);
                        const auto cacheKey = MakeThumbCacheKey(fsPath, kCustomPreviewSide);
                        EncodedPreview encoded;
                        if (auto cached = FindThumbCache(cacheKey)) {
                            encoded = std::move(*cached);
                        } else {
                            encoded = DecodePreview(fsPath, kCustomPreviewSide);
                            if (encoded.ok) {
                                PutThumbCache(cacheKey, encoded);
                            }
                        }
                        if (previewJob->gen != _previewGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        if (auto* tasks = SKSE::GetTaskInterface()) {
                            auto cb = std::move(previewJob->onDone);
                            auto path = std::move(previewJob->path);
                            auto out = std::make_shared<EncodedPreview>(std::move(encoded));
                            const auto reqId = previewJob->reqId;
                            const auto gen = previewJob->gen;
                            tasks->AddTask([this, gen, reqId, path = std::move(path), out = std::move(out), cb = std::move(cb)] {
                                if (gen == _previewGen.load(std::memory_order_acquire) && cb) {
                                    cb(reqId, std::move(path), std::move(*out));
                                }
                            });
                        }
                    } else if (thumbJob) {
                        if (thumbJob->gen != _thumbGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        const auto fsPath = FromUtf8(thumbJob->path);
                        const auto cacheKey = MakeThumbCacheKey(fsPath, kCustomThumbSide);
                        EncodedPreview encoded;
                        if (auto cached = FindThumbCache(cacheKey)) {
                            encoded = std::move(*cached);
                        } else {
                            encoded = DecodePreview(fsPath, kCustomThumbSide);
                            if (encoded.ok) {
                                PutThumbCache(cacheKey, encoded);
                            }
                        }
                        if (thumbJob->gen != _thumbGen.load(std::memory_order_acquire)) {
                            continue;
                        }
                        if (auto* tasks = SKSE::GetTaskInterface()) {
                            auto cb = std::move(thumbJob->onEach);
                            auto path = std::move(thumbJob->path);
                            auto out = std::make_shared<EncodedPreview>(std::move(encoded));
                            const auto reqId = thumbJob->reqId;
                            const auto gen = thumbJob->gen;
                            tasks->AddTask([this, gen, reqId, path = std::move(path), out = std::move(out), cb = std::move(cb)] {
                                if (gen == _thumbGen.load(std::memory_order_acquire) && cb) {
                                    cb(reqId, std::move(path), std::move(*out));
                                }
                            });
                        }
                    }
                }
                if (SUCCEEDED(com)) {
                    CoUninitialize();
                }
            }

            std::atomic<std::uint64_t> _browseGen{ 0 };
            std::atomic<std::uint64_t> _thumbGen{ 0 };
            std::atomic<std::uint64_t> _previewGen{ 0 };
            std::mutex                 _mutex;
            std::condition_variable_any _cv;
            std::optional<ListJob>     _listJob;
            std::optional<PreviewJob>  _previewJob;
            std::deque<ThumbJob>       _thumbJobs;
            bool                       _stopping = false;
            std::jthread               _thread;
        };

        BrowseWorker g_browseWorker;
    }

    EncodedPreview DecodePreview(const std::filesystem::path& a_sourcePath, std::uint32_t a_maxSide)
    {
        EncodedPreview out;
        DirectX::ScratchImage rgba;
        if (!LoadRgba(a_sourcePath, rgba, out.width, out.height, out.error)) {
            return out;
        }
        const DirectX::Image* image = rgba.GetImage(0, 0, 0);
        if (!image) {
            out.error = "Image contains no pixels.";
            return out;
        }

        DirectX::ScratchImage resized;
        const std::size_t     longest = (std::max)(image->width, image->height);
        if (a_maxSide > 0 && longest > a_maxSide) {
            const std::size_t targetW = (std::max)(std::size_t{ 1 }, image->width * a_maxSide / longest);
            const std::size_t targetH = (std::max)(std::size_t{ 1 }, image->height * a_maxSide / longest);
            if (SUCCEEDED(DirectX::Resize(*image, targetW, targetH, DirectX::TEX_FILTER_FANT | DirectX::TEX_FILTER_SRGB, resized))) {
                if (const auto* r = resized.GetImage(0, 0, 0)) {
                    image = r;
                }
            }
        }

        DirectX::Blob png;
        const HRESULT saved = DirectX::SaveToWICMemory(*image, DirectX::WIC_FLAGS_FORCE_SRGB, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), png);
        if (FAILED(saved) || !png.GetBufferPointer() || png.GetBufferSize() == 0) {
            out.error = "Could not encode preview PNG.";
            return out;
        }

        out.ok = true;
        out.dataUrl = "data:image/png;base64," + Base64(static_cast<const std::uint8_t*>(png.GetBufferPointer()), png.GetBufferSize());
        return out;
    }

    BakedPortrait BakePortrait(const std::filesystem::path& a_sourcePath, ImportCrop a_crop)
    {
        BakedPortrait out;
        DirectX::ScratchImage rgba;
        std::uint32_t         origW = 0;
        std::uint32_t         origH = 0;
        if (!LoadRgba(a_sourcePath, rgba, origW, origH, out.error)) {
            return out;
        }
        const DirectX::Image* src = rgba.GetImage(0, 0, 0);
        if (!src) {
            out.error = "Image contains no pixels.";
            return out;
        }

        const PixelSquare square = ComputeCustomCrop(origW, origH, a_crop);
        if (square.side == 0 || square.left + square.side > src->width || square.top + square.side > src->height) {
            out.error = "Invalid crop bounds for image.";
            return out;
        }

        DirectX::ScratchImage cropped;
        if (FAILED(cropped.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, square.side, square.side, 1, 1))) {
            out.error = "Could not allocate cropped portrait image.";
            return out;
        }
        const DirectX::Image* cropImg = cropped.GetImage(0, 0, 0);
        if (!cropImg) {
            out.error = "Could not access cropped image buffer.";
            return out;
        }
        const std::size_t copyBytes = std::size_t{ square.side } * 4;
        for (std::uint32_t y = 0; y < square.side; ++y) {
            const std::uint8_t* srcRow = src->pixels + std::size_t{ square.top + y } * src->rowPitch + std::size_t{ square.left } * 4;
            std::uint8_t*       dstRow = cropImg->pixels + std::size_t{ y } * cropImg->rowPitch;
            std::memcpy(dstRow, srcRow, copyBytes);
        }

        const DirectX::Image* finalImg = cropImg;
        DirectX::ScratchImage scaled;
        if (square.side != kCustomOutputSide) {
            if (FAILED(DirectX::Resize(*cropImg, kCustomOutputSide, kCustomOutputSide, DirectX::TEX_FILTER_CUBIC | DirectX::TEX_FILTER_SRGB, scaled))) {
                if (FAILED(DirectX::Resize(*cropImg, kCustomOutputSide, kCustomOutputSide, DirectX::TEX_FILTER_FANT | DirectX::TEX_FILTER_SRGB, scaled))) {
                    out.error = "Could not resize portrait to 512x512.";
                    return out;
                }
            }
            finalImg = scaled.GetImage(0, 0, 0);
            if (!finalImg) {
                out.error = "Could not access resized portrait buffer.";
                return out;
            }
        }

        out.width = kCustomOutputSide;
        out.height = kCustomOutputSide;
        out.rgba.resize(std::size_t{ kCustomOutputSide } * std::size_t{ kCustomOutputSide } * 4);
        const std::size_t dstStride = std::size_t{ kCustomOutputSide } * 4;
        for (std::uint32_t y = 0; y < kCustomOutputSide; ++y) {
            const std::uint8_t* row = finalImg->pixels + std::size_t{ y } * finalImg->rowPitch;
            std::memcpy(out.rgba.data() + std::size_t{ y } * dstStride, row, dstStride);
        }
        out.fingerprint = CustomImageFingerprint(out.rgba.data(), out.rgba.size());
        out.ok = true;
        return out;
    }

    void RequestList(std::uint64_t a_reqId, std::string a_path, BrowseSort a_sort,
        std::function<void(std::uint64_t, DirectoryListing)> a_onDone)
    {
        g_browseWorker.EnqueueList(a_reqId, std::move(a_path), a_sort, std::move(a_onDone));
    }

    void RequestThumbnails(std::uint64_t a_reqId, std::vector<std::string> a_paths,
        std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onEach)
    {
        g_browseWorker.EnqueueThumbnails(a_reqId, std::move(a_paths), std::move(a_onEach));
    }

    void RequestPreview(std::uint64_t a_reqId, std::string a_path,
        std::function<void(std::uint64_t, std::string, EncodedPreview)> a_onDone)
    {
        g_browseWorker.EnqueuePreview(a_reqId, std::move(a_path), std::move(a_onDone));
    }

    void CancelBrowse()
    {
        g_browseWorker.CancelBrowse();
    }

    void CancelThumbnails()
    {
        g_browseWorker.CancelThumbnails();
    }

    void CancelAll()
    {
        g_browseWorker.CancelAll();
    }
}
