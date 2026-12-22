// Darkens toward Color past Radius from the center (in screen UV); Color.a is the strength

#type vertex
#version 450 core

layout(location = 0) in vec3 a_Translation;
layout(location = 1) in vec3 a_Rotation;
layout(location = 2) in vec3 a_Scale;
layout(location = 3) in vec4 a_QuadIndexPos;
layout(location = 4) in vec4 a_Color;
layout(location = 5) in vec2 a_TexCoord;
layout(location = 6) in float a_TexIndex;
layout(location = 7) in float a_TilingFactor;
layout(location = 8) in int a_EntityID;

struct VertexOutput
{
	vec2 TexCoord;
	vec2 ScreenUV;
	float TexIndex;
};

layout (location = 0) out VertexOutput Output;

// Post quads are drawn in clip space, so the camera and the quad's transform are skipped
void main()
{
	Output.TexCoord = a_TexCoord;
	Output.ScreenUV = a_QuadIndexPos.xy + 0.5;
	Output.TexIndex = a_TexIndex;
	gl_Position = vec4(a_QuadIndexPos.xy * 2.0, 0.0, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 color;

struct VertexOutput
{
	vec2 TexCoord;
	vec2 ScreenUV;
	float TexIndex;
};

layout (location = 0) in VertexOutput Input;

layout (std140, binding = 4) uniform Material
{
    vec4 Color;
    float Radius;
    float Softness;
};

layout (binding = 0) uniform sampler2D u_Textures[32];

void main()
{
    vec4 src = texture(u_Textures[int(Input.TexIndex)], Input.TexCoord);

    float edge = smoothstep(Radius - Softness, Radius, length(Input.ScreenUV - 0.5));
    src.rgb = mix(src.rgb, Color.rgb, edge * Color.a);

    color = vec4(src.rgb, 1.0);
}
