// Theme-matched boot and main-menu snow & atmosphere shaders (Skyrim, Regal, Obsidian, Frost, OStim).
// Matches web/packages/mainmenu/src/Atmosphere.svelte across all five themes and renders natively in D3D11
// from frame 0 of Skyrim's boot screen straight through the Main Menu (depth 8, over wallpaper and under
// LoadWaitSpinner / MainMenu / MagelightOverlay).
// Compiled by fxc at build time (CMakeLists.txt): a mistake here fails the build.

static const uint kParticleCount = 136;
static const float kPi = 3.14159265;
static const float kTwoPi = 6.28318531;

cbuffer AtmoFrame : register(b0)
{
    float4 timeRes;  // x = elapsed seconds, y = width px, z = height px, w = overall opacity (0..1)
    float4 mode;     // x = themeId (0=skyrim, 1=regal, 2=obsidian, 3=frost, 4=ostim), y = linearOut (0/1), zw = unused
    float4 wallUv;   // xy = cover UV scale, zw = cover UV offset
};

Texture2D<float4> gWallpaperTex : register(t0);
SamplerState      gWallpaperSamp : register(s0);

cbuffer AtmoParticles : register(b1)
{
    float4 pGeom[kParticleCount];  // x = baseXNorm (-0.10..1.14), y = sizePx1080, z = baseAlpha, w = plane (0=far, 1=mid, 2=near)
    float4 pAnim[kParticleCount];  // x = durSec, y = delaySec (negative), z = flags (1=accent, 2=glint), w = unused
};

float3 SRGBToLinear(float3 c)
{
    c = saturate(c);
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, 1e-6), 2.4);
    return lerp(lo, hi, step(0.04045, c));
}

float4 EncodePremul(float3 srgb, float alpha)
{
    alpha = saturate(alpha);
    float3 rgb = (mode.y > 0.5) ? SRGBToLinear(srgb) : saturate(srgb);
    return float4(rgb * alpha, alpha);
}

// Porter-Duff premultiplied "over": src over dst (both premultiplied in sRGB working space).
float4 OverPremul(float4 dst, float3 srcRgb, float srcA)
{
    srcA = saturate(srcA);
    float3 srcP = srcRgb * srcA;
    return float4(srcP + dst.rgb * (1.0 - srcA), srcA + dst.a * (1.0 - srcA));
}

// Soft radial gradient matching CSS `radial-gradient(rx% ry% at cx% cy%, color 0%, transparent stop%)`
// inside a layer box whose normalized UV is `uv` in [0, 1]^2.
float RadialLobe(float2 uv, float2 center, float2 radii, float stopFrac)
{
    float2 d = (uv - center) / max(radii * stopFrac, 1e-4);
    float r = saturate(length(d));
    // Smooth CSS-like linear-in-radius falloff with soft outer tail.
    float t = 1.0 - r;
    return t * t * (3.0 - 2.0 * t);
}

// Smooth ease-in-out triangle wave in [0, 1] matching CSS `animation: ... ease-in-out infinite` (0% -> 50% -> 100%).
float BreatheWave(float t, float period)
{
    float ph = frac(t / period);
    return 0.5 - 0.5 * cos(ph * kTwoPi);
}

// ============================================================================
// Pass 1: Upper sky shimmer + 3 rolling horizon mist banks (fullscreen tri)
// ============================================================================

struct BackdropVSOut
{
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

BackdropVSOut VSBackdrop(uint id : SV_VertexID)
{
    BackdropVSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    o.uv = uv;
    return o;
}

// Pass 0: Aspect-preserving (object-fit: cover) main menu wallpaper drawn under sky glow, mist, and snow.
float4 PSWallpaper(BackdropVSOut i) : SV_Target
{
    float2 sampleUv = i.uv * wallUv.xy + wallUv.zw;
    float3 srgb = saturate(gWallpaperTex.Sample(gWallpaperSamp, sampleUv).rgb);
    float3 rgb = (mode.y > 0.5) ? SRGBToLinear(srgb) : srgb;
    return float4(rgb, 1.0);
}

float4 PSBackdrop(BackdropVSOut i) : SV_Target
{
    const float t = timeRes.x;
    const float overallAlpha = saturate(timeRes.w);
    if (overallAlpha <= 0.001) {
        discard;
    }

    const int theme = (int)(mode.x + 0.5);
    const float2 uv = i.uv;

    // Theme palettes (exact RGB/alpha matches to Atmosphere.svelte).
    float4 sky1, sky2;
    float2 sky1C, sky1R, sky2C, sky2R;
    float  sky1Stop, sky2Stop;
    float4 mistA, mistB, mistC, mistBase;

    if (theme == 1) {
        // Regal: gilded champagne-gold & silver starlit sheen, velvet cathedral mist.
        sky1 = float4(240, 194, 106, 0.24) / float4(255, 255, 255, 1);
        sky1C = float2(0.50, 0.00); sky1R = float2(0.64, 0.42); sky1Stop = 0.74;
        sky2 = float4(214, 220, 232, 0.14) / float4(255, 255, 255, 1);
        sky2C = float2(0.18, 0.06); sky2R = float2(0.46, 0.34); sky2Stop = 0.70;
        mistA = float4(232, 196, 130, 0.22) / float4(255, 255, 255, 1);
        mistB = float4(206, 214, 226, 0.16) / float4(255, 255, 255, 1);
        mistC = float4(248, 224, 174, 0.16) / float4(255, 255, 255, 1);
        mistBase = float4(6, 5, 4, 0.56) / float4(255, 255, 255, 1);
    } else if (theme == 2) {
        // Obsidian: stark architectural monochrome — dark crown + charcoal smoke.
        sky1 = float4(0, 0, 0, 0.54) / float4(255, 255, 255, 1);
        sky1C = float2(0.50, 0.00); sky1R = float2(0.68, 0.42); sky1Stop = 0.78;
        sky2 = float4(255, 255, 255, 0.12) / float4(255, 255, 255, 1);
        sky2C = float2(0.84, 0.00); sky2R = float2(0.48, 0.32); sky2Stop = 0.72;
        mistA = float4(10, 11, 14, 0.54) / float4(255, 255, 255, 1);
        mistB = float4(242, 244, 248, 0.18) / float4(255, 255, 255, 1);
        mistC = float4(16, 18, 22, 0.44) / float4(255, 255, 255, 1);
        mistBase = float4(0, 0, 0, 0.62) / float4(255, 255, 255, 1);
    } else if (theme == 3) {
        // Frost: luminous glacial blizzard — icy sky glow & crystalline horizon veil.
        sky1 = float4(154, 214, 255, 0.36) / float4(255, 255, 255, 1);
        sky1C = float2(0.18, 0.00); sky1R = float2(0.68, 0.46); sky1Stop = 0.74;
        sky2 = float4(214, 242, 255, 0.26) / float4(255, 255, 255, 1);
        sky2C = float2(0.84, 0.00); sky2R = float2(0.56, 0.40); sky2Stop = 0.70;
        mistA = float4(164, 218, 255, 0.38) / float4(255, 255, 255, 1);
        mistB = float4(236, 248, 255, 0.30) / float4(255, 255, 255, 1);
        mistC = float4(120, 194, 252, 0.32) / float4(255, 255, 255, 1);
        mistBase = float4(10, 20, 36, 0.34) / float4(255, 255, 255, 1);
    } else if (theme == 4) {
        // OStim: nocturnal rose-quartz & twilight-blue glow, velvet dusk mist.
        sky1 = float4(255, 182, 193, 0.24) / float4(255, 255, 255, 1);
        sky1C = float2(0.78, 0.00); sky1R = float2(0.64, 0.44); sky1Stop = 0.74;
        sky2 = float4(119, 158, 203, 0.28) / float4(255, 255, 255, 1);
        sky2C = float2(0.18, 0.04); sky2R = float2(0.56, 0.40); sky2Stop = 0.72;
        mistA = float4(255, 182, 193, 0.22) / float4(255, 255, 255, 1);
        mistB = float4(119, 158, 203, 0.26) / float4(255, 255, 255, 1);
        mistC = float4(255, 206, 216, 0.16) / float4(255, 255, 255, 1);
        mistBase = float4(9, 8, 13, 0.56) / float4(255, 255, 255, 1);
    } else {
        // Skyrim (default): emerald-teal borealis glow above, cool rolling mountain mist below.
        sky1 = float4(63, 214, 176, 0.28) / float4(255, 255, 255, 1);
        sky1C = float2(0.26, 0.00); sky1R = float2(0.60, 0.42); sky1Stop = 0.74;
        sky2 = float4(122, 198, 242, 0.22) / float4(255, 255, 255, 1);
        sky2C = float2(0.74, 0.04); sky2R = float2(0.52, 0.38); sky2Stop = 0.72;
        mistA = float4(186, 222, 244, 0.34) / float4(255, 255, 255, 1);
        mistB = float4(74, 214, 184, 0.18) / float4(255, 255, 255, 1);
        mistC = float4(220, 238, 250, 0.28) / float4(255, 255, 255, 1);
        mistBase = float4(8, 14, 22, 0.42) / float4(255, 255, 255, 1);
    }

    float4 acc = float4(0, 0, 0, 0);

    // 1. Upper sky shimmer (height 46%, top 0, breathe 22s, -2%..+2% X, opacity 0.72..1.0).
    {
        float w = BreatheWave(t, 22.0);
        float shiftX = lerp(-0.02, 0.02, w);
        float skyOp = lerp(0.72, 1.0, w);
        float2 sUv = float2(uv.x - shiftX, uv.y / 0.46);
        if (sUv.y >= 0.0 && sUv.y <= 1.0) {
            float4 sLayer = float4(0, 0, 0, 0);
            // CSS paints rightmost background first, leftmost on top: sky2 then sky1.
            sLayer = OverPremul(sLayer, sky2.rgb, sky2.a * RadialLobe(sUv, sky2C, sky2R, sky2Stop));
            sLayer = OverPremul(sLayer, sky1.rgb, sky1.a * RadialLobe(sUv, sky1C, sky1R, sky1Stop));
            sLayer *= skyOp;
            acc = float4(sLayer.rgb + acc.rgb * (1.0 - sLayer.a), sLayer.a + acc.a * (1.0 - sLayer.a));
        }
    }

    // Helper mapping screen UV to a mist bank box: left -22%, right -22% (width 1.44), bottom -12% (bottomY 1.12).
    // 2. mist-back (height 54%, top 0.58..1.12, period 36s, X -4%..+5%, Y 0%..-2%, opacity 0.76..1.0).
    {
        float w = BreatheWave(t, 36.0);
        float sx = lerp(-0.04, 0.05, w);
        float sy = lerp(0.0, -0.02, w);
        float op = lerp(0.76, 1.0, w);
        float2 mUv = float2((uv.x + 0.22) / 1.44 - sx, (uv.y - 0.58) / 0.54 - sy);
        if (mUv.y >= 0.0 && mUv.y <= 1.0) {
            float4 layer = float4(0, 0, 0, 0);
            // CSS background list: base linear-gradient on top, mist-a mid, mist-b back -> paint b, a, base.
            layer = OverPremul(layer, mistB.rgb, mistB.a * RadialLobe(mUv, float2(0.76, 0.90), float2(0.44, 0.58), 0.74));
            layer = OverPremul(layer, mistA.rgb, mistA.a * RadialLobe(mUv, float2(0.22, 0.86), float2(0.46, 0.62), 0.72));
            float baseGrad = saturate(1.0 - (1.0 - mUv.y) / 0.68);
            layer = OverPremul(layer, mistBase.rgb, mistBase.a * baseGrad);
            layer *= op;
            acc = float4(layer.rgb + acc.rgb * (1.0 - layer.a), layer.a + acc.a * (1.0 - layer.a));
        }
    }

    // 3. mist-mid (height 44%, top 0.68..1.12, period 26s, X +5%..-5%, Y 0%..-2.5%, opacity 0.94..0.66).
    {
        float w = BreatheWave(t, 26.0);
        float sx = lerp(0.05, -0.05, w);
        float sy = lerp(0.0, -0.025, w);
        float op = lerp(0.94, 0.66, w);
        float2 mUv = float2((uv.x + 0.22) / 1.44 - sx, (uv.y - 0.68) / 0.44 - sy);
        if (mUv.y >= 0.0 && mUv.y <= 1.0) {
            float4 layer = float4(0, 0, 0, 0);
            layer = OverPremul(layer, mistA.rgb, mistA.a * RadialLobe(mUv, float2(0.86, 0.84), float2(0.36, 0.52), 0.72));
            layer = OverPremul(layer, mistC.rgb, mistC.a * RadialLobe(mUv, float2(0.48, 0.94), float2(0.40, 0.60), 0.70));
            layer *= op;
            acc = float4(layer.rgb + acc.rgb * (1.0 - layer.a), layer.a + acc.a * (1.0 - layer.a));
        }
    }

    // 4. mist-front (height 32%, top 0.80..1.12, period 19s, X -3%..+4%, Y +1%..-1.5%, opacity 0.64..0.96).
    {
        float w = BreatheWave(t, 19.0);
        float sx = lerp(-0.03, 0.04, w);
        float sy = lerp(0.01, -0.015, w);
        float op = lerp(0.64, 0.96, w);
        float2 mUv = float2((uv.x + 0.22) / 1.44 - sx, (uv.y - 0.80) / 0.32 - sy);
        if (mUv.y >= 0.0 && mUv.y <= 1.0) {
            float4 layer = float4(0, 0, 0, 0);
            layer = OverPremul(layer, mistA.rgb, mistA.a * RadialLobe(mUv, float2(0.64, 0.96), float2(0.38, 0.60), 0.70));
            layer = OverPremul(layer, mistC.rgb, mistC.a * RadialLobe(mUv, float2(0.16, 0.98), float2(0.34, 0.64), 0.72));
            layer *= op;
            acc = float4(layer.rgb + acc.rgb * (1.0 - layer.a), layer.a + acc.a * (1.0 - layer.a));
        }
    }

    float finalA = saturate(acc.a) * overallAlpha;
    if (finalA <= 0.0005) {
        discard;
    }
    float3 unpremul = acc.rgb / max(acc.a, 1e-4);
    return EncodePremul(unpremul, finalA);
}

// ============================================================================
// Pass 2: 136 instanced snow/dust/ash/bokeh quads (3 parallax planes)
// ============================================================================

struct FlakeVSOut
{
    float4 pos      : SV_Position;
    float2 local    : TEXCOORD0;  // [-1, 1] x [-1, 1]
    float4 meta     : TEXCOORD1;  // x = opacity, y = plane (0/1/2), z = flags (bit0 accent, bit1 glint), w = unused
};

static const float2 kQuadCorners[6] = {
    float2(-1.0, -1.0),
    float2( 1.0, -1.0),
    float2(-1.0,  1.0),
    float2( 1.0, -1.0),
    float2( 1.0,  1.0),
    float2(-1.0,  1.0)
};

// Piecewise-linear trajectory helper for 3-keyframe and 4-keyframe CSS animations.
float2 Eval3(float p, float2 p0, float2 p1, float2 p2)
{
    return (p < 0.5) ? lerp(p0, p1, p * 2.0) : lerp(p1, p2, (p - 0.5) * 2.0);
}

float2 Eval4(float p, float t1, float t2, float2 p0, float2 p1, float2 p2, float2 p3)
{
    if (p < t1) return lerp(p0, p1, p / t1);
    if (p < t2) return lerp(p1, p2, (p - t1) / (t2 - t1));
    return lerp(p2, p3, (p - t2) / (1.0 - t2));
}

FlakeVSOut VSFlake(uint vid : SV_VertexID, uint iid : SV_InstanceID)
{
    FlakeVSOut o;
    const float t = timeRes.x;
    const float wPx = max(timeRes.y, 1.0);
    const float hPx = max(timeRes.z, 1.0);
    const float resScale = hPx / 1080.0;
    const int theme = (int)(mode.x + 0.5);

    const float4 g = pGeom[iid];
    const float4 a = pAnim[iid];

    const float baseX = g.x * wPx;
    const float diameter = g.y * resScale;
    const float baseAlpha = g.z;
    const int plane = (int)(g.w + 0.5);  // 0 = far, 1 = mid, 2 = near
    const float dur = max(a.x, 0.1);
    const float delay = a.y;  // negative offset
    const float progress = frac((t - delay) / dur);

    // Compute motion offset (dx in scaled px, dy in vh fraction) + Frost streak stretch/rotation.
    float2 offsetPx;
    float scaleX = 1.0;
    float rotRad = 0.0;

    if (theme == 1 || theme == 4) {
        // Regal & OStim: gentle sinusoidal-feel drift.
        if (plane < 2) {
            float2 d = Eval4(progress, 0.35, 0.70,
                float2(0.0, -0.04), float2(-20.0, 0.34), float2(16.0, 0.70), float2(-10.0, 1.08));
            offsetPx = float2(d.x * resScale, d.y * hPx);
        } else {
            float2 d = Eval3(progress, float2(0.0, -0.06), float2(-28.0, 0.52), float2(14.0, 1.10));
            offsetPx = float2(d.x * resScale, d.y * hPx);
        }
    } else if (theme == 3 && plane >= 1) {
        // Frost mid & near: brisk wind-swept alpine flurry.
        if (plane == 1) {
            float2 d = Eval3(progress, float2(0.0, -0.05), float2(-135.0, 0.54), float2(-270.0, 1.10));
            offsetPx = float2(d.x * resScale, d.y * hPx);
            scaleX = 1.25;
            rotRad = -18.0 * (kPi / 180.0);
        } else {
            float2 d = Eval3(progress, float2(0.0, -0.06), float2(-200.0, 0.54), float2(-400.0, 1.12));
            offsetPx = float2(d.x * resScale, d.y * hPx);
            scaleX = 1.35;
            rotRad = -20.0 * (kPi / 180.0);
        }
    } else {
        // Skyrim, Obsidian, and Frost far plane.
        if (plane == 0) {
            float2 d = Eval3(progress, float2(0.0, -0.04), float2(-52.0, 0.52), float2(-118.0, 1.08));
            offsetPx = float2(d.x * resScale, d.y * hPx);
        } else if (plane == 1) {
            float2 d = Eval4(progress, 0.33, 0.66,
                float2(0.0, -0.05), float2(-66.0, 0.34), float2(-112.0, 0.71), float2(-178.0, 1.10));
            offsetPx = float2(d.x * resScale, d.y * hPx);
        } else {
            float2 d = Eval3(progress, float2(0.0, -0.06), float2(-140.0, 0.54), float2(-280.0, 1.12));
            offsetPx = float2(d.x * resScale, d.y * hPx);
        }
    }

    const float2 centerPx = float2(baseX + offsetPx.x, -26.0 * resScale + offsetPx.y);
    const float2 corner = kQuadCorners[vid];
    const float radius = max(diameter * 0.5, 1.0);

    float2 localPx = float2(corner.x * radius * scaleX, corner.y * radius);
    if (rotRad != 0.0) {
        float c = cos(rotRad);
        float s = sin(rotRad);
        localPx = float2(localPx.x * c - localPx.y * s, localPx.x * s + localPx.y * c);
    }

    const float2 pixelPos = centerPx + localPx;
    const float2 ndc = float2((pixelPos.x / wPx) * 2.0 - 1.0, 1.0 - (pixelPos.y / hPx) * 2.0);

    o.pos = float4(ndc, 0.0, 1.0);
    o.local = corner;
    o.meta = float4(baseAlpha, g.w, a.z, 0.0);
    return o;
}

float4 PSFlake(FlakeVSOut i) : SV_Target
{
    const float overallAlpha = saturate(timeRes.w);
    if (overallAlpha <= 0.001) {
        discard;
    }

    const float r = length(i.local);
    if (r >= 1.0) {
        discard;
    }

    const int theme = (int)(mode.x + 0.5);
    const int plane = (int)(i.meta.y + 0.5);
    const uint flags = (uint)(i.meta.z + 0.5);
    const bool isAccent = (flags & 1u) != 0u;
    const bool isGlint = (flags & 2u) != 0u;
    const bool isBokeh = (plane == 2);

    // Per-theme flake palette (exact RGB matches to Atmosphere.svelte).
    float3 coreCol, haloCol, accentCol;
    float planeAlpha;
    if (theme == 1) {
        coreCol = float3(255, 244, 210) / 255.0;
        haloCol = float3(242, 192, 98) / 255.0;
        accentCol = float3(255, 212, 118) / 255.0;
        planeAlpha = 0.98;
    } else if (theme == 2) {
        coreCol = float3(255, 255, 255) / 255.0;
        haloCol = float3(214, 216, 222) / 255.0;
        accentCol = float3(22, 24, 28) / 255.0;
        planeAlpha = 0.96;
    } else if (theme == 3) {
        coreCol = float3(255, 255, 255) / 255.0;
        haloCol = float3(132, 206, 255) / 255.0;
        accentCol = float3(170, 228, 255) / 255.0;
        planeAlpha = 1.0;
    } else if (theme == 4) {
        coreCol = float3(255, 244, 248) / 255.0;
        haloCol = float3(119, 158, 203) / 255.0;
        accentCol = float3(255, 182, 193) / 255.0;
        planeAlpha = 0.98;
    } else {
        coreCol = float3(255, 255, 255) / 255.0;
        haloCol = float3(186, 228, 250) / 255.0;
        accentCol = float3(88, 236, 208) / 255.0;
        planeAlpha = 1.0;
    }

    float3 rgb;
    float gradA;

    if (isBokeh) {
        if (isAccent && theme == 2) {
            // Obsidian dark bokeh ash ember.
            float3 c0 = float3(12, 14, 18) / 255.0;
            float3 c1 = float3(28, 30, 34) / 255.0;
            if (r < 0.55) {
                float k = r / 0.55;
                rgb = lerp(c0, c1, k);
                gradA = lerp(0.58, 0.26, k);
            } else {
                rgb = c1;
                gradA = lerp(0.26, 0.0, (r - 0.55) / 0.45);
            }
        } else if (isAccent) {
            if (r < 0.36) {
                float k = r / 0.36;
                rgb = lerp(coreCol, accentCol, k);
                gradA = lerp(0.78, 0.46, k);
            } else if (r < 0.68) {
                rgb = accentCol;
                gradA = lerp(0.46, 0.14, (r - 0.36) / 0.32);
            } else {
                rgb = accentCol;
                gradA = lerp(0.14, 0.0, (r - 0.68) / 0.32);
            }
        } else {
            if (r < 0.38) {
                float k = r / 0.38;
                rgb = lerp(coreCol, haloCol, k);
                gradA = lerp(0.72, 0.38, k);
            } else if (r < 0.68) {
                rgb = haloCol;
                gradA = lerp(0.38, 0.12, (r - 0.38) / 0.30);
            } else {
                rgb = haloCol;
                gradA = lerp(0.12, 0.0, (r - 0.68) / 0.32);
            }
        }
    } else if (isGlint && (theme == 1 || theme == 3 || theme == 4)) {
        // Regal, Frost & OStim mid-plane crystal/star glints.
        if (r < 0.32) {
            rgb = coreCol;
            gradA = lerp(1.0, 0.98, r / 0.32);
        } else if (r < 0.62) {
            float k = (r - 0.32) / 0.30;
            rgb = lerp(coreCol, accentCol, k);
            gradA = lerp(0.98, 0.86, k);
        } else {
            rgb = accentCol;
            gradA = lerp(0.86, 0.0, (r - 0.62) / 0.38);
        }
    } else if (isAccent && theme == 2) {
        // Obsidian dark charcoal ash sparks.
        float3 c0 = float3(16, 18, 22) / 255.0;
        float3 c1 = float3(48, 52, 58) / 255.0;
        if (r < 0.55) {
            float k = r / 0.55;
            rgb = lerp(c0, c1, k);
            gradA = lerp(0.92, 0.72, k);
        } else {
            rgb = c1;
            gradA = lerp(0.72, 0.0, (r - 0.55) / 0.45);
        }
    } else if (isAccent) {
        if (r < 0.48) {
            float k = r / 0.48;
            rgb = lerp(coreCol, accentCol, k);
            gradA = lerp(1.0, 0.88, k);
        } else {
            rgb = accentCol;
            gradA = lerp(0.88, 0.0, (r - 0.48) / 0.52);
        }
    } else {
        if (r < 0.44) {
            rgb = coreCol;
            gradA = lerp(1.0, 0.92, r / 0.44);
        } else if (r < 0.72) {
            float k = (r - 0.44) / 0.28;
            rgb = lerp(coreCol, haloCol, k);
            gradA = lerp(0.92, 0.55, k);
        } else {
            rgb = haloCol;
            gradA = lerp(0.55, 0.0, (r - 0.72) / 0.28);
        }
    }

    const float finalA = saturate(gradA * i.meta.x * planeAlpha * overallAlpha);
    if (finalA <= 0.001) {
        discard;
    }
    return EncodePremul(rgb, finalA);
}
