#include <follow_camera.h>

using namespace Nebula;

namespace FollowCamera {
    void Follow::OnUpdate(float ts) {
        Entity target = GetComponent<FollowTarget>().Target;
        if (!target.IsValid())
            return;

        Vec3f position = target.GetComponent<TransformComponent>().Translation;
        GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };
    }

    ECamera::ECamera(Nebula::Entity entity, Nebula::Entity target) : Entity(entity) {
        auto& camera = AddComponent<CameraComponent>();
        camera.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        camera.Camera.SetOrthographic(ViewHeight, -1.0f, 1.0f);

        AddComponent<FollowTarget>(target);
        AddComponent<NativeScriptComponent>().Bind<Follow>();
    }
}
