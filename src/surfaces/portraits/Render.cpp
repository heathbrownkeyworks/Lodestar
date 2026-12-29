#include "surfaces/portraits/Render.h"

#include <d3d11.h>
#include <dxgi1_6.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <mutex>
#include <optional>
#include <string>

#include "PortraitPS.h"
#include "PortraitVS.h"

namespace Lodestar::Portraits::Render
{
    namespace
    {
        constexpr UINT  kSize = 512;
        constexpr float kCreatureHalfHeight = 14.0f;

        double Ms(std::chrono::steady_clock::time_point a_from)
        {
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a_from).count();
        }

        Vec3 ToVec3(const RE::NiPoint3& a_p)
        {
            return { a_p.x, a_p.y, a_p.z };
        }

        std::string Lower(const char* a_text)
        {
            std::string text = a_text ? a_text : "";
            std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        }

        RE::NiAVObject* FindHead(RE::NiAVObject* a_object)
        {
            auto* node = a_object ? a_object->AsNode() : nullptr;
            if (!node) {
                return nullptr;
            }
            if (Lower(a_object->name.c_str()).find("head") != std::string::npos) {
                return a_object;
            }
            for (const auto& child : node->GetChildren()) {
                if (auto* found = FindHead(child.get())) {
                    return found;
                }
            }
            return nullptr;
        }

        Projected Project(RE::NiCamera& a_camera, Vec3 a_point)
        {
            Projected p;
            p.front = a_camera.WorldPtToScreenPt3(RE::NiPoint3{ a_point.x, a_point.y, a_point.z }, p.x, p.y, p.z, 1e-5f);
            return p;
        }

        struct alignas(16) CropConstants
        {
            float uvScale[4];  // xy = (side / texW, side / texH), z = colorMode (0 = SDR, 1 = scRGB FP16, 2 = HDR10 PQ), w = 0
            float uvClamp[4];  // xy = (0.5 / texW, 0.5 / texH), zw = ((side - 0.5) / texW, (side - 0.5) / texH)
        };

        // Everything the blit pass touches on the immediate context, saved before and restored after.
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
            ID3D11InputLayout*        layout = nullptr;
            D3D11_PRIMITIVE_TOPOLOGY  topology{};
            ID3D11VertexShader*       vs = nullptr;
            ID3D11PixelShader*        ps = nullptr;
            ID3D11GeometryShader*     gs = nullptr;
            ID3D11HullShader*         hs = nullptr;
            ID3D11DomainShader*       ds = nullptr;
            ID3D11Buffer*             vsCb = nullptr;
            ID3D11Buffer*             psCb = nullptr;
            ID3D11ShaderResourceView* psSrv = nullptr;
            ID3D11SamplerState*       psSampler = nullptr;

            void Save(ID3D11DeviceContext* c)
            {
                c->OMGetRenderTargets(1, &rtv, &dsv);
                c->OMGetBlendState(&blend, blendFactor, &sampleMask);
                c->OMGetDepthStencilState(&depth, &stencilRef);
                c->RSGetState(&raster);
                c->RSGetViewports(&viewportCount, viewports);
                c->IAGetInputLayout(&layout);
                c->IAGetPrimitiveTopology(&topology);
                c->VSGetShader(&vs, nullptr, nullptr);
                c->PSGetShader(&ps, nullptr, nullptr);
                c->GSGetShader(&gs, nullptr, nullptr);
                c->HSGetShader(&hs, nullptr, nullptr);
                c->DSGetShader(&ds, nullptr, nullptr);
                c->VSGetConstantBuffers(0, 1, &vsCb);
                c->PSGetConstantBuffers(0, 1, &psCb);
                c->PSGetShaderResources(0, 1, &psSrv);
                c->PSGetSamplers(0, 1, &psSampler);
            }

            void Restore(ID3D11DeviceContext* c)
            {
                c->OMSetRenderTargets(1, &rtv, dsv);
                c->OMSetBlendState(blend, blendFactor, sampleMask);
                c->OMSetDepthStencilState(depth, stencilRef);
                c->RSSetState(raster);
                c->RSSetViewports(viewportCount, viewports);
                c->IASetInputLayout(layout);
                c->IASetPrimitiveTopology(topology);
                c->VSSetShader(vs, nullptr, 0);
                c->PSSetShader(ps, nullptr, 0);
                c->GSSetShader(gs, nullptr, 0);
                c->HSSetShader(hs, nullptr, 0);
                c->DSSetShader(ds, nullptr, 0);
                c->VSSetConstantBuffers(0, 1, &vsCb);
                c->PSSetConstantBuffers(0, 1, &psCb);
                c->PSSetShaderResources(0, 1, &psSrv);
                c->PSSetSamplers(0, 1, &psSampler);
                IUnknown* held[] = { rtv, dsv, blend, depth, raster, layout, vs, ps, gs, hs, ds, vsCb, psCb, psSrv, psSampler };
                for (auto* h : held) {
                    if (h) {
                        h->Release();
                    }
                }
            }
        };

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

        enum class ColorMode
        {
            kSdr = 0,
            kScRgbLinear = 1,
            kHdr10Pq = 2
        };

        struct FormatPlan
        {
            DXGI_FORMAT texFormat = DXGI_FORMAT_UNKNOWN;
            DXGI_FORMAT srvFormat = DXGI_FORMAT_UNKNOWN;
            ColorMode   colorMode = ColorMode::kSdr;
        };

        bool IsHdr10Output(IDXGISwapChain* a_chain)
        {
            if (!a_chain) {
                return false;
            }
            Com<IDXGIOutput> output;
            if (FAILED(a_chain->GetContainingOutput(output.put())) || !output.get()) {
                return false;
            }
            Com<IDXGIOutput6> output6;
            if (FAILED(output->QueryInterface(__uuidof(IDXGIOutput6), reinterpret_cast<void**>(output6.put()))) || !output6.get()) {
                return false;
            }
            DXGI_OUTPUT_DESC1 desc{};
            if (FAILED(output6->GetDesc1(&desc))) {
                return false;
            }
            return desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
        }

        FormatPlan PlanFormat(DXGI_FORMAT a_backBufferFormat, IDXGISwapChain* a_chain)
        {
            switch (a_backBufferFormat) {
            case DXGI_FORMAT_R8G8B8A8_UNORM:
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
                return { DXGI_FORMAT_R8G8B8A8_TYPELESS, DXGI_FORMAT_R8G8B8A8_UNORM, ColorMode::kSdr };
            case DXGI_FORMAT_B8G8R8A8_UNORM:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
                return { DXGI_FORMAT_B8G8R8A8_TYPELESS, DXGI_FORMAT_B8G8R8A8_UNORM, ColorMode::kSdr };
            case DXGI_FORMAT_R10G10B10A2_UNORM:
                return { DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R10G10B10A2_UNORM,
                    IsHdr10Output(a_chain) ? ColorMode::kHdr10Pq : ColorMode::kSdr };
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
                return { DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, ColorMode::kScRgbLinear };
            default:
                return { a_backBufferFormat, a_backBufferFormat, ColorMode::kSdr };
            }
        }

        // Created lazily on the first Present capture and rebuilt if the swapchain backbuffer's device changes.
        struct Pipeline
        {
            bool                          ready = false;
            bool                          failed = false;
            Com<ID3D11Device>             device;
            Com<ID3D11DeviceContext>      context;
            Com<ID3D11Texture2D>          color, staging;
            Com<ID3D11RenderTargetView>   rtv;
            Com<ID3D11Texture2D>          cropTex;
            Com<ID3D11ShaderResourceView> cropSrv;
            UINT                          cropSize = 0;
            DXGI_FORMAT                   cropTexFormat = DXGI_FORMAT_UNKNOWN;
            Com<ID3D11VertexShader>       vs;
            Com<ID3D11PixelShader>        ps;
            Com<ID3D11Buffer>             constants;
            Com<ID3D11SamplerState>       sampler;
            Com<ID3D11BlendState>         opaque;
            Com<ID3D11DepthStencilState>  depthOff;
            Com<ID3D11RasterizerState>    noCull;

            void Reset()
            {
                ready = false;
                cropSrv.reset();
                cropTex.reset();
                cropSize = 0;
                cropTexFormat = DXGI_FORMAT_UNKNOWN;
                rtv.reset();
                color.reset();
                staging.reset();
                vs.reset();
                ps.reset();
                constants.reset();
                sampler.reset();
                opaque.reset();
                depthOff.reset();
                noCull.reset();
                context.reset();
                device.reset();
            }

            bool Make(ID3D11Device* d)
            {
                Reset();
                if (!d) {
                    return false;
                }
                d->GetImmediateContext(context.put());
                if (!context.get()) {
                    Reset();
                    return false;
                }
                D3D11_TEXTURE2D_DESC t{};
                t.Width = t.Height = kSize;
                t.MipLevels = t.ArraySize = 1;
                t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                t.SampleDesc.Count = 1;
                t.BindFlags = D3D11_BIND_RENDER_TARGET;
                if (FAILED(d->CreateTexture2D(&t, nullptr, color.put())) || FAILED(d->CreateRenderTargetView(color.get(), nullptr, rtv.put()))) {
                    Reset();
                    return false;
                }
                t.BindFlags = 0;
                t.Usage = D3D11_USAGE_STAGING;
                t.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (FAILED(d->CreateTexture2D(&t, nullptr, staging.put()))) {
                    Reset();
                    return false;
                }
                if (FAILED(d->CreateVertexShader(kPortraitVS, sizeof(kPortraitVS), nullptr, vs.put())) ||
                    FAILED(d->CreatePixelShader(kPortraitPS, sizeof(kPortraitPS), nullptr, ps.put()))) {
                    Reset();
                    return false;
                }
                D3D11_BUFFER_DESC b{};
                b.ByteWidth = sizeof(CropConstants);
                b.Usage = D3D11_USAGE_DEFAULT;
                b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                if (FAILED(d->CreateBuffer(&b, nullptr, constants.put()))) {
                    Reset();
                    return false;
                }
                D3D11_SAMPLER_DESC s{};
                s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
                s.MaxLOD = D3D11_FLOAT32_MAX;
                if (FAILED(d->CreateSamplerState(&s, sampler.put()))) {
                    Reset();
                    return false;
                }
                D3D11_BLEND_DESC bl{};
                bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                if (FAILED(d->CreateBlendState(&bl, opaque.put()))) {
                    Reset();
                    return false;
                }
                D3D11_DEPTH_STENCIL_DESC ds{};
                ds.DepthEnable = FALSE;
                ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                if (FAILED(d->CreateDepthStencilState(&ds, depthOff.put()))) {
                    Reset();
                    return false;
                }
                D3D11_RASTERIZER_DESC r{};
                r.FillMode = D3D11_FILL_SOLID;
                r.CullMode = D3D11_CULL_NONE;
                r.DepthClipEnable = TRUE;
                if (FAILED(d->CreateRasterizerState(&r, noCull.put()))) {
                    Reset();
                    return false;
                }
                d->AddRef();
                device.p = d;
                ready = true;
                return true;
            }

            bool EnsureCrop(ID3D11Device* d, const FormatPlan& a_plan, UINT a_side)
            {
                if (cropTex.get() && cropSrv.get() && cropTexFormat == a_plan.texFormat && cropSize >= a_side) {
                    return true;
                }
                cropSrv.reset();
                cropTex.reset();
                const UINT alloc = (std::max)(a_side, kSize);
                D3D11_TEXTURE2D_DESC t{};
                t.Width = t.Height = alloc;
                t.MipLevels = t.ArraySize = 1;
                t.Format = a_plan.texFormat;
                t.SampleDesc.Count = 1;
                t.Usage = D3D11_USAGE_DEFAULT;
                t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (FAILED(d->CreateTexture2D(&t, nullptr, cropTex.put()))) {
                    cropSize = 0;
                    cropTexFormat = DXGI_FORMAT_UNKNOWN;
                    return false;
                }
                D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
                srv.Format = a_plan.srvFormat;
                srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                srv.Texture2D.MipLevels = 1;
                if (FAILED(d->CreateShaderResourceView(cropTex.get(), &srv, cropSrv.put()))) {
                    cropTex.reset();
                    cropSize = 0;
                    cropTexFormat = DXGI_FORMAT_UNKNOWN;
                    return false;
                }
                cropSize = alloc;
                cropTexFormat = a_plan.texFormat;
                return true;
            }
        };

        // Intentionally leaked on process exit so COM Release() never runs under the Windows Loader Lock
        // during DLL_PROCESS_DETACH after D3D11 / ENB have begun tearing down.
        Pipeline& g_pipeline = *new Pipeline();

        struct Job
        {
            Projected center;
            Projected top;
            Projected bottom;
        };

        enum class Stage
        {
            kIdle,
            kQueued,
            kCopying,
            kCopied,
            kMapping,
            kDone,
            kFailed
        };

        std::mutex         g_gpuLock;  // non-blocking try_lock in OnPresent: prevents overlapping GPU context use
        std::mutex         g_lock;
        std::optional<Job> g_job;
        Stage              g_stage = Stage::kIdle;
        std::uint32_t      g_jobId = 0;
        Image              g_picture;

        std::atomic<bool>          g_broken = false;
        std::atomic<std::uint32_t> g_bbWidth = 0;
        std::atomic<std::uint32_t> g_bbHeight = 0;

        void Settle(std::uint32_t a_id, Stage a_stage, Image a_picture = {})
        {
            std::scoped_lock lock{ g_lock };
            if (a_id == g_jobId) {
                g_stage = a_stage;
                g_picture = std::move(a_picture);
            }
        }

        void Break(const char* a_why, HRESULT a_result)
        {
            if (!g_broken.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::error("[portraits] {} ({:08X}): no portraits this session", a_why, static_cast<std::uint32_t>(a_result));
            }
        }

        bool BlitCrop(ID3D11Device* a_device, ID3D11DeviceContext* a_context, IDXGISwapChain* a_chain, ID3D11Texture2D* a_backBuffer, const Job& a_job)
        {
            D3D11_TEXTURE2D_DESC bbDesc{};
            a_backBuffer->GetDesc(&bbDesc);
            g_bbWidth.store(bbDesc.Width, std::memory_order_relaxed);
            g_bbHeight.store(bbDesc.Height, std::memory_order_relaxed);
            if (bbDesc.SampleDesc.Count != 1) {
                SKSE::log::warn("[portraits] MSAA backbuffer ({}x) is not supported for camera crop", bbDesc.SampleDesc.Count);
                return false;
            }

            const auto rect = ComputeCrop(a_job.center, a_job.top, a_job.bottom, bbDesc.Width, bbDesc.Height);
            if (!rect) {
                return false;
            }
            const FormatPlan plan = PlanFormat(bbDesc.Format, a_chain);
            if (!g_pipeline.EnsureCrop(a_device, plan, rect->side)) {
                SKSE::log::warn("[portraits] could not create crop texture for format {}", static_cast<int>(bbDesc.Format));
                return false;
            }

            const D3D11_BOX srcBox{ rect->left, rect->top, 0, rect->left + rect->side, rect->top + rect->side, 1 };
            a_context->CopySubresourceRegion(g_pipeline.cropTex.get(), 0, 0, 0, 0, a_backBuffer, 0, &srcBox);

            const float invTex = 1.0f / static_cast<float>(g_pipeline.cropSize);
            const float scale = static_cast<float>(rect->side) * invTex;
            const float halfTexel = 0.5f * invTex;
            const float maxUv = (static_cast<float>(rect->side) - 0.5f) * invTex;
            CropConstants c{};
            c.uvScale[0] = scale;
            c.uvScale[1] = scale;
            c.uvScale[2] = static_cast<float>(plan.colorMode);
            c.uvScale[3] = 0.0f;
            c.uvClamp[0] = halfTexel;
            c.uvClamp[1] = halfTexel;
            c.uvClamp[2] = maxUv;
            c.uvClamp[3] = maxUv;

            SavedState saved;
            saved.Save(a_context);

            auto* rtv = g_pipeline.rtv.get();
            a_context->OMSetRenderTargets(1, &rtv, nullptr);
            const float blendFactor[4]{};
            a_context->OMSetBlendState(g_pipeline.opaque.get(), blendFactor, 0xFFFFFFFF);
            a_context->OMSetDepthStencilState(g_pipeline.depthOff.get(), 0);
            a_context->RSSetState(g_pipeline.noCull.get());
            const D3D11_VIEWPORT viewport{ 0, 0, static_cast<float>(kSize), static_cast<float>(kSize), 0, 1 };
            a_context->RSSetViewports(1, &viewport);
            a_context->IASetInputLayout(nullptr);
            a_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            a_context->VSSetShader(g_pipeline.vs.get(), nullptr, 0);
            a_context->PSSetShader(g_pipeline.ps.get(), nullptr, 0);
            a_context->GSSetShader(nullptr, nullptr, 0);
            a_context->HSSetShader(nullptr, nullptr, 0);
            a_context->DSSetShader(nullptr, nullptr, 0);
            auto* cb = g_pipeline.constants.get();
            a_context->UpdateSubresource(cb, 0, nullptr, &c, 0, 0);
            a_context->VSSetConstantBuffers(0, 1, &cb);
            a_context->PSSetConstantBuffers(0, 1, &cb);
            auto* srv = g_pipeline.cropSrv.get();
            a_context->PSSetShaderResources(0, 1, &srv);
            auto* sampler = g_pipeline.sampler.get();
            a_context->PSSetSamplers(0, 1, &sampler);
            a_context->Draw(3, 0);

            a_context->CopyResource(g_pipeline.staging.get(), g_pipeline.color.get());
            saved.Restore(a_context);

            SKSE::log::debug("[portraits] cropped {}x{} at ({}, {}) from {}x{} (fmt {}, mode {})", rect->side, rect->side, rect->left, rect->top,
                bbDesc.Width, bbDesc.Height, static_cast<int>(bbDesc.Format), static_cast<int>(plan.colorMode));
            return true;
        }

        // Runs inside Present (before Magelight UI composites HUD/dialogue onto the backbuffer).
        // Serialized with g_gpuLock + kCopying/kMapping stages so concurrent Present callers (e.g. LoadingScreenFrame
        // or Frame Gen proxy threads) never race on the D3D11 immediate context.
        void OnPresent(IDXGISwapChain* a_chain)
        {
            std::unique_lock gpuLock{ g_gpuLock, std::try_to_lock };
            if (!gpuLock.owns_lock()) {
                return;
            }

            std::optional<Job> job;
            std::uint32_t      id = 0;
            {
                std::scoped_lock lock{ g_lock };
                if (g_stage != Stage::kQueued && g_stage != Stage::kCopied) {
                    return;
                }
                if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                    g_job.reset();
                    ++g_jobId;
                    g_stage = Stage::kIdle;
                    g_picture = {};
                    return;
                }
                if (g_stage == Stage::kQueued && g_job) {
                    job = std::move(g_job);
                    g_job.reset();
                    g_stage = Stage::kCopying;
                } else if (g_stage == Stage::kCopied) {
                    g_stage = Stage::kMapping;
                } else {
                    return;
                }
                id = g_jobId;
            }

            if (g_broken.load(std::memory_order_acquire)) {
                Settle(id, Stage::kFailed);
                return;
            }

            if (job) {
                Com<ID3D11Texture2D> backBuffer;
                const HRESULT        got = a_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.put()));
                if (FAILED(got) || !backBuffer.get()) {
                    Break("swap chain backbuffer is not a D3D11 texture", got);
                    Settle(id, Stage::kFailed);
                    return;
                }
                Com<ID3D11Device> bbDevice;
                backBuffer->GetDevice(bbDevice.put());
                if (!bbDevice.get()) {
                    Break("swap chain backbuffer has no D3D11 device", E_FAIL);
                    Settle(id, Stage::kFailed);
                    return;
                }
                const HRESULT removed = bbDevice->GetDeviceRemovedReason();
                if (FAILED(removed)) {
                    Break("the graphics device is lost", removed);
                    Settle(id, Stage::kFailed);
                    return;
                }
                if (!g_pipeline.ready || g_pipeline.device.get() != bbDevice.get()) {
                    if (!g_pipeline.Make(bbDevice.get())) {
                        g_pipeline.failed = true;
                        Break("the crop pass could not be made", E_FAIL);
                        Settle(id, Stage::kFailed);
                        return;
                    }
                }
                const auto start = std::chrono::steady_clock::now();
                const bool copied = BlitCrop(g_pipeline.device.get(), g_pipeline.context.get(), a_chain, backBuffer.get(), *job);
                if (copied) {
                    SKSE::log::info("[portraits] camera crop queued in Present ({:.2f} ms)", Ms(start));
                }
                Settle(id, copied ? Stage::kCopied : Stage::kFailed);
                return;
            }

            if (!g_pipeline.ready || !g_pipeline.device.get() || !g_pipeline.context.get() || !g_pipeline.staging.get()) {
                Settle(id, Stage::kFailed);
                return;
            }
            const HRESULT removed = g_pipeline.device->GetDeviceRemovedReason();
            if (FAILED(removed)) {
                Break("the graphics device is lost", removed);
                Settle(id, Stage::kFailed);
                return;
            }

            D3D11_MAPPED_SUBRESOURCE mapped{};
            const HRESULT            result = g_pipeline.context->Map(g_pipeline.staging.get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
            if (result == DXGI_ERROR_WAS_STILL_DRAWING) {
                Settle(id, Stage::kCopied);
                return;
            }
            if (FAILED(result)) {
                SKSE::log::warn("[portraits] the cropped picture could not be read back ({:08X})", static_cast<std::uint32_t>(result));
                Settle(id, Stage::kFailed);
                return;
            }
            Image picture;
            picture.width = picture.height = kSize;
            picture.rgba.resize(std::size_t{ kSize } * kSize * 4);
            for (UINT y = 0; y < kSize; ++y) {
                std::memcpy(picture.rgba.data() + std::size_t{ y } * kSize * 4,
                    static_cast<const std::uint8_t*>(mapped.pData) + std::size_t{ y } * mapped.RowPitch, std::size_t{ kSize } * 4);
            }
            g_pipeline.context->Unmap(g_pipeline.staging.get(), 0);
            Settle(id, Stage::kDone, std::move(picture));
        }

        using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);

        std::atomic<PresentFn>       g_present = nullptr;
        std::atomic<IDXGISwapChain*> g_swapChain = nullptr;

        HRESULT STDMETHODCALLTYPE PresentThunk(IDXGISwapChain* a_this, UINT a_syncInterval, UINT a_flags)
        {
            if (a_this == g_swapChain.load(std::memory_order_acquire) && (a_flags & DXGI_PRESENT_TEST) == 0) {
                OnPresent(a_this);
            }
            const auto next = g_present.load(std::memory_order_acquire);
            return next ? next(a_this, a_syncInterval, a_flags) : S_OK;
        }

        // Hooks IDXGISwapChain::Present lazily once in-game, so Lodestar sits ahead of Magelight UI's Present hook
        // and reads the post-processed 3D scene before Magelight draws HUD/dialogue overlays on top.
        bool HookPresent()
        {
            static std::once_flag once;
            static bool           hooked = false;
            std::call_once(once, [] {
                auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
                auto* chain = renderer ? reinterpret_cast<IDXGISwapChain*>(renderer->renderWindows[0].swapChain) : nullptr;
                if (!chain) {
                    SKSE::log::error("[portraits] the game has no swap chain: no portraits this session");
                    return;
                }
                constexpr std::size_t kPresent = 8;  // IDXGISwapChain::Present
                auto**                slot = *reinterpret_cast<void***>(chain) + kPresent;
                g_present.store(reinterpret_cast<PresentFn>(*slot), std::memory_order_release);
                g_swapChain.store(chain, std::memory_order_release);
                DWORD old = 0;
                if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) {
                    SKSE::log::error("[portraits] the swap chain could not be hooked ({}): no portraits this session", GetLastError());
                    return;
                }
                void* prev = InterlockedExchangePointer(slot, reinterpret_cast<void*>(&PresentThunk));
                if (prev) {
                    g_present.store(reinterpret_cast<PresentFn>(prev), std::memory_order_release);
                }
                VirtualProtect(slot, sizeof(void*), old, &old);
                hooked = true;
                SKSE::log::info("[portraits] camera-crop portraits hooked on Present (swap chain {})", static_cast<const void*>(chain));
            });
            return hooked;
        }

        bool ScreenSize(std::uint32_t& a_width, std::uint32_t& a_height)
        {
            const auto w = g_bbWidth.load(std::memory_order_relaxed);
            const auto h = g_bbHeight.load(std::memory_order_relaxed);
            if (w > 0 && h > 0) {
                a_width = w;
                a_height = h;
                return true;
            }
            auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
            if (!renderer) {
                return false;
            }
            const auto rw = renderer->renderWindows[0].windowWidth;
            const auto rh = renderer->renderWindows[0].windowHeight;
            if (rw <= 0 || rh <= 0) {
                return false;
            }
            a_width = static_cast<std::uint32_t>(rw);
            a_height = static_cast<std::uint32_t>(rh);
            return true;
        }
    }

    bool ScreenReady()
    {
        auto* ui = RE::UI::GetSingleton();
        if (!ui || ui->GameIsPaused()) {
            return false;
        }
        // DialogueMenu is intentionally allowed: it does not pause the game, followers stand close facing the player,
        // and Lodestar's dialogue UI is drawn by Magelight after PresentThunk grabs the backbuffer.
        static constexpr std::string_view kBlockingMenus[] = {
            RE::LoadingMenu::MENU_NAME,
            RE::FaderMenu::MENU_NAME,
            RE::MainMenu::MENU_NAME,
            RE::MapMenu::MENU_NAME,
            RE::InventoryMenu::MENU_NAME,
            RE::MagicMenu::MENU_NAME,
            RE::ContainerMenu::MENU_NAME,
            RE::BarterMenu::MENU_NAME,
            RE::BookMenu::MENU_NAME,
            RE::Console::MENU_NAME,
            RE::JournalMenu::MENU_NAME,
            RE::LockpickingMenu::MENU_NAME,
            RE::SleepWaitMenu::MENU_NAME,
            RE::TweenMenu::MENU_NAME,
            RE::StatsMenu::MENU_NAME,
            RE::GiftMenu::MENU_NAME,
            RE::CraftingMenu::MENU_NAME,
            RE::TrainingMenu::MENU_NAME,
            RE::LevelUpMenu::MENU_NAME,
            RE::FavoritesMenu::MENU_NAME,
            RE::MistMenu::MENU_NAME,
            RE::RaceSexMenu::MENU_NAME,
        };
        for (const auto name : kBlockingMenus) {
            if (ui->IsMenuOpen(name)) {
                return false;
            }
        }
        return RE::Main::WorldRootCamera() != nullptr;
    }

    bool Evaluate(RE::Actor& a_actor, Candidate& a_out, std::string* a_why)
    {
        auto fail = [&](std::string a_reason) {
            if (a_why) {
                *a_why = std::move(a_reason);
            }
            return false;
        };
        auto* root = a_actor.Get3D(false);
        auto* camera = RE::Main::WorldRootCamera();
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!root || root->GetAppCulled() || !camera || !player) {
            return fail(!root ? "no 3D" : root->GetAppCulled() ? "3D culled (first person?)" : "no camera");
        }
        if (a_actor.IsPlayerRef()) {
            auto* pc = RE::PlayerCamera::GetSingleton();
            if (!pc || pc->IsInFirstPerson()) {
                return fail("first-person camera (switch to third person facing camera)");
            }
        }
        std::uint32_t screenW = 0;
        std::uint32_t screenH = 0;
        if (!ScreenSize(screenW, screenH)) {
            return fail("screen size unavailable");
        }

        const RE::NiPoint3 bodyFwd = root->world.rotate * RE::NiPoint3{ 0.0f, 1.0f, 0.0f };
        Vec3               headCenter{};
        Vec3               faceForward = ToVec3(bodyFwd);
        float              halfHeight = kHalfHeight;

        auto* head = root->GetObjectByName("NPC Head [Head]");
        auto* eye = root->GetObjectByName("NPCEyeBone");
        if (head) {
            const std::optional<Vec3> eyePos = eye ? std::optional<Vec3>{ ToVec3(eye->world.translate) } : std::nullopt;
            const HeadFrame           framed = FrameHead(ToVec3(head->world.translate), eyePos, head->world.scale);
            headCenter = framed.center;
            halfHeight = framed.halfHeight;
            const RE::NiPoint3 headFwd = head->world.rotate * RE::NiPoint3{ 0.0f, 1.0f, 0.0f };
            const float        headXY = std::hypot(headFwd.x, headFwd.y);
            if (eye) {
                const float ex = eye->world.translate.x - head->world.translate.x;
                const float ey = eye->world.translate.y - head->world.translate.y;
                const float eyeXY = std::hypot(ex, ey);
                if (eyeXY > 1.0f) {
                    // Standard humanoid skeletons have NPC Head [Head] +Y pointing straight out the face, giving
                    // true 3D yaw + pitch (unlike eye-head, which tilts ~25 deg upward). Fall back to horizontal
                    // eye-head if a custom skeleton uses a different bone axis.
                    const float align = headXY > 1e-4f ? (headFwd.x * ex + headFwd.y * ey) / (headXY * eyeXY) : 0.0f;
                    faceForward = align > 0.7f ? ToVec3(headFwd) : Vec3{ ex, ey, 0.0f };
                } else if (headXY > 1e-4f) {
                    faceForward = ToVec3(headFwd);
                }
            } else if (headXY > 1e-4f) {
                faceForward = ToVec3(headFwd);
            }
        } else if (eye) {
            const float eyeScale = std::clamp(eye->world.scale, kMinHeadScale, kMaxHeadScale);
            headCenter = ToVec3(eye->world.translate);
            headCenter.z -= kEyeDrop * eyeScale;
            halfHeight = kHalfHeight * eyeScale;
        } else if (auto* creatureHead = FindHead(root)) {
            headCenter = ToVec3(creatureHead->world.translate);
            const float radius = creatureHead->worldBound.radius;
            halfHeight = radius > 1.0f ? std::clamp(radius * 1.15f, 10.0f, 30.0f) : kCreatureHalfHeight;
        } else {
            headCenter = ToVec3(a_actor.GetLookingAtLocation());
        }

        const float     minFacing = a_actor.IsPlayerRef() ? kPlayerMinFacingDot : kMinFacingDot;
        const PoseCheck pose = CheckPose(ToVec3(camera->world.translate), headCenter, faceForward, minFacing);
        a_out.inFrontArc = std::isfinite(pose.facingDot) && pose.facingDot >= kPlayerFrontDot;
        if (!pose.ok) {
            return fail(std::format("{} (dist {:.0f}, facing {:.2f}, pitch {:.2f}, camZ {:.2f}, faceZ {:.2f})",
                pose.reject ? pose.reject : "pose rejected", pose.distance, pose.facingDot, pose.pitchSin, pose.toCam.z, pose.faceForward.z));
        }

        const Vec3 topPt{
            headCenter.x + pose.cameraUp.x * halfHeight,
            headCenter.y + pose.cameraUp.y * halfHeight,
            headCenter.z + pose.cameraUp.z * halfHeight,
        };
        const Vec3 botPt{
            headCenter.x - pose.cameraUp.x * halfHeight,
            headCenter.y - pose.cameraUp.y * halfHeight,
            headCenter.z - pose.cameraUp.z * halfHeight,
        };

        const Projected pCenter = Project(*camera, headCenter);
        const Projected pTop = Project(*camera, topPt);
        const Projected pBot = Project(*camera, botPt);
        const auto      rect = ComputeCrop(pCenter, pTop, pBot, screenW, screenH);
        if (!rect) {
            return fail(std::format("crop off-screen/clipped/too small (center {:.2f},{:.2f}, front {}, dist {:.0f})",
                pCenter.x, 1.0f - pCenter.y, pCenter.front, pose.distance));
        }

        if (!a_actor.IsPlayerRef()) {
            bool unused = false;
            if (!player->HasLineOfSight(&a_actor, unused)) {
                return fail("no line of sight");
            }
        }

        a_out = Candidate{ pCenter, pTop, pBot, *rect, pose.distance, pose.facingDot, pose.pitchSin, pose.toCam, pose.faceForward, true };
        return true;
    }

    Began Begin(const Candidate& a_candidate)
    {
        if (g_broken.load(std::memory_order_acquire) || !HookPresent()) {
            return Began::kBroken;
        }
        std::scoped_lock lock{ g_lock };
        g_job = Job{ a_candidate.center, a_candidate.top, a_candidate.bottom };
        ++g_jobId;
        g_stage = Stage::kQueued;
        g_picture = {};
        return Began::kDrawn;
    }

    Ready Finish(Image& a_out)
    {
        std::scoped_lock lock{ g_lock };
        switch (g_stage) {
        case Stage::kQueued:
        case Stage::kCopying:
        case Stage::kCopied:
        case Stage::kMapping:
            return Ready::kNotYet;
        case Stage::kIdle:
            return Ready::kNo;
        case Stage::kFailed:
            g_stage = Stage::kIdle;
            return Ready::kNo;
        case Stage::kDone:
            a_out = std::move(g_picture);
            g_picture = {};
            g_stage = Stage::kIdle;
            return Ready::kDone;
        }
        return Ready::kNo;
    }

    void Drop()
    {
        std::scoped_lock lock{ g_lock };
        g_job.reset();
        ++g_jobId;
        g_stage = Stage::kIdle;
        g_picture = {};
    }

    void ForgetShapes()
    {
    }
}
