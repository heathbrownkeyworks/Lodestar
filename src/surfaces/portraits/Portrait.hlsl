// Portraits (branch portrait-test, Option 1): crops and resamples a square region of the live swap-chain
// backbuffer into Lodestar's 512x512 RGBA8 portrait target.
// Compiled by fxc at build time (CMakeLists.txt): a mistake here fails the build.

cbuffer CropC : register(b0)
{
    float4 uvScale;  // xy = (side / texW, side / texH), z = colorMode (0 = SDR, 1 = scRGB FP16, 2 = HDR10 PQ Rec.2020), w = unused
    float4 uvClamp;  // xy = min UV (half texel), zw = max UV ((side - 0.5) / texSize)
};

Texture2D frameTex : register(t0);
SamplerState linearClamp : register(s0);

struct VSOut
{
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

VSOut VS(uint id : SV_VertexID)
{
    VSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    o.uv = uv * uvScale.xy;
    return o;
}

// Preserves SDR shadows and midtones linearly up to the knee, then softly compresses HDR highlights into [0, 1).
float3 SoftKnee(float3 rgb)
{
    const float k = 0.8;
    float3 x = max(rgb - k, 0.0);
    return min(rgb, k) + (1.0 - k) * (x / (x + (1.0 - k)));
}

// Exact sRGB OETF (linear Rec.709 -> sRGB).
float3 LinearToSRGB(float3 c)
{
    c = saturate(c);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(abs(max(c, 1e-6)), 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

// ST 2084 PQ EOTF: decodes normalized HDR10 PQ [0, 1] to linear cd/m^2 (nits).
float3 DecodePQToNits(float3 pq)
{
    float3 n = saturate(pq);
    float3 np = pow(abs(max(n, 1e-7)), 1.0 / 78.84375);
    float3 num = max(np - 0.8359375, 0.0);
    float3 den = max(18.8515625 - 18.6875 * np, 1e-6);
    float3 linear10k = pow(abs(max(num / den, 1e-7)), 1.0 / 0.1593017578125);
    return linear10k * 10000.0;
}

// ITU-R BT.2020 linear -> BT.709 / sRGB linear primaries (D65).
float3 Rec2020ToRec709(float3 c)
{
    return float3(
         1.6604910 * c.r - 0.5876411 * c.g - 0.0728499 * c.b,
        -0.1245505 * c.r + 1.1328999 * c.g - 0.0083494 * c.b,
        -0.0181508 * c.r - 0.1005789 * c.g + 1.1187297 * c.b
    );
}

float4 PS(VSOut i) : SV_Target
{
    float2 uv = clamp(i.uv, uvClamp.xy, uvClamp.zw);
    float3 rgb = frameTex.Sample(linearClamp, uv).rgb;
    if (uvScale.z > 1.5) {
        // HDR10 PQ Rec.2020: decode to nits, normalize by 200-nit SDR paper white, convert to Rec.709, soft-knee + sRGB.
        float3 nits = DecodePQToNits(rgb);
        float3 lin709 = max(Rec2020ToRec709(nits / 200.0), 0.0);
        rgb = LinearToSRGB(SoftKnee(lin709));
    } else if (uvScale.z > 0.5) {
        // scRGB FP16 linear (1.0 = 80 nits): normalize by 200-nit SDR paper white (2.5), soft-knee + sRGB.
        float3 lin709 = max(rgb, 0.0) / 2.5;
        rgb = LinearToSRGB(SoftKnee(lin709));
    }
    return float4(saturate(rgb), 1.0);
}
