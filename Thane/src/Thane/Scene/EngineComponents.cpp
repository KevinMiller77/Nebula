#include "ComponentTypes.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>

namespace Thane {
    StrKey( Transform        );
    StrKey( Camera           );

    StrKey( SpriteRenderer   );
    StrKey( SpriteAnimator   );
    StrKey( TileMap          );
    StrKey( Text             );
    StrKey( Mesh             );

    StrKey( Collider2D       );
    StrKey( SpriteCollider   );
    StrKey( TileMapCollider  );
    StrKey( Mover2D          );

    StrKey( AudioSource      );
    StrKey( AudioListener    );

    StrKey( Scripts          );

    StrKey( Translation      );
    StrKey( Rotation         );
    StrKey( Scale            );
    StrKey( InheritScale     );

    StrKey( LineStart        );
    StrKey( LineEnd          );

    StrKey( Main             );
    StrKey( Projection       );
    StrKey( FixedAspectRatio );

    StrKey( PerspectiveFOV   );
    StrKey( PerspectiveNear  );
    StrKey( PerspectiveFar   );

    StrKey( OrthographicSize );
    StrKey( OrthographicNear );
    StrKey( OrthographicFar  );

    StrKey( Type             );
    StrKey( Hidden           );
    StrKey( Color            );

    StrKey( Sprite           );
    StrKey( Material         );
    StrKey( TilingFactor     );
    StrKey( FlipX            );
    StrKey( FlipY            );

    StrKey( SortLayer        );
    StrKey( YSort            );
    StrKey( SortOffset       );

    StrKey( Velocity         );

    StrKey( StateMachine     );
    StrKey( PlayRate         );
    StrKey( Facing           );

    StrKey( Font             );
    StrKey( Align            );

    StrKey( Size             );
    StrKey( MaxWidth         );
    StrKey( RichText         );

    StrKey( Active           );
    StrKey( PlayOnStart      );

    StrKey( Sound            );
    StrKey( Loop             );
    StrKey( Spatial          );
    StrKey( Gain             );
    StrKey( Pitch            );

    StrKey( Enabled          );

    StrKey( Perspective      );
    StrKey( Orthographic     );

    StrKey( None             );
    StrKey( Line             );
    StrKey( Quad             );

    StrKey( Left             );
    StrKey( Center           );
    StrKey( Right            );

    static const EnumNames<SceneCamera::ProjectionType> s_ProjectionNames = {
        { SceneCamera::ProjectionType::Perspective,  StrKey::Perspective },
        { SceneCamera::ProjectionType::Orthographic, StrKey::Orthographic }
    };

    static const EnumNames<SpriteRendererComponent::RenderType> s_RenderTypeNames = {
        { SpriteRendererComponent::RenderType::NONE, StrKey::None },
        { SpriteRendererComponent::RenderType::LINE, StrKey::Line },
        { SpriteRendererComponent::RenderType::QUAD, StrKey::Quad }
    };

    static const EnumNames<TextAlign> s_AlignNames = {
        { TextAlign::Left,   StrKey::Left },
        { TextAlign::Center, StrKey::Center },
        { TextAlign::Right,  StrKey::Right }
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

        data[StrKey::Translation] = transform.Translation;
        data[StrKey::Rotation] = transform.Rotation;
        data[StrKey::Scale] = transform.Scale;
        data[StrKey::InheritScale] = transform.InheritScale;

        data[StrKey::LineStart] = transform.LineCoords[0];
        data[StrKey::LineEnd] = transform.LineCoords[1];
    }

    static void LoadTransform(Entity entity, const YAML::Node& data) {
        auto& transform = entity.GetComponent<TransformComponent>();

        Read(data, StrKey::Translation, transform.Translation);
        Read(data, StrKey::Rotation, transform.Rotation);
        Read(data, StrKey::Scale, transform.Scale);
        Read(data, StrKey::InheritScale, transform.InheritScale);

        Read(data, StrKey::LineStart, transform.LineCoords[0]);
        Read(data, StrKey::LineEnd, transform.LineCoords[1]);
    }

    static void SaveCamera(Entity entity, YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        data[StrKey::Main] = camera.WantsMainCamera() || entity.GetScene()->IsPrimaryCamera(entity);
        data[StrKey::Projection] = s_ProjectionNames.at(camera.GetProjectionType());
        data[StrKey::FixedAspectRatio] = component.FixedAspectRatio;

        data[StrKey::PerspectiveFOV] = camera.GetPerspectiveVerticalFOV();
        data[StrKey::PerspectiveNear] = camera.GetPerspectiveNearClip();
        data[StrKey::PerspectiveFar] = camera.GetPerspectiveFarClip();

        data[StrKey::OrthographicSize] = camera.GetOrthographicSize();
        data[StrKey::OrthographicNear] = camera.GetOrthographicNearClip();
        data[StrKey::OrthographicFar] = camera.GetOrthographicFarClip();
    }

    static void LoadCamera(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        bool main = camera.WantsMainCamera();
        Read(data, StrKey::Main, main);
        camera.WantsMainCamera(main);

        Read(data, StrKey::FixedAspectRatio, component.FixedAspectRatio);
        camera.SetFixedAspectRatio(component.FixedAspectRatio);

        float fov = camera.GetPerspectiveVerticalFOV(), perspectiveNear = camera.GetPerspectiveNearClip(), perspectiveFar = camera.GetPerspectiveFarClip();
        Read(data, StrKey::PerspectiveFOV, fov);
        Read(data, StrKey::PerspectiveNear, perspectiveNear);
        Read(data, StrKey::PerspectiveFar, perspectiveFar);
        camera.SetPerspective(fov, perspectiveNear, perspectiveFar);

        float size = camera.GetOrthographicSize(), orthographicNear = camera.GetOrthographicNearClip(), orthographicFar = camera.GetOrthographicFarClip();
        Read(data, StrKey::OrthographicSize, size);
        Read(data, StrKey::OrthographicNear, orthographicNear);
        Read(data, StrKey::OrthographicFar, orthographicFar);
        camera.SetOrthographic(size, orthographicNear, orthographicFar);

        SceneCamera::ProjectionType projection = SceneCamera::ProjectionType::Orthographic;
        ReadName(data, StrKey::Projection, s_ProjectionNames, projection);
        camera.SetProjectionType(projection);
    }

    static void SaveSpriteRenderer(Entity entity, YAML::Node& data) {
        const auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        data[StrKey::Type] = s_RenderTypeNames.at(sprite.Type);
        data[StrKey::Hidden] = sprite.Hidden;
        data[StrKey::Color] = sprite.Color;

        bool animatorPicksPicture = entity.HasComponent<SpriteAnimatorComponent>();
        if (!animatorPicksPicture) {
            WriteLink(data, StrKey::Sprite, sprite.Sprite);
            if (sprite.Texture && !sprite.Sprite.GetID().IsValid())
                LOG_ERR("[Scene] The texture on %s isn't saved. Give it a Sprite instead\n", entity.GetName().c_str());
        }

        WriteLink(data, StrKey::Material, sprite.Material);
        data[StrKey::TilingFactor] = sprite.TilingFactor;
        data[StrKey::FlipX] = sprite.FlipX;
        data[StrKey::FlipY] = sprite.FlipY;

        data[StrKey::SortLayer] = sprite.SortLayer;
        data[StrKey::YSort] = sprite.YSort;
        data[StrKey::SortOffset] = sprite.SortOffset;
    }

    static void LoadSpriteRenderer(Entity entity, const YAML::Node& data) {
        auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        ReadName(data, StrKey::Type, s_RenderTypeNames, sprite.Type);
        Read(data, StrKey::Hidden, sprite.Hidden);
        Read(data, StrKey::Color, sprite.Color);

        Read(data, StrKey::Sprite, sprite.Sprite);
        Read(data, StrKey::Material, sprite.Material);
        Read(data, StrKey::TilingFactor, sprite.TilingFactor);
        Read(data, StrKey::FlipX, sprite.FlipX);
        Read(data, StrKey::FlipY, sprite.FlipY);

        Read(data, StrKey::SortLayer, sprite.SortLayer);
        Read(data, StrKey::YSort, sprite.YSort);
        Read(data, StrKey::SortOffset, sprite.SortOffset);
    }

    static void SaveMesh(Entity entity, YAML::Node& data) {
        WriteLink(data, StrKey::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void LoadMesh(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void SaveCollider(Entity entity, YAML::Node& data) {
        data = entity.GetComponent<ColliderComponent2D>().GetColliders();
    }

    static void LoadCollider(Entity entity, const YAML::Node& data) {
        for (const YAML::Node& saved : data)
            entity.GetComponent<ColliderComponent2D>().Add(saved.as<Collider2D>());
    }

    static void SaveSpriteCollider(Entity entity, YAML::Node& data) {
        data[StrKey::Enabled] = entity.GetComponent<SpriteColliderComponent>().Enabled;
    }

    static void LoadSpriteCollider(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::Enabled, entity.GetComponent<SpriteColliderComponent>().Enabled);
    }

    static void SaveTileMapCollider(Entity entity, YAML::Node& data) {
        data[StrKey::Enabled] = entity.GetComponent<TileMapColliderComponent>().Enabled;
    }

    static void LoadTileMapCollider(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::Enabled, entity.GetComponent<TileMapColliderComponent>().Enabled);
    }

    static void SaveMover(Entity entity, YAML::Node& data) {
        data[StrKey::Velocity] = entity.GetComponent<MoverComponent2D>().Velocity;
    }

    static void LoadMover(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::Velocity, entity.GetComponent<MoverComponent2D>().Velocity);
    }

    static void SaveAudioSource(Entity entity, YAML::Node& data) {
        const auto& component = entity.GetComponent<AudioSourceComponent>();
        const AudioSource& source = *component.Source;

        WriteLink(data, StrKey::Sound, source.GetSound());
        data[StrKey::PlayOnStart] = component.PlayOnStart;

        data[StrKey::Loop] = source.GetLoop();
        data[StrKey::Spatial] = source.GetSpatial();
        data[StrKey::Gain] = source.GetGain();
        data[StrKey::Pitch] = source.GetPitch();
    }

    static void LoadAudioSource(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<AudioSourceComponent>();
        Read(data, StrKey::PlayOnStart, component.PlayOnStart);

        AssetRef<Sound> sound;
        Read(data, StrKey::Sound, sound);

        bool loop = false, spatial = false;
        float gain = 1.0f, pitch = 1.0f;
        Read(data, StrKey::Loop, loop);
        Read(data, StrKey::Spatial, spatial);
        Read(data, StrKey::Gain, gain);
        Read(data, StrKey::Pitch, pitch);

        component.Source = AudioSource::Create(sound, spatial, loop, gain, pitch);
    }

    static void SaveAudioListener(Entity entity, YAML::Node& data) {
        data[StrKey::Active] = entity.GetComponent<AudioListenerComponent>().IsActiveListener;
    }

    static void LoadAudioListener(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::Active, entity.GetComponent<AudioListenerComponent>().IsActiveListener);
    }

    static void SaveSpriteAnimator(Entity entity, YAML::Node& data) {
        const Ref<AnimInstance>& animator = entity.GetComponent<SpriteAnimatorComponent>().Animator;
        if (!animator)
            return;

        WriteLink(data, StrKey::StateMachine, animator->GetStateMachine());
        data[StrKey::PlayRate] = animator->PlayRate;
        data[StrKey::Facing] = animator->GetFacingAngle();
    }

    static void LoadSpriteAnimator(Entity entity, const YAML::Node& data) {
        AssetRef<AnimStateMachine> stateMachine;
        Read(data, StrKey::StateMachine, stateMachine);
        Ref<AnimInstance> animator = CreateRef<AnimInstance>(stateMachine);

        float facing = animator->GetFacingAngle();
        Read(data, StrKey::Facing, facing);
        animator->SetFacingAngle(facing);
        Read(data, StrKey::PlayRate, animator->PlayRate);

        entity.GetComponent<SpriteAnimatorComponent>().Animator = animator;
    }

    static void SaveTileMap(Entity entity, YAML::Node& data) {
        WriteLink(data, StrKey::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void LoadTileMap(Entity entity, const YAML::Node& data) {
        Read(data, StrKey::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void SaveText(Entity entity, YAML::Node& data) {
        const auto& text = entity.GetComponent<TextComponent>();

        data[StrKey::Text] = text.Text;
        WriteLink(data, StrKey::Font, text.Font);
        data[StrKey::Align] = s_AlignNames.at(text.Align);

        data[StrKey::Size] = text.Size;
        data[StrKey::MaxWidth] = text.MaxWidth;

        data[StrKey::Color] = text.Color;
        data[StrKey::RichText] = text.RichText;

        data[StrKey::SortLayer] = text.SortLayer;
        data[StrKey::Hidden] = text.Hidden;
    }

    static void LoadText(Entity entity, const YAML::Node& data) {
        auto& text = entity.GetComponent<TextComponent>();

        Read(data, StrKey::Text, text.Text);
        Read(data, StrKey::Font, text.Font);
        ReadName(data, StrKey::Align, s_AlignNames, text.Align);

        Read(data, StrKey::Size, text.Size);
        Read(data, StrKey::MaxWidth, text.MaxWidth);

        Read(data, StrKey::Color, text.Color);
        Read(data, StrKey::RichText, text.RichText);

        Read(data, StrKey::SortLayer, text.SortLayer);
        Read(data, StrKey::Hidden, text.Hidden);
    }

    static void SaveScripts(Entity entity, YAML::Node& data) {
        for (const NativeScriptComponent::Slot& script : entity.GetComponent<NativeScriptComponent>().Scripts) {
            if (script.Name.empty())
                LOG_ERR("[Scene] A script on %s isn't saved. Register it before it is bound\n", entity.GetName().c_str());
            else
                data.push_back(script.Name);
        }
    }

    static void LoadScripts(Entity entity, const YAML::Node& data) {
        for (const YAML::Node& script : data) {
            std::string name = script.as<std::string>();
            if (!ScriptTypes::Find(name))
                LOG_ERR("[Scene] The script %s on %s isn't registered, so it doesn't run\n", name.c_str(), entity.GetName().c_str());

            entity.GetComponent<NativeScriptComponent>().Bind(name);
        }
    }

    void ComponentTypes::RegisterEngineTypes() {
        Register<TransformComponent>(StrKey::Transform, SaveTransform, LoadTransform);
        Register<CameraComponent>(StrKey::Camera, SaveCamera, LoadCamera);

        Register<SpriteRendererComponent>(StrKey::SpriteRenderer, SaveSpriteRenderer, LoadSpriteRenderer);
        Register<SpriteAnimatorComponent>(StrKey::SpriteAnimator, SaveSpriteAnimator, LoadSpriteAnimator);
        Register<TileMapComponent>(StrKey::TileMap, SaveTileMap, LoadTileMap);
        Register<TextComponent>(StrKey::Text, SaveText, LoadText);
        Register<MeshComponent>(StrKey::Mesh, SaveMesh, LoadMesh);

        Register<ColliderComponent2D>(StrKey::Collider2D, SaveCollider, LoadCollider);
        Register<SpriteColliderComponent>(StrKey::SpriteCollider, SaveSpriteCollider, LoadSpriteCollider);
        Register<TileMapColliderComponent>(StrKey::TileMapCollider, SaveTileMapCollider, LoadTileMapCollider);
        Register<MoverComponent2D>(StrKey::Mover2D, SaveMover, LoadMover);

        Register<AudioSourceComponent>(StrKey::AudioSource, SaveAudioSource, LoadAudioSource);
        Register<AudioListenerComponent>(StrKey::AudioListener, SaveAudioListener, LoadAudioListener);

        Register<NativeScriptComponent>(StrKey::Scripts, SaveScripts, LoadScripts);
    }
}
