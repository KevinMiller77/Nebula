#pragma once
#include <string>

#include <Core/PlatformInfo.h>
#include <Graphics/ShaderNames.h>

namespace Thane{
	namespace Builtin
	{
        inline constexpr char SourceFolder[] = "./.builtinshadersrc/";

        struct BuiltInShader {
        const std::string src;
        const std::string name;
        BuiltInShader(const std::string& Source, const std::string& Name) : src(Source), name(Name) {}
        };

		const std::string TexQuadSrcOpenGL = std::string("\r\n#type vertex\r\n#version 450 core\r\n\r\nlayout(location = 0) in vec3 a_Translation;\r\nlayout(location = 1) in vec3 a_Rotation;\r\nlayout(location = 2) in vec3 a_Scale;\r\nlayout(location = 3) in vec4 a_QuadIndexPos;\r\nlayout(location = 4) in vec4 a_Color;\r\nlayout(location = 5) in vec2 a_TexCoord;\r\nlayout(location = 6) in float a_TexIndex;\r\nlayout(location = 7) in float a_TilingFactor;\r\nlayout(location = 8) in int a_EntityID;\r\n\r\nlayout (binding = 0) uniform Camera\r\n{\r\n	mat4 u_ViewProjection;\r\n};\r\n\r\nstruct VertexOutput\r\n{\r\n	vec4 Color;\r\n	vec2 TexCoord;\r\n	float TexIndex;\r\n	float TilingFactor;\r\n};\r\n\r\nlayout (location = 0) out VertexOutput Output;\r\nlayout (location = 4) out flat int f_EntityID;\r\n\r\nmat4 rotationMatrix(vec3 axis, float angle)\r\n{\r\n    axis = normalize(axis);\r\n    float s = sin(angle);\r\n    float c = cos(angle);\r\n    float oc = 1.0 - c;\r\n    \r\n    return mat4(oc * axis.x * axis.x + c,           oc * axis.x * axis.y - axis.z * s,  oc * axis.z * axis.x + axis.y * s,  0.0,\r\n                oc * axis.x * axis.y + axis.z * s,  oc * axis.y * axis.y + c,           oc * axis.y * axis.z - axis.x * s,  0.0,\r\n                oc * axis.z * axis.x - axis.y * s,  oc * axis.y * axis.z + axis.x * s,  oc * axis.z * axis.z + c,           0.0,\r\n                0.0,                                0.0,                                0.0,                                1.0);\r\n}\r\n\r\nmat4 toScaleMatrix(vec3 scale) {\r\n    return mat4(scale.x, 0,       0,       0,\r\n                0,       scale.y, 0,       0,\r\n                0,       0,       scale.z, 0,\r\n                0,       0,       0,       1);\r\n}\r\n\r\nmat4 toTranslationMatrix(vec3 translation) {\r\n    return mat4(1,              0,              0,              translation.x,\r\n                0,              1,              0,              translation.y,\r\n                0,              0,              1,              translation.z,\r\n                0,              0,              0,              1);\r\n}\r\n\r\nvoid main()\r\n{\r\n	Output.Color = a_Color;\r\n	Output.TexCoord = a_TexCoord;\r\n	Output.TexIndex = a_TexIndex;\r\n	Output.TilingFactor = a_TilingFactor;\r\n    f_EntityID = a_EntityID;\r\n	mat4 scaleAsMat4 = toScaleMatrix(a_Scale);\r\n    mat4 rotAsMat4 = rotationMatrix(vec3(1, 0, 0), a_Rotation.x) * rotationMatrix(vec3(0, 1, 0), a_Rotation.y) * rotationMatrix(vec3(0, 0, 1), a_Rotation.z);\r\n    mat4 transAsMat4 = toTranslationMatrix(a_Translation);\r\n    gl_Position = a_QuadIndexPos * scaleAsMat4 * rotAsMat4 * transAsMat4 * u_ViewProjection;\r\n}\r\n\r\n#type fragment\r\n#version 450 core\r\n\r\nlayout(location = 0) out vec4 color;\r\nlayout(location = 1) out int o_EntityID;\r\n\r\nstruct VertexOutput\r\n{\r\n	vec4 Color;\r\n	vec2 TexCoord;\r\n	float TexIndex;\r\n	float TilingFactor;\r\n};\r\n\r\nlayout (location = 0) in VertexOutput Input;\r\nlayout (location = 4) flat in int f_EntityID;\r\n\r\nlayout (binding = 0) uniform sampler2D u_Textures[32];\r\n\r\nvoid main()\r\n{\r\n    vec4 texColor = texture(u_Textures[int(Input.TexIndex)], Input.TexCoord * Input.TilingFactor) * Input.Color; \r\n	color = texColor;\r\n    if (texColor.w == 0.0) {\r\n        o_EntityID = -1;\r\n    }\r\n    else {\r\n        o_EntityID = f_EntityID;\r\n    }\r\n}");
		const std::string LineSrcOpenGL = std::string("\r\n#type vertex\r\n#version 450 core\r\n\r\nlayout(location = 0) in vec3 a_Position;\r\nlayout(location = 1) in vec4 a_Color;\r\n\r\nlayout (binding = 0) uniform Camera\r\n{\r\n	mat4 u_ViewProjection;\r\n};\r\n\r\nlayout (location = 0) out vec4 v_Color;\r\n\r\nvoid main()\r\n{\r\n	v_Color = a_Color;\r\n	gl_Position = vec4(a_Position, 1.0) * u_ViewProjection;\r\n}\r\n\r\n#type fragment\r\n#version 450 core\r\n\r\nlayout(location = 0) out vec4 color;\r\n\r\nlayout (location = 0) in vec4 v_Color;\r\n\r\nvoid main()\r\n{\r\n	color = v_Color;\r\n}\r\n\r\n");

        // const std::string TexQuadSrcMetal = std::string();


// #ifdef THN_PLATFORM_MACOS
        // static BuiltInShader TexQuadShader(TexQuadSrcOpenMetal, "TexQuad");
        // static BuiltInShader LineShader(LineSrcOpenMetal, "Line");
// #else
        static BuiltInShader TexQuadShader(TexQuadSrcOpenGL, ShaderNames::TexQuad);
        static BuiltInShader LineShader(LineSrcOpenGL, ShaderNames::Line);
// #endif // DEBUG
	}
}