// Shared by every world shader: one sun, a sky/ground ambient term and a soft
// shadow, so boxes and cooked meshes always match.
cbuffer CameraConstants : register(b0)
{
    row_major float4x4 viewProjection;
    row_major float4x4 lightViewProjection;
    float4 toSun;      // xyz: direction to the sun
    float4 toViewer;   // xyz: direction to the camera
    float4 shadowInfo; // x: shadow texel size, y: 1 when a shadow map is bound
};

Texture2D shadowMap : register(t0);
SamplerComparisonState shadowSampler : register(s0);

float3 srgbToLinear(float3 value)
{
    return pow(max(value, 0.0f), 2.2f);
}

float3 linearToSrgb(float3 value)
{
    return pow(saturate(value), 1.0f / 2.2f);
}

float sunVisibility(float3 worldPosition, float3 normal)
{
    if (shadowInfo.y < 0.5f)
        return 1.0f;
    // Offsetting along the normal keeps lit surfaces free of shadow speckle.
    const float4 light = mul(float4(worldPosition + normal * 0.05f, 1.0f), lightViewProjection);
    const float2 uv = float2(light.x * 0.5f + 0.5f, 0.5f - light.y * 0.5f);
    if (any(uv < 0.0f) || any(uv > 1.0f) || light.z >= 1.0f)
        return 1.0f;
    float lit = 0.0f;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x)
            lit += shadowMap.SampleCmpLevelZero(
                shadowSampler, uv + float2(x, y) * shadowInfo.x * 1.25f, light.z - 0.0006f);
    return lit / 9.0f;
}

// Takes and returns colour in linear light.
float3 shade(float3 albedo, float3 normal, float3 worldPosition)
{
    const float3 sun = float3(1.00f, 0.92f, 0.78f) * 0.70f;
    const float3 sky = float3(0.40f, 0.44f, 0.50f);
    const float3 ground = float3(0.30f, 0.27f, 0.24f);
    const float direct = saturate(dot(normal, toSun.xyz));
    const float visible = direct > 0.0f ? sunVisibility(worldPosition, normal) : 0.0f;
    return albedo * (lerp(ground, sky, normal.y * 0.5f + 0.5f) + sun * direct * visible);
}
