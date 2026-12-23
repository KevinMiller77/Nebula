#include "ComponentTypes.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace ComponentNames {
        constexpr char Transform[]       = "Transform";
        constexpr char Camera[]          = "Camera";

        constexpr char SpriteRenderer[]  = "SpriteRenderer";
        constexpr char SpriteAnimator[]  = "SpriteAnimator";
        constexpr char TileMap[]         = "TileMap";
        constexpr char Text[]            = "Text";
        constexpr char Mesh[]            = "Mesh";

        constexpr char Collider[]        = "Collider2D";
        constexpr char SpriteCollider[]  = "SpriteCollider";
        constexpr char TileMapCollider[] = "TileMapCollider";
        constexpr char Mover[]           = "Mover2D";

        constexpr char AudioSource[]     = "AudioSource";
        constexpr char AudioListener[]   = "AudioListener";

        constexpr char Scripts[]         = "Scripts";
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

        constexpr char TileMap[]      = "TileMap";
        constexpr char Mesh[]         = "Mesh";
    }

    namespace MoverKeys {
        constexpr char Velocity[] = "Velocity";
    }

    namespace AnimatorKeys {
        constexpr char StateMachine[] = "StateMachine";
        constexpr char PlayRate[]     = "PlayRate";
        constexpr char Facing[]       = "Facing";
    }

    namespace TextKeys {
        constexpr char Text[]     = "Text";
        constexpr char Font[]     = "Font";
        constexpr char Align[]    = "Align";

        constexpr char Size[]     = "Size";
        constexpr char MaxWidth[] = "MaxWidth";
        constexpr char RichText[] = "RichText";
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

    namespace ColliderKeys {
        constexpr char Enabled[] = "Enabled";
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

    namespace AlignNames {
        constexpr char Left[]   = "Left";
        constexpr char Center[] = "Center";
        constexpr char Right[]  = "Right";
    }

    static const EnumNames<SceneCamera::ProjectionType> s_ProjectionNames = {
        { SceneCamera::ProjectionType::Perspective,  ProjectionNames::Perspective },
        { SceneCamera::ProjectionType::Orthographic, ProjectionNames::Orthographic }
    };

    static const EnumNames<SpriteRendererComponent::RenderType> s_RenderTypeNames = {
        { SpriteRendererComponent::RenderType::NONE, RenderTypeNames::None },
        { SpriteRendererComponent::RenderType::LINE, RenderTypeNames::Line },
        { SpriteRendererComponent::RenderType::QUAD, RenderTypeNames::Quad }
    };

    static const EnumNames<TextAlign> s_AlignNames = {
        { TextAlign::Left,   AlignNames::Left },
        { TextAlign::Center, AlignNames::Center },
        { TextAlign::Right,  AlignNames::Right }
    };

    template<typename T>
    static void Read(const YAML::Node& data, const char* key, T& value) {
        if (data[key])
            value = data[key].as<T>();
    }

    template<typename T>
    static void ReadName(const YAML::Node& data, const char* key, const EnumNames<T>& names, T& value) {
        if (!data[key])
            return;

        std::string saved = data[key].as<std::string>();
        if (!FindByName(names, saved, value))
            LOG_ERR("[Scene] %s isn't a value for %s\n", saved.c_str(), key);
    }

    template<typename T>
    static void WriteLink(YAML::Node& data, const char* key, const AssetRef<T>& link) {
        if (link.GetID().IsValid())
            data[key] = link;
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

        bool animatorPicksPicture = entity.HasComponent<SpriteAnimatorComponent>();
        if (!animatorPicksPicture) {
            WriteLink(data, DrawKeys::Sprite, sprite.Sprite);
            if (sprite.Texture && !sprite.Sprite.GetID().IsValid())
                LOG_ERR("[Scene] The texture on %s isn't saved. Give it a Sprite instead\n", entity.GetComponent<TagComponent>().Tag.c_str());
        }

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

        Read(data, DrawKeys::Sprite, sprite.Sprite);
        Read(data, DrawKeys::Material, sprite.Material);
        Read(data, DrawKeys::TilingFactor, sprite.TilingFactor);
        Read(data, DrawKeys::FlipX, sprite.FlipX);
        Read(data, DrawKeys::FlipY, sprite.FlipY);

        Read(data, DrawKeys::SortLayer, sprite.SortLayer);
        Read(data, DrawKeys::YSort, sprite.YSort);
        Read(data, DrawKeys::SortOffset, sprite.SortOffset);
    }

    static void SaveMesh(Entity entity, YAML::Node& data) {
        WriteLink(data, DrawKeys::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void LoadMesh(Entity entity, const YAML::Node& data) {
        Read(data, DrawKeys::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void SaveCollider(Entity entity, YAML::Node& data) {
        data = entity.GetComponent<ColliderComponent2D>().GetColliders();
    }

    static void LoadCollider(Entity entity, const YAML::Node& data) {
        for (const YAML::Node& saved : data)
            entity.GetComponent<ColliderComponent2D>().Add(saved.as<Collider2D>());
    }

    static void SaveSpriteCollider(Entity entity, YAML::Node& data) {
        data[ColliderKeys::Enabled] = entity.GetComponent<SpriteColliderComponent>().Enabled;
    }

    static void LoadSpriteCollider(Entity entity, const YAML::Node& data) {
        Read(data, ColliderKeys::Enabled, entity.GetComponent<SpriteColliderComponent>().Enabled);
    }

    static void SaveTileMapCollider(Entity entity, YAML::Node& data) {
        data[ColliderKeys::Enabled] = entity.GetComponent<TileMapColliderComponent>().Enabled;
    }

    static void LoadTileMapCollider(Entity entity, const YAML::Node& data) {
        Read(data, ColliderKeys::Enabled, entity.GetComponent<TileMapColliderComponent>().Enabled);
    }

    static void SaveMover(Entity entity, YAML::Node& data) {
        data[MoverKeys::Velocity] = entity.GetComponent<MoverComponent2D>().Velocity;
    }

    static void LoadMover(Entity entity, const YAML::Node& data) {
        Read(data, MoverKeys::Velocity, entity.GetComponent<MoverComponent2D>().Velocity);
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

        AssetRef<Sound> sound;
        Read(data, AudioKeys::Sound, sound);

        bool loop = false, spatial = false;
        float gain = 1.0f, pitch = 1.0f;
        Read(data, AudioKeys::Loop, loop);
        Read(data, AudioKeys::Spatial, spatial);
        Read(data, AudioKeys::Gain, gain);
        Read(data, AudioKeys::Pitch, pitch);

        component.Source = AudioSource::Create(sound, spatial, loop, gain, pitch);
    }

    static void SaveAudioListener(Entity entity, YAML::Node& data) {
        data[AudioKeys::Active] = entity.GetComponent<AudioListenerComponent>().IsActiveListener;
    }

    static void LoadAudioListener(Entity entity, const YAML::Node& data) {
        Read(data, AudioKeys::Active, entity.GetComponent<AudioListenerComponent>().IsActiveListener);
    }

    static void SaveSpriteAnimator(Entity entity, YAML::Node& data) {
        const Ref<AnimInstance>& animator = entity.GetComponent<SpriteAnimatorComponent>().Animator;
        if (!animator)
            return;

        WriteLink(data, AnimatorKeys::StateMachine, animator->GetStateMachine());
        data[AnimatorKeys::PlayRate] = animator->PlayRate;
        data[AnimatorKeys::Facing] = animator->GetFacingAngle();
    }

    static void LoadSpriteAnimator(Entity entity, const YAML::Node& data) {
        AssetRef<AnimStateMachine> stateMachine;
        Read(data, AnimatorKeys::StateMachine, stateMachine);
        Ref<AnimInstance> animator = CreateRef<AnimInstance>(stateMachine);

        float facing = animator->GetFacingAngle();
        Read(data, AnimatorKeys::Facing, facing);
        animator->SetFacingAngle(facing);
        Read(data, AnimatorKeys::PlayRate, animator->PlayRate);

        entity.GetComponent<SpriteAnimatorComponent>().Animator = animator;
    }

    static void SaveTileMap(Entity entity, YAML::Node& data) {
        WriteLink(data, DrawKeys::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void LoadTileMap(Entity entity, const YAML::Node& data) {
        Read(data, DrawKeys::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void SaveText(Entity entity, YAML::Node& data) {
        const auto& text = entity.GetComponent<TextComponent>();

        data[TextKeys::Text] = text.Text;
        WriteLink(data, TextKeys::Font, text.Font);
        data[TextKeys::Align] = s_AlignNames.at(text.Align);

        data[TextKeys::Size] = text.Size;
        data[TextKeys::MaxWidth] = text.MaxWidth;

        data[DrawKeys::Color] = text.Color;
        data[TextKeys::RichText] = text.RichText;

        data[DrawKeys::SortLayer] = text.SortLayer;
        data[DrawKeys::Hidden] = text.Hidden;
    }

    static void LoadText(Entity entity, const YAML::Node& data) {
        auto& text = entity.GetComponent<TextComponent>();

        Read(data, TextKeys::Text, text.Text);
        Read(data, TextKeys::Font, text.Font);
        ReadName(data, TextKeys::Align, s_AlignNames, text.Align);

        Read(data, TextKeys::Size, text.Size);
        Read(data, TextKeys::MaxWidth, text.MaxWidth);

        Read(data, DrawKeys::Color, text.Color);
        Read(data, TextKeys::RichText, text.RichText);

        Read(data, DrawKeys::SortLayer, text.SortLayer);
        Read(data, DrawKeys::Hidden, text.Hidden);
    }

    static void SaveScripts(Entity entity, YAML::Node& data) {
        for (const NativeScriptComponent::Slot& script : entity.GetComponent<NativeScriptComponent>().Scripts) {
            if (script.Name.empty())
                LOG_ERR("[Scene] A script on %s isn't saved. Register it before it is bound\n", entity.GetComponent<TagComponent>().Tag.c_str());
            else
                data.push_back(script.Name);
        }
    }

    static void LoadScripts(Entity entity, const YAML::Node& data) {
        for (const YAML::Node& script : data) {
            std::string name = script.as<std::string>();
            if (!ScriptTypes::Find(name))
                LOG_ERR("[Scene] The script %s on %s isn't registered, so it doesn't run\n", name.c_str(), entity.GetComponent<TagComponent>().Tag.c_str());

            entity.GetComponent<NativeScriptComponent>().Bind(name);
        }
    }

    void ComponentTypes::RegisterEngineTypes() {
        Register<TransformComponent>(ComponentNames::Transform, SaveTransform, LoadTransform);
        Register<CameraComponent>(ComponentNames::Camera, SaveCamera, LoadCamera);

        Register<SpriteRendererComponent>(ComponentNames::SpriteRenderer, SaveSpriteRenderer, LoadSpriteRenderer);
        Register<SpriteAnimatorComponent>(ComponentNames::SpriteAnimator, SaveSpriteAnimator, LoadSpriteAnimator);
        Register<TileMapComponent>(ComponentNames::TileMap, SaveTileMap, LoadTileMap);
        Register<TextComponent>(ComponentNames::Text, SaveText, LoadText);
        Register<MeshComponent>(ComponentNames::Mesh, SaveMesh, LoadMesh);

        Register<ColliderComponent2D>(ComponentNames::Collider, SaveCollider, LoadCollider);
        Register<SpriteColliderComponent>(ComponentNames::SpriteCollider, SaveSpriteCollider, LoadSpriteCollider);
        Register<TileMapColliderComponent>(ComponentNames::TileMapCollider, SaveTileMapCollider, LoadTileMapCollider);
        Register<MoverComponent2D>(ComponentNames::Mover, SaveMover, LoadMover);

        Register<AudioSourceComponent>(ComponentNames::AudioSource, SaveAudioSource, LoadAudioSource);
        Register<AudioListenerComponent>(ComponentNames::AudioListener, SaveAudioListener, LoadAudioListener);

        Register<NativeScriptComponent>(ComponentNames::Scripts, SaveScripts, LoadScripts);
    }
}
