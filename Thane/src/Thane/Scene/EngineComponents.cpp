#include "ComponentTypes.h"

#include <map>

#include <yaml-cpp/yaml.h>

#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace ComponentNames {
        constexpr char Transform[]      = "Transform";
        constexpr char Camera[]         = "Camera";

        constexpr char SpriteRenderer[] = "SpriteRenderer";
        constexpr char Mesh[]           = "Mesh";

        constexpr char AudioSource[]    = "AudioSource";
        constexpr char AudioListener[]  = "AudioListener";
    }

    namespace TransformKeys {
        constexpr char Translation[]  = "Translation";
        constexpr char Rotation[]     = "Rotation";
        constexpr char Scale[]        = "Scale";
        constexpr char InheritScale[] = "InheritScale";

        constexpr char LineStart[]    = "LineStart";
        constexpr char LineEnd[]      = "LineEnd";
    }

    namespace CameraKeys {
        constexpr char Main[]             = "Main";
        constexpr char Projection[]       = "Projection";
        constexpr char FixedAspectRatio[] = "FixedAspectRatio";

        constexpr char PerspectiveFOV[]   = "PerspectiveFOV";
        constexpr char PerspectiveNear[]  = "PerspectiveNear";
        constexpr char PerspectiveFar[]   = "PerspectiveFar";

        constexpr char OrthographicSize[] = "OrthographicSize";
        constexpr char OrthographicNear[] = "OrthographicNear";
        constexpr char OrthographicFar[]  = "OrthographicFar";
    }

    namespace DrawKeys {
        constexpr char Type[]         = "Type";
        constexpr char Hidden[]       = "Hidden";
        constexpr char Color[]        = "Color";

        constexpr char Sprite[]       = "Sprite";
        constexpr char Material[]     = "Material";
        constexpr char TilingFactor[] = "TilingFactor";
        constexpr char FlipX[]        = "FlipX";
        constexpr char FlipY[]        = "FlipY";

        constexpr char SortLayer[]    = "SortLayer";
        constexpr char YSort[]        = "YSort";
        constexpr char SortOffset[]   = "SortOffset";

        constexpr char Mesh[]         = "Mesh";
    }

    namespace AudioKeys {
        constexpr char Active[]      = "Active";
        constexpr char PlayOnStart[] = "PlayOnStart";

        constexpr char Sound[]       = "Sound";
        constexpr char Loop[]        = "Loop";
        constexpr char Spatial[]     = "Spatial";
        constexpr char Gain[]        = "Gain";
        constexpr char Pitch[]       = "Pitch";
    }

    namespace ProjectionNames {
        constexpr char Perspective[]  = "Perspective";
        constexpr char Orthographic[] = "Orthographic";
    }

    namespace RenderTypeNames {
        constexpr char None[] = "None";
        constexpr char Line[] = "Line";
        constexpr char Quad[] = "Quad";
    }

    static const std::map<SceneCamera::ProjectionType, std::string> s_ProjectionNames = {
        { SceneCamera::ProjectionType::Perspective,  ProjectionNames::Perspective },
        { SceneCamera::ProjectionType::Orthographic, ProjectionNames::Orthographic }
    };

    static const std::map<SpriteRendererComponent::RenderType, std::string> s_RenderTypeNames = {
        { SpriteRendererComponent::RenderType::NONE, RenderTypeNames::None },
        { SpriteRendererComponent::RenderType::LINE, RenderTypeNames::Line },
        { SpriteRendererComponent::RenderType::QUAD, RenderTypeNames::Quad }
    };

    template<typename T>
    static void Read(const YAML::Node& data, const char* key, T& value) {
        if (data[key])
            value = data[key].as<T>();
    }

    template<typename T>
    static void ReadName(const YAML::Node& data, const char* key, const std::map<T, std::string>& names, T& value) {
        if (!data[key])
            return;

        std::string saved = data[key].as<std::string>();
        for (const auto& [named, name] : names) {
            if (name == saved) {
                value = named;
                return;
            }
        }

        LOG_ERR("[Scene] %s isn't a value for %s\n", saved.c_str(), key);
    }

    template<typename T>
    static void WriteLink(YAML::Node& data, const char* key, const AssetRef<T>& link) {
        if (link.GetID().IsValid())
            data[key] = link.GetID().ToString();
    }

    template<typename T>
    static AssetRef<T> ReadLink(const YAML::Node& data, const char* key) {
        if (!data[key])
            return {};

        GUID id = GUID::FromString(data[key].as<std::string>());
        if (!id.IsValid()) {
            LOG_ERR("[Scene] The ID for %s is broken\n", key);
            return {};
        }

        return AssetRef<T>(id);
    }

    static void SaveTransform(Entity entity, YAML::Node& data) {
        const auto& transform = entity.GetComponent<TransformComponent>();

        data[TransformKeys::Translation] = transform.Translation;
        data[TransformKeys::Rotation] = transform.Rotation;
        data[TransformKeys::Scale] = transform.Scale;
        data[TransformKeys::InheritScale] = transform.InheritScale;

        data[TransformKeys::LineStart] = transform.LineCoords[0];
        data[TransformKeys::LineEnd] = transform.LineCoords[1];
    }

    static void LoadTransform(Entity entity, const YAML::Node& data) {
        auto& transform = entity.GetComponent<TransformComponent>();

        Read(data, TransformKeys::Translation, transform.Translation);
        Read(data, TransformKeys::Rotation, transform.Rotation);
        Read(data, TransformKeys::Scale, transform.Scale);
        Read(data, TransformKeys::InheritScale, transform.InheritScale);

        Read(data, TransformKeys::LineStart, transform.LineCoords[0]);
        Read(data, TransformKeys::LineEnd, transform.LineCoords[1]);
    }

    static void SaveCamera(Entity entity, YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        data[CameraKeys::Main] = camera.WantsMainCamera() || entity.GetScene()->IsPrimaryCamera(entity);
        data[CameraKeys::Projection] = s_ProjectionNames.at(camera.GetProjectionType());
        data[CameraKeys::FixedAspectRatio] = component.FixedAspectRatio;

        data[CameraKeys::PerspectiveFOV] = camera.GetPerspectiveVerticalFOV();
        data[CameraKeys::PerspectiveNear] = camera.GetPerspectiveNearClip();
        data[CameraKeys::PerspectiveFar] = camera.GetPerspectiveFarClip();

        data[CameraKeys::OrthographicSize] = camera.GetOrthographicSize();
        data[CameraKeys::OrthographicNear] = camera.GetOrthographicNearClip();
        data[CameraKeys::OrthographicFar] = camera.GetOrthographicFarClip();
    }

    static void LoadCamera(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        bool main = camera.WantsMainCamera();
        Read(data, CameraKeys::Main, main);
        camera.WantsMainCamera(main);

        Read(data, CameraKeys::FixedAspectRatio, component.FixedAspectRatio);
        camera.SetFixedAspectRatio(component.FixedAspectRatio);

        float fov = camera.GetPerspectiveVerticalFOV(), perspectiveNear = camera.GetPerspectiveNearClip(), perspectiveFar = camera.GetPerspectiveFarClip();
        Read(data, CameraKeys::PerspectiveFOV, fov);
        Read(data, CameraKeys::PerspectiveNear, perspectiveNear);
        Read(data, CameraKeys::PerspectiveFar, perspectiveFar);
        camera.SetPerspective(fov, perspectiveNear, perspectiveFar);

        float size = camera.GetOrthographicSize(), orthographicNear = camera.GetOrthographicNearClip(), orthographicFar = camera.GetOrthographicFarClip();
        Read(data, CameraKeys::OrthographicSize, size);
        Read(data, CameraKeys::OrthographicNear, orthographicNear);
        Read(data, CameraKeys::OrthographicFar, orthographicFar);
        camera.SetOrthographic(size, orthographicNear, orthographicFar);

        SceneCamera::ProjectionType projection = SceneCamera::ProjectionType::Orthographic;
        ReadName(data, CameraKeys::Projection, s_ProjectionNames, projection);
        camera.SetProjectionType(projection);
    }

    static void SaveSpriteRenderer(Entity entity, YAML::Node& data) {
        const auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        data[DrawKeys::Type] = s_RenderTypeNames.at(sprite.Type);
        data[DrawKeys::Hidden] = sprite.Hidden;
        data[DrawKeys::Color] = sprite.Color;

        WriteLink(data, DrawKeys::Sprite, sprite.Sprite);
        if (sprite.Texture && !sprite.Sprite.GetID().IsValid())
            LOG_ERR("[Scene] The texture on %s isn't saved. Give it a Sprite instead\n", entity.GetComponent<TagComponent>().Tag.c_str());

        WriteLink(data, DrawKeys::Material, sprite.Material);
        data[DrawKeys::TilingFactor] = sprite.TilingFactor;
        data[DrawKeys::FlipX] = sprite.FlipX;
        data[DrawKeys::FlipY] = sprite.FlipY;

        data[DrawKeys::SortLayer] = sprite.SortLayer;
        data[DrawKeys::YSort] = sprite.YSort;
        data[DrawKeys::SortOffset] = sprite.SortOffset;
    }

    static void LoadSpriteRenderer(Entity entity, const YAML::Node& data) {
        auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        ReadName(data, DrawKeys::Type, s_RenderTypeNames, sprite.Type);
        Read(data, DrawKeys::Hidden, sprite.Hidden);
        Read(data, DrawKeys::Color, sprite.Color);

        sprite.Sprite = ReadLink<Sprite>(data, DrawKeys::Sprite);
        sprite.Material = ReadLink<Material>(data, DrawKeys::Material);
        Read(data, DrawKeys::TilingFactor, sprite.TilingFactor);
        Read(data, DrawKeys::FlipX, sprite.FlipX);
        Read(data, DrawKeys::FlipY, sprite.FlipY);

        Read(data, DrawKeys::SortLayer, sprite.SortLayer);
        Read(data, DrawKeys::YSort, sprite.YSort);
        Read(data, DrawKeys::SortOffset, sprite.SortOffset);
    }

    static void SaveMesh(Entity entity, YAML::Node& data) {
        WriteLink(data, DrawKeys::Mesh, entity.GetComponent<MeshComponent>().m_Mesh);
    }

    static void LoadMesh(Entity entity, const YAML::Node& data) {
        entity.GetComponent<MeshComponent>().m_Mesh = ReadLink<Mesh>(data, DrawKeys::Mesh);
    }

    static void SaveAudioSource(Entity entity, YAML::Node& data) {
        const auto& component = entity.GetComponent<AudioSourceComponent>();
        const AudioSource& source = *component.Source;

        WriteLink(data, AudioKeys::Sound, source.GetSound());
        data[AudioKeys::PlayOnStart] = component.PlayOnStart;

        data[AudioKeys::Loop] = source.GetLoop();
        data[AudioKeys::Spatial] = source.GetSpatial();
        data[AudioKeys::Gain] = source.GetGain();
        data[AudioKeys::Pitch] = source.GetPitch();
    }

    static void LoadAudioSource(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<AudioSourceComponent>();
        Read(data, AudioKeys::PlayOnStart, component.PlayOnStart);

        bool loop = false, spatial = false;
        float gain = 1.0f, pitch = 1.0f;
        Read(data, AudioKeys::Loop, loop);
        Read(data, AudioKeys::Spatial, spatial);
        Read(data, AudioKeys::Gain, gain);
        Read(data, AudioKeys::Pitch, pitch);

        component.Source = AudioSource::Create(ReadLink<Sound>(data, AudioKeys::Sound), spatial, loop, gain, pitch);
    }

    static void SaveAudioListener(Entity entity, YAML::Node& data) {
        data[AudioKeys::Active] = entity.GetComponent<AudioListenerComponent>().IsActiveListener;
    }

    static void LoadAudioListener(Entity entity, const YAML::Node& data) {
        Read(data, AudioKeys::Active, entity.GetComponent<AudioListenerComponent>().IsActiveListener);
    }

    void ComponentTypes::RegisterEngineTypes() {
        Register<TransformComponent>(ComponentNames::Transform, SaveTransform, LoadTransform);
        Register<CameraComponent>(ComponentNames::Camera, SaveCamera, LoadCamera);

        Register<SpriteRendererComponent>(ComponentNames::SpriteRenderer, SaveSpriteRenderer, LoadSpriteRenderer);
        Register<MeshComponent>(ComponentNames::Mesh, SaveMesh, LoadMesh);

        Register<AudioSourceComponent>(ComponentNames::AudioSource, SaveAudioSource, LoadAudioSource);
        Register<AudioListenerComponent>(ComponentNames::AudioListener, SaveAudioListener, LoadAudioListener);
    }
}
