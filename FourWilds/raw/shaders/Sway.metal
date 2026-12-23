#include <metal_stdlib>
using namespace metal;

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
    float4 Position     [[position]];
    float4 Color        [[shared]];
    float2 TexCoord     [[shared]];
    float  TexIndex      [[shared]];
    float  TilingFactor [[shared]];
    int    EntityID     [[shared]];
};

struct SwayMaterial
{
    float Time;
    float Strength;
    float Speed;
};

struct FragmentOutput {
    float4 Color [[color(0)]];
    int    EntityID [[color(1)]];
};

float4x4 rotationMatrix(float3 axis, float angle)
{
    axis = normalize(axis);
    float s = sin(angle);
    float c = cos(angle);
    float oc = 1.0 - c;
    
    return float4x4(oc * axis.x * axis.x + c,           oc * axis.x * axis.y - axis.z * s,  oc * axis.z * axis.x + axis.y * s,  0.0,
                    oc * axis.x * axis.y + axis.z * s,  oc * axis.y * axis.y + c,           oc * axis.y * axis.z - axis.x * s,  0.0,
                    oc * axis.z * axis.x - axis.y * s,  oc * axis.y * axis.z + axis.x * s,  oc * axis.z * axis.z + c,           0.0,
                    0.0,                                0.0,                                0.0,                                1.0);
}

float4x4 toScaleMatrix(float3 scale) {
    return float4x4(scale.x, 0,       0,       0,
                    0,       scale.y, 0,       0,
                    0,       0,       scale.z, 0,
                    0,       0,       0,       1);
}

float4x4 toTranslationMatrix(float3 translation) {
    return float4x4(1,              0,              0,              translation.x,
                    0,              1,              0,              translation.y,
                    0,              0,              1,              translation.z,
                    0,              0,              0,              1);
}

vertex VertexOutput vertexMain(VertexInput input [[stage_in]], constant float4x4& Camera [[buffer(1)]], constant SwayMaterial& Material [[buffer(2)]]) {
    VertexOutput Output = {0};

    Output.Color = input.Color;
	Output.TexCoord = input.TexCoord;
	Output.TexIndex = input.TexIndex;
	Output.TilingFactor = input.TilingFactor;
    Output.EntityID = input.EntityID;
    
	float4x4 scaleAsMat4 = toScaleMatrix(input.Scale);
    
    float4x4 rotAsMat4 = 
            rotationMatrix(float3(1, 0, 0), input.Rotation.x) 
        *   rotationMatrix(float3(0, 1, 0), input.Rotation.y) 
        *   rotationMatrix(float3(0, 0, 1), input.Rotation.z);

    float4x4 transAsMat4 = toTranslationMatrix(input.Translation);
    
    float4 world = input.QuadIndexPos * scaleAsMat4 * rotAsMat4 * transAsMat4;

    // Only the top edge moves; each sprite gets its own phase from its position
    float top = input.QuadIndexPos.y + 0.5;
    world.x += sin(Material.Time * Material.Speed + input.Translation.x * 1.7) * Material.Strength * top;

    Output.Position = world * Camera;

    return Output;
}

fragment FragmentOutput fragmentMain(VertexOutput input [[stage_in]], array<texture2d<float>, 32> u_Textures [[texture(0)]]){
    float4 color = input.Color;
    float2 texCoord = input.TexCoord;
    float texIndex = input.TexIndex;
    float tilingFactor = input.TilingFactor;
    int entityID = input.EntityID;

    constexpr sampler spriteSampler(coord::normalized, address::repeat, min_filter::linear, mag_filter::nearest, mip_filter::linear);
    float4 texColor = u_Textures[int(texIndex)].sample(spriteSampler, texCoord * tilingFactor);

    FragmentOutput Output = {0};
    Output.Color = color * texColor;

    if (texColor.w < 0.001) {
        Output.EntityID = -1;
    } else {
        Output.EntityID = entityID;
    }

    return Output;
}