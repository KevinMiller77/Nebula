#include <metal_stdlib>
using namespace metal;

// Darkens toward Color past Radius from the center (in screen UV); Color.a is the strength

struct VertexInput
{
    float3 Translation  [[attribute(0)]];
    float3 Rotation     [[attribute(1)]];
    float3 Scale        [[attribute(2)]];
    float4 QuadIndexPos [[attribute(3)]];
    float4 Color        [[attribute(4)]];
    float2 TexCoord     [[attribute(5)]];
    float TexIndex      [[attribute(6)]];
    float TilingFactor  [[attribute(7)]];
    int EntityID        [[attribute(8)]];
};

struct VertexOutput
{
    float4 Position [[position]];
    float2 TexCoord;
    float2 ScreenUV;
    float  TexIndex;
};

struct VignetteMaterial
{
    float4 Color;
    float Radius;
    float Softness;
};

struct FragmentOutput {
    float4 Color [[color(0)]];
};

// Post quads are drawn in clip space, so the camera and the quad's transform are skipped
vertex VertexOutput vertexMain(VertexInput input [[stage_in]]) {
    VertexOutput Output;
    Output.Position = float4(input.QuadIndexPos.xy * 2.0, 0.0, 1.0);
    Output.TexCoord = input.TexCoord;
    Output.ScreenUV = input.QuadIndexPos.xy + 0.5;
    Output.TexIndex = input.TexIndex;
    return Output;
}

fragment FragmentOutput fragmentMain(VertexOutput input [[stage_in]], constant VignetteMaterial& Material [[buffer(2)]], array<texture2d<float>, 32> textures [[texture(0)]]) {
    constexpr sampler screenSampler(coord::normalized, filter::nearest, address::clamp_to_edge);
    float4 src = textures[int(input.TexIndex)].sample(screenSampler, input.TexCoord);

    float edge = smoothstep(Material.Radius - Material.Softness, Material.Radius, length(input.ScreenUV - 0.5));
    src.rgb = mix(src.rgb, Material.Color.rgb, edge * Material.Color.a);

    FragmentOutput Output;
    Output.Color = float4(src.rgb, 1.0);
    return Output;
}
