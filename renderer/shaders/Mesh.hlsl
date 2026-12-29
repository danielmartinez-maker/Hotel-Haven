#include "Lighting.hlsli"

cbuffer MeshConstants : register(b1)
{
    row_major float4x4 world;
    row_major float4x4 normalWorld;
    float4 tint;
};

struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float3 worldNormal : NORMAL0;
    float3 worldPosition : TEXCOORD0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    const float4 worldPosition = mul(float4(input.position, 1.0f), world);
    output.position = mul(worldPosition, viewProjection);
    output.worldNormal = normalize(mul(float4(input.normal, 0.0f), normalWorld).xyz);
    output.color = input.color * tint;
    output.worldPosition = worldPosition.xyz;
    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    // glTF material colours are already linear light.
    const float3 lit = shade(input.color.rgb, normalize(input.worldNormal), input.worldPosition);
    return float4(linearToSrgb(lit), input.color.a);
}
