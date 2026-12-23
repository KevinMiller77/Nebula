#pragma once

namespace Thane {
    // Built-in shaders, as EngineAssets paths without an extension
    namespace ShaderPaths {
        inline constexpr char TexQuad[]    = "shaders/TexQuad";
        inline constexpr char Line[]       = "shaders/Line";
        inline constexpr char Text[]       = "shaders/Text";
        inline constexpr char PBRStatic[]  = "shaders/PBR_Static";
        inline constexpr char ResolveInt[] = "shaders/ResolveInt";

        inline constexpr char Fade[]       = "shaders/post/Fade";
        inline constexpr char Tint[]       = "shaders/post/Tint";
        inline constexpr char Vignette[]   = "shaders/post/Vignette";
    }

    // Names in the ShaderLibrary
    namespace ShaderNames {
        inline constexpr char TexQuad[]   = "TexQuad";
        inline constexpr char Line[]      = "Line";
        inline constexpr char PBRStatic[] = "PBR_Static";
        inline constexpr char PBRAnim[]   = "PBR_Anim";
    }

    namespace ShaderUniforms {
        inline constexpr char Camera[]         = "Camera";
        inline constexpr char Transform[]      = "Transform";
        inline constexpr char Entity[]         = "Entity";

        inline constexpr char AlbedoTexture[]  = "u_AlbedoTexture";
        inline constexpr char BoneTransforms[] = "u_BoneTransforms";
    }

    namespace PBRParameters {
        inline constexpr char AlbedoColor[]     = "AlbedoColor";
        inline constexpr char AlbedoTexToggle[] = "AlbedoTexToggle";
    }

    namespace ShaderExtensions {
        inline constexpr char Metal[]  = ".metal";
        inline constexpr char OpenGL[] = ".glsl";
    }
}
