#include "ComponentTypes.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Transform        );
    Str( Camera           );

    Str( SpriteRenderer   );
    Str( SpriteAnimator   );
    Str( TileMap          );
    Str( Text             );
    Str( ScreenOverlay    );
    Str( Mesh             );

    Str( Collider2D       );
    Str( SpriteCollider   );
    Str( TileMapCollider  );
    Str( Mover2D          );

    Str( SoundPlayer      );
    Str( AudioListener    );

    Str( Scripts          );

    Str( EntryPoint       );
    Str( IsDefault        );
    Str( Persistent       );

    Str( Translation      );
    Str( Rotation         );
    Str( Scale            );
    Str( InheritScale     );

    Str( LineStart        );
    Str( LineEnd          );

    Str( Main             );
    Str( Projection       );
    Str( FixedAspectRatio );
    Str( RoundsToPixels   );

    Str( CameraFollow2D   );
    Str( Target           );
    Str( DeadZone         );
    Str( Smoothing        );
    Str( Bounds           );
    Str( JumpDistance     );
    Str( Min              );
    Str( Max              );

    Str( PerspectiveFOV   );
    Str( PerspectiveNear  );
    Str( PerspectiveFar   );

    Str( OrthographicSize );
    Str( OrthographicNear );
    Str( OrthographicFar  );

    Str( Type             );
    Str( Hidden           );
    Str( Color            );

    Str( Sprite           );
    Str( Material         );
    Str( TilingFactor     );
    Str( FlipX            );
    Str( FlipY            );

    Str( SortLayer        );
    Str( YSort            );
    Str( SortOffset       );

    Str( Velocity         );

    Str( StateMachine     );
    Str( PlayRate         );
    Str( Facing           );

    Str( Font             );
    Str( Align            );

    Str( Size             );
    Str( MaxWidth         );
    Str( RichText         );
    Str( PromptSize       );

    Str( Active           );
    Str( PlayOnStart      );
    Str( PlaysWhilePaused );

    Str( Sound            );
    Str( Loop             );
    Str( Spatial          );
    Str( Gain             );
    Str( Pitch            );

    Str( Enabled          );

    Str( Perspective      );
    Str( Orthographic     );

    Str( None             );
    Str( Line             );
    Str( Quad             );

    Str( Left             );
    Str( Center           );
    Str( Right            );

    static const EnumNames<SceneCamera::ProjectionType> s_ProjectionNames = {
        { SceneCamera::ProjectionType::Perspective,  Str::Perspective },
        { SceneCamera::ProjectionType::Orthographic, Str::Orthographic }
    };

    static const EnumNames<SpriteRendererComponent::RenderType> s_RenderTypeNames = {
        { SpriteRendererComponent::RenderType::NONE, Str::None },
        { SpriteRendererComponent::RenderType::LINE, Str::Line },
        { SpriteRendererComponent::RenderType::QUAD, Str::Quad }
    };

    static const EnumNames<TextAlign> s_AlignNames = {
        { TextAlign::Left,   Str::Left },
        { TextAlign::Center, Str::Center },
        { TextAlign::Right,  Str::Right }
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

        data[Str::Translation] = transform.Translation;
        data[Str::Rotation] = transform.Rotation;
        data[Str::Scale] = transform.Scale;
        data[Str::InheritScale] = transform.InheritScale;

        data[Str::LineStart] = transform.LineCoords[0];
        data[Str::LineEnd] = transform.LineCoords[1];
    }

    static void LoadTransform(Entity entity, const YAML::Node& data) {
        auto& transform = entity.GetComponent<TransformComponent>();

        Read(data, Str::Translation, transform.Translation);
        Read(data, Str::Rotation, transform.Rotation);
        Read(data, Str::Scale, transform.Scale);
        Read(data, Str::InheritScale, transform.InheritScale);

        Read(data, Str::LineStart, transform.LineCoords[0]);
        Read(data, Str::LineEnd, transform.LineCoords[1]);
    }

    static void SaveCamera(Entity entity, YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        data[Str::Main] = camera.WantsMainCamera() || entity.GetScene()->IsPrimaryCamera(entity);
        data[Str::Projection] = s_ProjectionNames.at(camera.GetProjectionType());
        data[Str::FixedAspectRatio] = component.FixedAspectRatio;
        data[Str::RoundsToPixels] = component.RoundsToPixels;

        data[Str::PerspectiveFOV] = camera.GetPerspectiveVerticalFOV();
        data[Str::PerspectiveNear] = camera.GetPerspectiveNearClip();
        data[Str::PerspectiveFar] = camera.GetPerspectiveFarClip();

        data[Str::OrthographicSize] = camera.GetOrthographicSize();
        data[Str::OrthographicNear] = camera.GetOrthographicNearClip();
        data[Str::OrthographicFar] = camera.GetOrthographicFarClip();
    }

    static void LoadCamera(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<CameraComponent>();
        SceneCamera& camera = component.Camera;

        bool main = camera.WantsMainCamera();
        Read(data, Str::Main, main);
        camera.WantsMainCamera(main);

        Read(data, Str::FixedAspectRatio, component.FixedAspectRatio);
        camera.SetFixedAspectRatio(component.FixedAspectRatio);
        Read(data, Str::RoundsToPixels, component.RoundsToPixels);

        float fov = camera.GetPerspectiveVerticalFOV(), perspectiveNear = camera.GetPerspectiveNearClip(), perspectiveFar = camera.GetPerspectiveFarClip();
        Read(data, Str::PerspectiveFOV, fov);
        Read(data, Str::PerspectiveNear, perspectiveNear);
        Read(data, Str::PerspectiveFar, perspectiveFar);
        camera.SetPerspective(fov, perspectiveNear, perspectiveFar);

        float size = camera.GetOrthographicSize(), orthographicNear = camera.GetOrthographicNearClip(), orthographicFar = camera.GetOrthographicFarClip();
        Read(data, Str::OrthographicSize, size);
        Read(data, Str::OrthographicNear, orthographicNear);
        Read(data, Str::OrthographicFar, orthographicFar);
        camera.SetOrthographic(size, orthographicNear, orthographicFar);

        SceneCamera::ProjectionType projection = SceneCamera::ProjectionType::Orthographic;
        ReadName(data, Str::Projection, s_ProjectionNames, projection);
        camera.SetProjectionType(projection);
    }

    static void SaveCameraFollow(Entity entity, YAML::Node& data) {
        const auto& follow = entity.GetComponent<CameraFollowComponent2D>();

        if (follow.Target.IsValid())
            data[Str::Target] = follow.Target.GetComponent<IdentityComponent>().ID.ToString();

        data[Str::DeadZone] = follow.DeadZone;
        data[Str::Smoothing] = follow.Smoothing;
        data[Str::JumpDistance] = follow.JumpDistance;

        if (follow.Bounds) {
            data[Str::Bounds][Str::Min] = follow.Bounds->Min;
            data[Str::Bounds][Str::Max] = follow.Bounds->Max;
        }
    }

    static void LoadCameraFollow(Entity entity, const YAML::Node& data) {
        auto& follow = entity.GetComponent<CameraFollowComponent2D>();

        if (data[Str::Target])
            follow.Target = entity.GetScene()->FindEntity(GUID::FromString(data[Str::Target].as<std::string>()));

        Read(data, Str::DeadZone, follow.DeadZone);
        Read(data, Str::Smoothing, follow.Smoothing);
        Read(data, Str::JumpDistance, follow.JumpDistance);

        if (const YAML::Node bounds = data[Str::Bounds])
            follow.Bounds = AABB2D { bounds[Str::Min].as<Vec2f>(), bounds[Str::Max].as<Vec2f>() };
    }

    static void SaveSpriteRenderer(Entity entity, YAML::Node& data) {
        const auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        data[Str::Type] = s_RenderTypeNames.at(sprite.Type);
        data[Str::Hidden] = sprite.Hidden;
        data[Str::Color] = sprite.Color;

        bool animatorPicksPicture = entity.HasComponent<SpriteAnimatorComponent>();
        if (!animatorPicksPicture) {
            WriteLink(data, Str::Sprite, sprite.Sprite);
            if (sprite.Texture && !sprite.Sprite.GetID().IsValid())
                LOG_ERR("[Scene] The texture on %s isn't saved. Give it a Sprite instead\n", entity.GetName().c_str());
        }

        WriteLink(data, Str::Material, sprite.Material);
        data[Str::TilingFactor] = sprite.TilingFactor;
        data[Str::FlipX] = sprite.FlipX;
        data[Str::FlipY] = sprite.FlipY;

        data[Str::SortLayer] = sprite.SortLayer;
        data[Str::YSort] = sprite.YSort;
        data[Str::SortOffset] = sprite.SortOffset;
    }

    static void LoadSpriteRenderer(Entity entity, const YAML::Node& data) {
        auto& sprite = entity.GetComponent<SpriteRendererComponent>();

        ReadName(data, Str::Type, s_RenderTypeNames, sprite.Type);
        Read(data, Str::Hidden, sprite.Hidden);
        Read(data, Str::Color, sprite.Color);

        Read(data, Str::Sprite, sprite.Sprite);
        Read(data, Str::Material, sprite.Material);
        Read(data, Str::TilingFactor, sprite.TilingFactor);
        Read(data, Str::FlipX, sprite.FlipX);
        Read(data, Str::FlipY, sprite.FlipY);

        Read(data, Str::SortLayer, sprite.SortLayer);
        Read(data, Str::YSort, sprite.YSort);
        Read(data, Str::SortOffset, sprite.SortOffset);
    }

    static void SaveMesh(Entity entity, YAML::Node& data) {
        WriteLink(data, Str::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void LoadMesh(Entity entity, const YAML::Node& data) {
        Read(data, Str::Mesh, entity.GetComponent<MeshComponent>().Mesh);
    }

    static void SaveCollider(Entity entity, YAML::Node& data) {
        data = entity.GetComponent<ColliderComponent2D>().GetColliders();
    }

    static void LoadCollider(Entity entity, const YAML::Node& data) {
        ColliderComponent2D loaded;
        for (const Collider2D& collider : data.as<std::vector<Collider2D>>())
            loaded.Add(collider);

        entity.GetComponent<ColliderComponent2D>() = loaded;
    }

    static void SaveSpriteCollider(Entity entity, YAML::Node& data) {
        data[Str::Enabled] = entity.GetComponent<SpriteColliderComponent>().Enabled;
    }

    static void LoadSpriteCollider(Entity entity, const YAML::Node& data) {
        Read(data, Str::Enabled, entity.GetComponent<SpriteColliderComponent>().Enabled);
    }

    static void SaveTileMapCollider(Entity entity, YAML::Node& data) {
        data[Str::Enabled] = entity.GetComponent<TileMapColliderComponent>().Enabled;
    }

    static void LoadTileMapCollider(Entity entity, const YAML::Node& data) {
        Read(data, Str::Enabled, entity.GetComponent<TileMapColliderComponent>().Enabled);
    }

    static void SaveMover(Entity entity, YAML::Node& data) {
        data[Str::Velocity] = entity.GetComponent<MoverComponent2D>().Velocity;
    }

    static void LoadMover(Entity entity, const YAML::Node& data) {
        Read(data, Str::Velocity, entity.GetComponent<MoverComponent2D>().Velocity);
    }

    static void SaveSoundPlayer(Entity entity, YAML::Node& data) {
        const auto& component = entity.GetComponent<SoundPlayerComponent>();
        const SoundPlayer& player = *component.Player;

        WriteLink(data, Str::Sound, player.GetSound());
        data[Str::PlayOnStart] = component.PlayOnStart;
        data[Str::PlaysWhilePaused] = component.PlaysWhilePaused;

        data[Str::Loop] = player.GetLoop();
        data[Str::Spatial] = player.GetSpatial();
        data[Str::Gain] = player.GetGain();
        data[Str::Pitch] = player.GetPitch();
    }

    static void LoadSoundPlayer(Entity entity, const YAML::Node& data) {
        auto& component = entity.GetComponent<SoundPlayerComponent>();
        Read(data, Str::PlayOnStart, component.PlayOnStart);
        Read(data, Str::PlaysWhilePaused, component.PlaysWhilePaused);

        AssetRef<Sound> sound;
        Read(data, Str::Sound, sound);

        bool loop = false, spatial = false;
        float gain = 1.0f, pitch = 1.0f;
        Read(data, Str::Loop, loop);
        Read(data, Str::Spatial, spatial);
        Read(data, Str::Gain, gain);
        Read(data, Str::Pitch, pitch);

        component.Player = SoundPlayer::Create(sound, spatial, loop, gain, pitch);
    }

    static void SaveAudioListener(Entity entity, YAML::Node& data) {
        data[Str::Active] = entity.GetComponent<AudioListenerComponent>().IsActiveListener;
    }

    static void LoadAudioListener(Entity entity, const YAML::Node& data) {
        Read(data, Str::Active, entity.GetComponent<AudioListenerComponent>().IsActiveListener);
    }

    static void SaveSpriteAnimator(Entity entity, YAML::Node& data) {
        const Ref<AnimInstance>& animator = entity.GetComponent<SpriteAnimatorComponent>().Animator;
        if (!animator)
            return;

        WriteLink(data, Str::StateMachine, animator->GetStateMachine());
        data[Str::PlayRate] = animator->PlayRate;
        data[Str::Facing] = animator->GetFacingAngle();
    }

    static void LoadSpriteAnimator(Entity entity, const YAML::Node& data) {
        AssetRef<AnimStateMachine> stateMachine;
        Read(data, Str::StateMachine, stateMachine);
        Ref<AnimInstance> animator = CreateRef<AnimInstance>(stateMachine);

        float facing = animator->GetFacingAngle();
        Read(data, Str::Facing, facing);
        animator->SetFacingAngle(facing);
        Read(data, Str::PlayRate, animator->PlayRate);

        entity.GetComponent<SpriteAnimatorComponent>().Animator = animator;
    }

    static void SaveTileMap(Entity entity, YAML::Node& data) {
        WriteLink(data, Str::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void LoadTileMap(Entity entity, const YAML::Node& data) {
        Read(data, Str::TileMap, entity.GetComponent<TileMapComponent>().Map);
    }

    static void SaveText(Entity entity, YAML::Node& data) {
        const auto& text = entity.GetComponent<TextComponent>();

        data[Str::Text] = text.Text;
        WriteLink(data, Str::Font, text.Font);
        data[Str::Align] = s_AlignNames.at(text.Align);

        data[Str::Size] = text.Size;
        data[Str::MaxWidth] = text.MaxWidth;

        data[Str::Color] = text.Color;
        data[Str::RichText] = text.RichText;
        data[Str::PromptSize] = text.PromptSize;

        data[Str::SortLayer] = text.SortLayer;
        data[Str::Hidden] = text.Hidden;
    }

    static void LoadText(Entity entity, const YAML::Node& data) {
        auto& text = entity.GetComponent<TextComponent>();

        Read(data, Str::Text, text.Text);
        Read(data, Str::Font, text.Font);
        ReadName(data, Str::Align, s_AlignNames, text.Align);

        Read(data, Str::Size, text.Size);
        Read(data, Str::MaxWidth, text.MaxWidth);

        Read(data, Str::Color, text.Color);
        Read(data, Str::RichText, text.RichText);
        Read(data, Str::PromptSize, text.PromptSize);

        Read(data, Str::SortLayer, text.SortLayer);
        Read(data, Str::Hidden, text.Hidden);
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

    static void SaveEntryPoint(Entity entity, YAML::Node& data) {
        data[Str::IsDefault] = entity.GetComponent<EntryPointComponent>().IsDefault;
    }

    static void LoadEntryPoint(Entity entity, const YAML::Node& data) {
        Read(data, Str::IsDefault, entity.GetComponent<EntryPointComponent>().IsDefault);
    }

    static void SavePersistent(Entity entity, YAML::Node& data) {
        entity.GetComponent<PersistentComponent>().Save(data);
    }

    static void LoadPersistent(Entity entity, const YAML::Node& data) {
        entity.GetComponent<PersistentComponent>().Load(data, entity.GetName());
    }

    void ComponentTypes::RegisterEngineTypes() {
        Register<TransformComponent>(Str::Transform, SaveTransform, LoadTransform);
        Register<CameraComponent>(Str::Camera, SaveCamera, LoadCamera);
        Register<CameraFollowComponent2D>(Str::CameraFollow2D, SaveCameraFollow, LoadCameraFollow);

        Register<SpriteRendererComponent>(Str::SpriteRenderer, SaveSpriteRenderer, LoadSpriteRenderer);
        Register<SpriteAnimatorComponent>(Str::SpriteAnimator, SaveSpriteAnimator, LoadSpriteAnimator);
        Register<TileMapComponent>(Str::TileMap, SaveTileMap, LoadTileMap);
        Register<TextComponent>(Str::Text, SaveText, LoadText);
        Register<ScreenOverlayComponent>(Str::ScreenOverlay);
        Register<MeshComponent>(Str::Mesh, SaveMesh, LoadMesh);

        Register<ColliderComponent2D>(Str::Collider2D, SaveCollider, LoadCollider);
        Register<SpriteColliderComponent>(Str::SpriteCollider, SaveSpriteCollider, LoadSpriteCollider);
        Register<TileMapColliderComponent>(Str::TileMapCollider, SaveTileMapCollider, LoadTileMapCollider);
        Register<MoverComponent2D>(Str::Mover2D, SaveMover, LoadMover);

        Register<SoundPlayerComponent>(Str::SoundPlayer, SaveSoundPlayer, LoadSoundPlayer);
        Register<AudioListenerComponent>(Str::AudioListener, SaveAudioListener, LoadAudioListener);

        Register<EntryPointComponent>(Str::EntryPoint, SaveEntryPoint, LoadEntryPoint);
        Register<PersistentComponent>(Str::Persistent, SavePersistent, LoadPersistent);

        Register<NativeScriptComponent>(Str::Scripts, SaveScripts, LoadScripts);
    }
}
