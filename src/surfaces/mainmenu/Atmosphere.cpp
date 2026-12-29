#include "surfaces/mainmenu/Atmosphere.h"

#include <DirectXTex.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <objbase.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "AtmosphereBackdropPS.h"
#include "AtmosphereBackdropVS.h"
#include "AtmosphereFlakePS.h"
#include "AtmosphereFlakeVS.h"
#include "AtmosphereWallpaperPS.h"
#include "surfaces/mainmenu/WallpaperRules.h"

namespace Lodestar::MainMenu::Atmosphere
{
    namespace
    {
        constexpr UINT kParticleCount = 136;

        template <class T>
        struct Com
        {
            T* p = nullptr;
            Com() = default;
            Com(const Com&) = delete;
            Com& operator=(const Com&) = delete;
            ~Com()
            {
                if (p) {
                    p->Release();
                }
            }
            T** put()
            {
                reset();
                return &p;
            }
            void reset()
            {
                if (p) {
                    p->Release();
                    p = nullptr;
                }
            }
            T* operator->() const { return p; }
            T* get() const { return p; }
        };

        struct ScopedComInit
        {
            bool initialized = false;

            ScopedComInit() noexcept
            {
                const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                initialized = SUCCEEDED(hr);
            }

            ~ScopedComInit() noexcept
            {
                if (initialized) {
                    CoUninitialize();
                }
            }
        };

        struct alignas(16) FrameConstants
        {
            float timeRes[4];  // x = elapsed s, y = width px, z = height px, w = overall opacity
            float mode[4];     // x = themeId (0..4), y = linearOut (0/1), z = 0, w = 0
            float wallUv[4];   // x = scaleX, y = scaleY, z = offsetX, w = offsetY
        };

        struct alignas(16) ParticleConstants
        {
            float pGeom[kParticleCount][4];  // x = baseXNorm, y = sizePx1080, z = baseAlpha, w = plane (0/1/2)
            float pAnim[kParticleCount][4];  // x = durSec, y = delaySec (neg), z = flags (1=accent, 2=glint), w = 0
        };

        // Exact mulberry32 PRNG matching web/packages/mainmenu/src/Atmosphere.svelte.
        struct Mulberry32
        {
            std::uint32_t state;

            double Next() noexcept
            {
                state += 0x6D2B79F5u;
                std::uint32_t t = state;
                t = (t ^ (t >> 15)) * (t | 1u);
                t ^= t + ((t ^ (t >> 7)) * (t | 61u));
                return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
            }
        };

        struct LayerCfg
        {
            UINT          count;
            std::uint32_t seed;
            float         plane;
            float         minSize;
            float         maxSize;
            float         minDur;
            float         maxDur;
            float         minAlpha;
            float         maxAlpha;
            double        accentChance;
            double        glintChance;
        };

        ParticleConstants BuildParticles() noexcept
        {
            ParticleConstants out{};
            constexpr LayerCfg kLayers[] = {
                { 64, 0x51A701u, 0.0f, 2.8f, 4.8f, 24.0f, 38.0f, 0.52f, 0.86f, 0.30, 0.00 },
                { 48, 0x9B421Fu, 1.0f, 5.4f, 9.2f, 13.0f, 22.0f, 0.66f, 0.96f, 0.38, 0.25 },
                { 24, 0xC3E907u, 2.0f, 12.0f, 22.0f, 8.0f, 13.0f, 0.36f, 0.68f, 0.45, 0.00 },
            };
            UINT idx = 0;
            for (const auto& cfg : kLayers) {
                Mulberry32 rng{ cfg.seed };
                for (UINT i = 0; i < cfg.count && idx < kParticleCount; ++i, ++idx) {
                    const double xPct = ((static_cast<double>(i) + rng.Next()) / static_cast<double>(cfg.count)) * 124.0 - 10.0;
                    const double size = cfg.minSize + rng.Next() * (cfg.maxSize - cfg.minSize);
                    const double dur = cfg.minDur + rng.Next() * (cfg.maxDur - cfg.minDur);
                    const double delay = -(rng.Next() * dur);
                    const double opacity = cfg.minAlpha + rng.Next() * (cfg.maxAlpha - cfg.minAlpha);
                    const bool   accent = rng.Next() < cfg.accentChance;
                    const bool   glint = cfg.glintChance > 0.0 ? (rng.Next() < cfg.glintChance) : false;

                    out.pGeom[idx][0] = static_cast<float>(xPct / 100.0);
                    out.pGeom[idx][1] = static_cast<float>(size);
                    out.pGeom[idx][2] = static_cast<float>(opacity);
                    out.pGeom[idx][3] = cfg.plane;

                    out.pAnim[idx][0] = static_cast<float>(dur);
                    out.pAnim[idx][1] = static_cast<float>(delay);
                    out.pAnim[idx][2] = static_cast<float>((accent ? 1u : 0u) | (glint ? 2u : 0u));
                    out.pAnim[idx][3] = 0.0f;
                }
            }
            return out;
        }

        struct StagedWallpaper
        {
            std::uint64_t              generation = 0;
            UINT                       width = 0;
            UINT                       height = 0;
            std::vector<std::uint8_t>  rgba;
            std::string                name;
        };

        std::mutex      g_wallLock;
        StagedWallpaper g_stagedWall;
        std::atomic_bool g_hasWallpaper{ false };

        std::filesystem::path GameDataFolder()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            return std::filesystem::path(exe).parent_path() / L"Data";
        }

        std::string Utf8Path(const std::filesystem::path& a_path)
        {
            const auto u8 = a_path.u8string();
            return { reinterpret_cast<const char*>(u8.data()), u8.size() };
        }

        std::string TrimAscii(std::string_view a_text)
        {
            std::size_t start = 0;
            while (start < a_text.size() && (a_text[start] == ' ' || a_text[start] == '\t' || a_text[start] == '\r' || a_text[start] == '\n')) {
                ++start;
            }
            std::size_t end = a_text.size();
            while (end > start && (a_text[end - 1] == ' ' || a_text[end - 1] == '\t' || a_text[end - 1] == '\r' || a_text[end - 1] == '\n')) {
                --end;
            }
            return std::string{ a_text.substr(start, end - start) };
        }

        std::string ReadLastWallpaper(const std::filesystem::path& a_statePath)
        {
            std::ifstream in(a_statePath, std::ios::binary);
            if (!in) {
                return {};
            }
            std::string line;
            std::getline(in, line);
            return TrimAscii(line);
        }

        void WriteLastWallpaper(const std::filesystem::path& a_statePath, std::string_view a_name)
        {
            std::error_code ec;
            std::filesystem::create_directories(a_statePath.parent_path(), ec);
            auto tempPath = a_statePath;
            tempPath += L".tmp";
            {
                std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
                if (!out) {
                    return;
                }
                out.write(a_name.data(), static_cast<std::streamsize>(a_name.size()));
                out.put('\n');
                out.flush();
                if (!out) {
                    return;
                }
            }
            if (!MoveFileExW(tempPath.c_str(), a_statePath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                std::filesystem::rename(tempPath, a_statePath, ec);
                if (ec) {
                    std::filesystem::remove(tempPath, ec);
                }
            }
        }

        std::uint64_t NextRandomU64() noexcept
        {
            std::uint64_t z = 0;
            try {
                std::random_device rd;
                z = (static_cast<std::uint64_t>(rd()) << 32) ^ static_cast<std::uint64_t>(rd());
            } catch (...) {
                z = 0x9E3779B97F4A7C15ull;
            }
            z ^= static_cast<std::uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
            z ^= static_cast<std::uint64_t>(GetCurrentProcessId()) << 17;
            z ^= static_cast<std::uint64_t>(GetTickCount64());
            // SplitMix64 finalizer for uniform bit distribution.
            z += 0x9E3779B97F4A7C15ull;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }

        bool DecodeWallpaperFile(const std::filesystem::path& a_path, UINT& a_widthOut, UINT& a_heightOut, std::vector<std::uint8_t>& a_rgbaOut)
        {
            ScopedComInit         com;
            DirectX::TexMetadata  meta{};
            DirectX::ScratchImage loaded;
            const std::string     ext = Utf8Path(a_path.extension());

            HRESULT hr = E_FAIL;
            if (EqualIgnoreAsciiCase(ext, ".dds")) {
                hr = DirectX::LoadFromDDSFile(a_path.c_str(), DirectX::DDS_FLAGS_NONE, &meta, loaded);
            } else {
                // IGNORE_SRGB preserves exact encoded sRGB values in R8G8B8A8_UNORM; PSWallpaper handles linear conversion
                // when the active swapchain/UI RTV is linear (HDR/sRGB/FP16).
                hr = DirectX::LoadFromWICFile(a_path.c_str(), DirectX::WIC_FLAGS_FORCE_RGB | DirectX::WIC_FLAGS_IGNORE_SRGB, &meta, loaded);
            }
            if (FAILED(hr) || meta.width == 0 || meta.height == 0 || meta.width > 8192 || meta.height > 8192) {
                return false;
            }
            const auto* first = loaded.GetImage(0, 0, 0);
            if (!first) {
                return false;
            }

            DirectX::ScratchImage rgba;
            constexpr DXGI_FORMAT kTarget = DXGI_FORMAT_R8G8B8A8_UNORM;
            if (first->format == kTarget || first->format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
                hr = rgba.InitializeFromImage(*first);
            } else if (DirectX::IsCompressed(first->format)) {
                DirectX::ScratchImage decompressed;
                hr = DirectX::Decompress(*first, DXGI_FORMAT_UNKNOWN, decompressed);
                if (SUCCEEDED(hr) && decompressed.GetImage(0, 0, 0)) {
                    const auto* dec = decompressed.GetImage(0, 0, 0);
                    if (dec->format == kTarget || dec->format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
                        hr = rgba.InitializeFromImage(*dec);
                    } else {
                        hr = DirectX::Convert(*dec, kTarget, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba);
                    }
                }
            } else {
                hr = DirectX::Convert(*first, kTarget, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba);
            }
            if (FAILED(hr)) {
                return false;
            }
            const auto* img = rgba.GetImage(0, 0, 0);
            if (!img || !img->pixels) {
                return false;
            }

            const std::size_t rowBytes = img->width * 4;
            a_rgbaOut.resize(rowBytes * img->height);
            for (std::size_t y = 0; y < img->height; ++y) {
                std::memcpy(a_rgbaOut.data() + y * rowBytes, img->pixels + y * img->rowPitch, rowBytes);
            }
            a_widthOut = static_cast<UINT>(img->width);
            a_heightOut = static_cast<UINT>(img->height);
            return true;
        }

        struct SavedState
        {
            ID3D11RenderTargetView*   rtv = nullptr;
            ID3D11DepthStencilView*   dsv = nullptr;
            ID3D11BlendState*         blend = nullptr;
            float                     blendFactor[4]{};
            UINT                      sampleMask = 0;
            ID3D11DepthStencilState*  depth = nullptr;
            UINT                      stencilRef = 0;
            ID3D11RasterizerState*    raster = nullptr;
            D3D11_VIEWPORT            viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
            UINT                      viewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
            D3D11_RECT                scissors[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
            UINT                      scissorCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
            ID3D11InputLayout*        layout = nullptr;
            D3D11_PRIMITIVE_TOPOLOGY  topology{};
            ID3D11VertexShader*       vs = nullptr;
            ID3D11PixelShader*        ps = nullptr;
            ID3D11GeometryShader*     gs = nullptr;
            ID3D11HullShader*         hs = nullptr;
            ID3D11DomainShader*       ds = nullptr;
            ID3D11Buffer*             vsCb[2]{};
            ID3D11Buffer*             psCb[2]{};
            ID3D11ShaderResourceView* psSrv = nullptr;
            ID3D11SamplerState*       psSampler = nullptr;

            void Save(ID3D11DeviceContext* c) noexcept
            {
                c->OMGetRenderTargets(1, &rtv, &dsv);
                c->OMGetBlendState(&blend, blendFactor, &sampleMask);
                c->OMGetDepthStencilState(&depth, &stencilRef);
                c->RSGetState(&raster);
                c->RSGetViewports(&viewportCount, viewports);
                c->RSGetScissorRects(&scissorCount, scissors);
                c->IAGetInputLayout(&layout);
                c->IAGetPrimitiveTopology(&topology);
                c->VSGetShader(&vs, nullptr, nullptr);
                c->PSGetShader(&ps, nullptr, nullptr);
                c->GSGetShader(&gs, nullptr, nullptr);
                c->HSGetShader(&hs, nullptr, nullptr);
                c->DSGetShader(&ds, nullptr, nullptr);
                c->VSGetConstantBuffers(0, 2, vsCb);
                c->PSGetConstantBuffers(0, 2, psCb);
                c->PSGetShaderResources(0, 1, &psSrv);
                c->PSGetSamplers(0, 1, &psSampler);
            }

            void Restore(ID3D11DeviceContext* c) noexcept
            {
                c->OMSetRenderTargets(1, &rtv, dsv);
                c->OMSetBlendState(blend, blendFactor, sampleMask);
                c->OMSetDepthStencilState(depth, stencilRef);
                c->RSSetState(raster);
                c->RSSetViewports(viewportCount, viewports);
                c->RSSetScissorRects(scissorCount, scissors);
                c->IASetInputLayout(layout);
                c->IASetPrimitiveTopology(topology);
                c->VSSetShader(vs, nullptr, 0);
                c->PSSetShader(ps, nullptr, 0);
                c->GSSetShader(gs, nullptr, 0);
                c->HSSetShader(hs, nullptr, 0);
                c->DSSetShader(ds, nullptr, 0);
                c->VSSetConstantBuffers(0, 2, vsCb);
                c->PSSetConstantBuffers(0, 2, psCb);
                c->PSSetShaderResources(0, 1, &psSrv);
                c->PSSetSamplers(0, 1, &psSampler);
                IUnknown* held[] = { rtv, dsv, blend, depth, raster, layout, vs, ps, gs, hs, ds, vsCb[0], vsCb[1], psCb[0], psCb[1], psSrv, psSampler };
                for (auto* h : held) {
                    if (h) {
                        h->Release();
                    }
                }
            }
        };

        struct Pipeline
        {
            bool                            ready = false;
            Com<ID3D11Device>               device;
            Com<ID3D11VertexShader>         vsBackdrop;
            Com<ID3D11PixelShader>          psBackdrop;
            Com<ID3D11PixelShader>          psWallpaper;
            Com<ID3D11VertexShader>         vsFlake;
            Com<ID3D11PixelShader>          psFlake;
            Com<ID3D11Buffer>               frameCB;
            Com<ID3D11Buffer>               particleCB;
            Com<ID3D11BlendState>           blendOpaque;
            Com<ID3D11BlendState>           blendPremul;
            Com<ID3D11DepthStencilState>    depthOff;
            Com<ID3D11RasterizerState>      noCull;
            Com<ID3D11SamplerState>         linearClamp;
            Com<ID3D11Texture2D>            wallTex;
            Com<ID3D11ShaderResourceView>   wallSrv;
            std::uint64_t                   wallGen = 0;
            float                           wallW = 0.0f;
            float                           wallH = 0.0f;

            void Reset() noexcept
            {
                ready = false;
                vsBackdrop.reset();
                psBackdrop.reset();
                psWallpaper.reset();
                vsFlake.reset();
                psFlake.reset();
                frameCB.reset();
                particleCB.reset();
                blendOpaque.reset();
                blendPremul.reset();
                depthOff.reset();
                noCull.reset();
                linearClamp.reset();
                wallSrv.reset();
                wallTex.reset();
                wallGen = 0;
                wallW = 0.0f;
                wallH = 0.0f;
                device.reset();
            }

            bool Make(ID3D11Device* d) noexcept
            {
                Reset();
                if (!d) {
                    return false;
                }
                if (FAILED(d->CreateVertexShader(kAtmosphereBackdropVS, sizeof(kAtmosphereBackdropVS), nullptr, vsBackdrop.put())) ||
                    FAILED(d->CreatePixelShader(kAtmosphereBackdropPS, sizeof(kAtmosphereBackdropPS), nullptr, psBackdrop.put())) ||
                    FAILED(d->CreatePixelShader(kAtmosphereWallpaperPS, sizeof(kAtmosphereWallpaperPS), nullptr, psWallpaper.put())) ||
                    FAILED(d->CreateVertexShader(kAtmosphereFlakeVS, sizeof(kAtmosphereFlakeVS), nullptr, vsFlake.put())) ||
                    FAILED(d->CreatePixelShader(kAtmosphereFlakePS, sizeof(kAtmosphereFlakePS), nullptr, psFlake.put()))) {
                    Reset();
                    return false;
                }
                {
                    D3D11_BUFFER_DESC b{};
                    b.ByteWidth = sizeof(FrameConstants);
                    b.Usage = D3D11_USAGE_DEFAULT;
                    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                    if (FAILED(d->CreateBuffer(&b, nullptr, frameCB.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    const auto        particles = BuildParticles();
                    D3D11_BUFFER_DESC b{};
                    b.ByteWidth = sizeof(ParticleConstants);
                    b.Usage = D3D11_USAGE_IMMUTABLE;
                    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                    D3D11_SUBRESOURCE_DATA init{};
                    init.pSysMem = &particles;
                    if (FAILED(d->CreateBuffer(&b, &init, particleCB.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    // Opaque replace for Pass 0 wallpaper.
                    D3D11_BLEND_DESC bl{};
                    bl.RenderTarget[0].BlendEnable = FALSE;
                    bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                    if (FAILED(d->CreateBlendState(&bl, blendOpaque.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    // Premultiplied-alpha "over" (matches Magelight UI's UI-pass blend state for ENB/CS/TRP).
                    D3D11_BLEND_DESC bl{};
                    auto&            rt = bl.RenderTarget[0];
                    rt.BlendEnable = TRUE;
                    rt.SrcBlend = D3D11_BLEND_ONE;
                    rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
                    rt.BlendOp = D3D11_BLEND_OP_ADD;
                    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
                    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
                    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
                    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                    if (FAILED(d->CreateBlendState(&bl, blendPremul.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    D3D11_DEPTH_STENCIL_DESC ds{};
                    ds.DepthEnable = FALSE;
                    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                    if (FAILED(d->CreateDepthStencilState(&ds, depthOff.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    D3D11_RASTERIZER_DESC r{};
                    r.FillMode = D3D11_FILL_SOLID;
                    r.CullMode = D3D11_CULL_NONE;
                    r.DepthClipEnable = TRUE;
                    r.ScissorEnable = FALSE;
                    if (FAILED(d->CreateRasterizerState(&r, noCull.put()))) {
                        Reset();
                        return false;
                    }
                }
                {
                    D3D11_SAMPLER_DESC s{};
                    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                    s.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
                    s.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
                    s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
                    s.MaxLOD = D3D11_FLOAT32_MAX;
                    if (FAILED(d->CreateSamplerState(&s, linearClamp.put()))) {
                        Reset();
                        return false;
                    }
                }
                d->AddRef();
                device.p = d;
                ready = true;
                return true;
            }

            void SyncWallpaper() noexcept
            {
                if (!ready || !device.get()) {
                    return;
                }
                std::unique_lock lock{ g_wallLock, std::try_to_lock };
                if (!lock.owns_lock() || g_stagedWall.generation == wallGen) {
                    return;
                }
                if (g_stagedWall.width == 0 || g_stagedWall.height == 0 || g_stagedWall.rgba.empty()) {
                    wallSrv.reset();
                    wallTex.reset();
                    wallGen = g_stagedWall.generation;
                    wallW = 0.0f;
                    wallH = 0.0f;
                    return;
                }

                D3D11_TEXTURE2D_DESC td{};
                td.Width = g_stagedWall.width;
                td.Height = g_stagedWall.height;
                td.MipLevels = 1;
                td.ArraySize = 1;
                td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                td.SampleDesc.Count = 1;
                td.Usage = D3D11_USAGE_IMMUTABLE;
                td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                D3D11_SUBRESOURCE_DATA init{};
                init.pSysMem = g_stagedWall.rgba.data();
                init.SysMemPitch = g_stagedWall.width * 4;

                Com<ID3D11Texture2D>          tex;
                Com<ID3D11ShaderResourceView> srv;
                if (SUCCEEDED(device->CreateTexture2D(&td, &init, tex.put())) &&
                    SUCCEEDED(device->CreateShaderResourceView(tex.get(), nullptr, srv.put()))) {
                    wallTex.reset();
                    wallSrv.reset();
                    wallTex.p = tex.p;
                    tex.p = nullptr;
                    wallSrv.p = srv.p;
                    srv.p = nullptr;
                    wallW = static_cast<float>(g_stagedWall.width);
                    wallH = static_cast<float>(g_stagedWall.height);
                }
                wallGen = g_stagedWall.generation;
            }
        };

        std::mutex                                  g_gpuLock;
        Pipeline                                    g_pipeline;
        std::atomic<std::uint32_t>                  g_theme{ static_cast<std::uint32_t>(AtmosphereTheme::kSkyrim) };
        std::atomic_bool                            g_dimmed{ false };
        std::atomic_bool                            g_yielded{ false };
        std::atomic_bool                            g_active{ false };
        std::atomic_bool                            g_broken{ false };
        std::atomic_bool                            g_loggedReady{ false };
        std::atomic_bool                            g_loggedNoRtv{ false };
        std::chrono::steady_clock::time_point       g_epoch{};
        std::chrono::steady_clock::time_point       g_lastFrame{};
        float                                       g_opacity = 1.0f;

        bool IsLinearFormat(DXGI_FORMAT a_fmt) noexcept
        {
            switch (a_fmt) {
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
                return true;
            default:
                return false;
            }
        }

        // Resolves the active D3D11 device + immediate context that has the current UI render target bound.
        // Prefers the swapchain backbuffer's device (matching Magelight UI and ENB/ReShade/CS proxy wrappers),
        // falling back to BSGraphics::Renderer's context if the swapchain context has no RTV bound.
        bool AcquireActiveContext(ID3D11Device** a_deviceOut, ID3D11DeviceContext** a_ctxOut, const char** a_sourceOut) noexcept
        {
            *a_deviceOut = nullptr;
            *a_ctxOut = nullptr;
            *a_sourceOut = "none";

            auto* renderer = RE::BSGraphics::Renderer::GetSingleton();
            if (!renderer) {
                return false;
            }
            const auto& rt = renderer->GetRuntimeData();

            if (auto* swapChain = reinterpret_cast<IDXGISwapChain*>(rt.renderWindows[0].swapChain)) {
                Com<ID3D11Texture2D> backBuffer;
                if (SUCCEEDED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.put()))) &&
                    backBuffer.get()) {
                    Com<ID3D11Device> dev;
                    backBuffer->GetDevice(dev.put());
                    if (dev.get()) {
                        Com<ID3D11DeviceContext> ctx;
                        dev->GetImmediateContext(ctx.put());
                        if (ctx.get()) {
                            ID3D11RenderTargetView* probe = nullptr;
                            ctx->OMGetRenderTargets(1, &probe, nullptr);
                            if (probe) {
                                probe->Release();
                                dev->AddRef();
                                ctx->AddRef();
                                *a_deviceOut = dev.get();
                                *a_ctxOut = ctx.get();
                                *a_sourceOut = "swapchain";
                                return true;
                            }
                        }
                    }
                }
            }

            if (auto* ctx = reinterpret_cast<ID3D11DeviceContext*>(rt.context)) {
                ID3D11RenderTargetView* probe = nullptr;
                ctx->OMGetRenderTargets(1, &probe, nullptr);
                if (probe) {
                    probe->Release();
                    ID3D11Device* dev = nullptr;
                    ctx->GetDevice(&dev);
                    if (dev) {
                        ctx->AddRef();
                        *a_deviceOut = dev;
                        *a_ctxOut = ctx;
                        *a_sourceOut = "engine";
                        return true;
                    }
                }
            }
            return false;
        }

        // SEH-guarded raw D3D11 draw helper (no C++ objects with destructors on the stack).
        bool ExecuteDrawSEH(ID3D11DeviceContext* c, ID3D11RenderTargetView* rtv, float w, float h, const FrameConstants* fc,
            ID3D11Buffer* frameCB, ID3D11Buffer* particleCB, ID3D11VertexShader* vsBack, ID3D11PixelShader* psBack,
            ID3D11PixelShader* psWall, ID3D11VertexShader* vsFlake, ID3D11PixelShader* psFlake,
            ID3D11BlendState* blendOpaque, ID3D11BlendState* blendPremul, ID3D11DepthStencilState* depthOff,
            ID3D11RasterizerState* noCull, ID3D11ShaderResourceView* wallSrv, ID3D11SamplerState* linearClamp,
            bool drawWallpaper, bool drawAtmosphere) noexcept
        {
            __try {
                c->UpdateSubresource(frameCB, 0, nullptr, fc, 0, 0);

                D3D11_VIEWPORT vp{};
                vp.TopLeftX = 0.0f;
                vp.TopLeftY = 0.0f;
                vp.Width = w;
                vp.Height = h;
                vp.MinDepth = 0.0f;
                vp.MaxDepth = 1.0f;

                const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                c->OMSetRenderTargets(1, &rtv, nullptr);
                c->OMSetDepthStencilState(depthOff, 0);
                c->RSSetState(noCull);
                c->RSSetViewports(1, &vp);
                c->IASetInputLayout(nullptr);
                c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                c->GSSetShader(nullptr, nullptr, 0);
                c->HSSetShader(nullptr, nullptr, 0);
                c->DSSetShader(nullptr, nullptr, 0);

                ID3D11Buffer* cbs[2] = { frameCB, particleCB };
                c->VSSetConstantBuffers(0, 2, cbs);
                c->PSSetConstantBuffers(0, 2, cbs);

                // Pass 0: Opaque aspect-preserving rotating main menu wallpaper.
                if (drawWallpaper && wallSrv) {
                    c->OMSetBlendState(blendOpaque, blendFactor, 0xFFFFFFFFu);
                    c->VSSetShader(vsBack, nullptr, 0);
                    c->PSSetShader(psWall, nullptr, 0);
                    c->PSSetShaderResources(0, 1, &wallSrv);
                    c->PSSetSamplers(0, 1, &linearClamp);
                    c->Draw(3, 0);
                    ID3D11ShaderResourceView* nullSrv = nullptr;
                    c->PSSetShaderResources(0, 1, &nullSrv);
                }

                // Pass 1 & 2: Upper sky glow, 3 rolling horizon mist banks, and 136 instanced parallax snow/dust quads.
                if (drawAtmosphere && fc->timeRes[3] > 0.001f) {
                    c->OMSetBlendState(blendPremul, blendFactor, 0xFFFFFFFFu);
                    c->VSSetShader(vsBack, nullptr, 0);
                    c->PSSetShader(psBack, nullptr, 0);
                    c->Draw(3, 0);

                    c->VSSetShader(vsFlake, nullptr, 0);
                    c->PSSetShader(psFlake, nullptr, 0);
                    c->DrawInstanced(6, kParticleCount, 0, 0);
                }
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }
    }

    void SetTheme(AtmosphereTheme a_theme) noexcept
    {
        g_theme.store(static_cast<std::uint32_t>(a_theme), std::memory_order_relaxed);
    }

    void SetTheme(std::string_view a_theme) noexcept
    {
        SetTheme(AtmosphereThemeOf(a_theme));
    }

    void SetDimmed(bool a_dimmed) noexcept
    {
        g_dimmed.store(a_dimmed, std::memory_order_relaxed);
    }

    void SetYielded(bool a_yielded) noexcept
    {
        g_yielded.store(a_yielded, std::memory_order_relaxed);
    }

    bool HasWallpaper() noexcept
    {
        return g_hasWallpaper.load(std::memory_order_acquire);
    }

    bool SelectNextWallpaper() noexcept
    {
        try {
            const auto dataDir = GameDataFolder();
            const auto wallDir = dataDir / L"Interface" / L"Lodestar" / L"wallpapers";
            const auto statePath = dataDir / L"SKSE" / L"Plugins" / L"Lodestar" / L"mainmenu-wallpaper.txt";

            std::error_code ec;
            if (!std::filesystem::is_directory(wallDir, ec) || ec) {
                SKSE::log::info("[mainmenu] wallpaper: folder not found at {}", Utf8Path(wallDir));
                return false;
            }

            struct Candidate
            {
                std::string           name;
                std::filesystem::path path;
            };
            std::vector<Candidate> candidates;
            for (const auto& entry : std::filesystem::directory_iterator(wallDir, ec)) {
                if (ec) {
                    break;
                }
                if (!entry.is_regular_file(ec) || ec) {
                    ec.clear();
                    continue;
                }
                const auto ext = Utf8Path(entry.path().extension());
                if (!IsSupportedWallpaperExtension(ext)) {
                    continue;
                }
                candidates.push_back({ Utf8Path(entry.path().filename()), entry.path() });
            }
            if (candidates.empty()) {
                SKSE::log::info("[mainmenu] wallpaper: no supported images in {}", Utf8Path(wallDir));
                return false;
            }
            std::ranges::sort(candidates, [](const Candidate& a, const Candidate& b) {
                const auto n = (std::min)(a.name.size(), b.name.size());
                for (std::size_t i = 0; i < n; ++i) {
                    const auto ca = std::tolower(static_cast<unsigned char>(a.name[i]));
                    const auto cb = std::tolower(static_cast<unsigned char>(b.name[i]));
                    if (ca != cb) {
                        return ca < cb;
                    }
                }
                return a.name.size() < b.name.size();
            });

            std::vector<std::string> names;
            names.reserve(candidates.size());
            for (const auto& c : candidates) {
                names.push_back(c.name);
            }

            std::string last = ReadLastWallpaper(statePath);
            if (last.empty()) {
                const std::scoped_lock lock{ g_wallLock };
                last = g_stagedWall.name;
            }

            const auto pickedIdx = PickNextWallpaperIndex(names, last, NextRandomU64());
            if (!pickedIdx) {
                return false;
            }

            // Try the chosen wallpaper first; if unreadable/corrupt, fall back through remaining candidates.
            for (std::size_t attempt = 0; attempt < candidates.size(); ++attempt) {
                const std::size_t         idx = (*pickedIdx + attempt) % candidates.size();
                const auto&               cand = candidates[idx];
                UINT                      w = 0;
                UINT                      h = 0;
                std::vector<std::uint8_t> rgba;
                if (!DecodeWallpaperFile(cand.path, w, h, rgba)) {
                    SKSE::log::warn("[mainmenu] wallpaper: failed to decode {}", cand.name);
                    continue;
                }
                WriteLastWallpaper(statePath, cand.name);
                {
                    const std::scoped_lock lock{ g_wallLock };
                    ++g_stagedWall.generation;
                    g_stagedWall.width = w;
                    g_stagedWall.height = h;
                    g_stagedWall.rgba = std::move(rgba);
                    g_stagedWall.name = cand.name;
                }
                g_hasWallpaper.store(true, std::memory_order_release);
                SKSE::log::info("[mainmenu] wallpaper: selected \"{}\" ({}x{}, {} of {}, previous \"{}\")",
                    cand.name, w, h, idx + 1, candidates.size(), last.empty() ? "none" : last);
                return true;
            }
            return false;
        } catch (...) {
            SKSE::log::warn("[mainmenu] wallpaper: unexpected error while selecting next background");
            return false;
        }
    }

    bool Active() noexcept
    {
        return g_active.load(std::memory_order_acquire) && !g_broken.load(std::memory_order_acquire);
    }

    bool Draw(bool a_drawWallpaper, bool a_drawAtmosphere) noexcept
    {
        if (g_broken.load(std::memory_order_acquire)) {
            return false;
        }
        const bool wantWall = a_drawWallpaper && g_hasWallpaper.load(std::memory_order_acquire);
        if (!wantWall && !a_drawAtmosphere) {
            return false;
        }
        std::unique_lock lock{ g_gpuLock, std::try_to_lock };
        if (!lock.owns_lock()) {
            return a_drawAtmosphere && g_active.load(std::memory_order_acquire);
        }

        const auto now = std::chrono::steady_clock::now();
        if (g_epoch.time_since_epoch().count() == 0) {
            g_epoch = now;
            g_lastFrame = now;
        }
        const float elapsed = std::chrono::duration<float>(now - g_epoch).count();
        const float dt = std::clamp(std::chrono::duration<float>(now - g_lastFrame).count(), 0.0f, 0.25f);
        g_lastFrame = now;

        const float targetOpacity = g_yielded.load(std::memory_order_relaxed) ? 0.0f :
                                    (g_dimmed.load(std::memory_order_relaxed) ? 0.32f : 1.0f);
        if (dt > 0.0f) {
            const float step = 1.0f - std::exp(-dt * 12.0f);
            g_opacity += (targetOpacity - g_opacity) * step;
            if (std::abs(targetOpacity - g_opacity) < 0.002f) {
                g_opacity = targetOpacity;
            }
        }
        const bool drawAtmoNow = a_drawAtmosphere && g_opacity > 0.001f;
        if (!wantWall && !drawAtmoNow) {
            return a_drawAtmosphere && g_active.load(std::memory_order_acquire);
        }

        Com<ID3D11Device>        dev;
        Com<ID3D11DeviceContext> ctx;
        const char*              source = "none";
        if (!AcquireActiveContext(dev.put(), ctx.put(), &source)) {
            if (!g_loggedNoRtv.exchange(true)) {
                SKSE::log::warn("[mainmenu] native snow atmosphere: no bound D3D11 render target in MistMenu::PostDisplay");
            }
            return false;
        }
        if (FAILED(dev->GetDeviceRemovedReason())) {
            g_broken.store(true, std::memory_order_release);
            g_active.store(false, std::memory_order_release);
            return false;
        }

        if (!g_pipeline.ready || g_pipeline.device.get() != dev.get()) {
            if (!g_pipeline.Make(dev.get())) {
                g_broken.store(true, std::memory_order_release);
                g_active.store(false, std::memory_order_release);
                SKSE::log::warn("[mainmenu] native snow atmosphere: D3D11 pipeline creation failed (falling back to HTML)");
                return false;
            }
        }
        if (wantWall) {
            g_pipeline.SyncWallpaper();
        }
        const bool drawWallNow = wantWall && g_pipeline.wallSrv.get() != nullptr;
        if (!drawWallNow && !drawAtmoNow) {
            return a_drawAtmosphere && g_active.load(std::memory_order_acquire);
        }

        SavedState saved;
        saved.Save(ctx.get());
        if (!saved.rtv) {
            saved.Restore(ctx.get());
            return false;
        }

        float       width = 0.0f;
        float       height = 0.0f;
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
        {
            Com<ID3D11Resource> res;
            saved.rtv->GetResource(res.put());
            Com<ID3D11Texture2D> tex;
            if (res.get() && SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(tex.put()))) && tex.get()) {
                D3D11_TEXTURE2D_DESC desc{};
                tex->GetDesc(&desc);
                width = static_cast<float>(desc.Width);
                height = static_cast<float>(desc.Height);
                format = desc.Format;
            }
        }
        if (width <= 0.0f || height <= 0.0f) {
            saved.Restore(ctx.get());
            return false;
        }

        const CoverUv cover = drawWallNow ? ComputeCoverUv(width, height, g_pipeline.wallW, g_pipeline.wallH) : CoverUv{};

        FrameConstants fc{};
        fc.timeRes[0] = elapsed;
        fc.timeRes[1] = width;
        fc.timeRes[2] = height;
        fc.timeRes[3] = drawAtmoNow ? g_opacity : 0.0f;
        fc.mode[0] = static_cast<float>(g_theme.load(std::memory_order_relaxed));
        fc.mode[1] = IsLinearFormat(format) ? 1.0f : 0.0f;
        fc.mode[2] = 0.0f;
        fc.mode[3] = 0.0f;
        fc.wallUv[0] = cover.scaleX;
        fc.wallUv[1] = cover.scaleY;
        fc.wallUv[2] = cover.offsetX;
        fc.wallUv[3] = cover.offsetY;

        const bool ok = ExecuteDrawSEH(ctx.get(), saved.rtv, width, height, &fc, g_pipeline.frameCB.get(), g_pipeline.particleCB.get(),
            g_pipeline.vsBackdrop.get(), g_pipeline.psBackdrop.get(), g_pipeline.psWallpaper.get(),
            g_pipeline.vsFlake.get(), g_pipeline.psFlake.get(),
            g_pipeline.blendOpaque.get(), g_pipeline.blendPremul.get(), g_pipeline.depthOff.get(), g_pipeline.noCull.get(),
            g_pipeline.wallSrv.get(), g_pipeline.linearClamp.get(), drawWallNow, drawAtmoNow);

        saved.Restore(ctx.get());

        if (!ok) {
            g_broken.store(true, std::memory_order_release);
            g_active.store(false, std::memory_order_release);
            SKSE::log::warn("[mainmenu] native snow atmosphere: exception during D3D11 draw (falling back to HTML)");
            return false;
        }

        if (a_drawAtmosphere) {
            g_active.store(true, std::memory_order_release);
            if (!g_loggedReady.exchange(true)) {
                SKSE::log::info("[mainmenu] native D3D11 snow atmosphere active ({} context, {}x{}, format {}, theme {}, wallpaper {})",
                    source, static_cast<UINT>(width), static_cast<UINT>(height), static_cast<int>(format),
                    g_theme.load(std::memory_order_relaxed), drawWallNow ? "on" : "off");
            }
            return true;
        }
        return false;
    }
}
