#include <follow_camera.h>

using namespace Thane;

namespace FollowCamera {
    ECamera::ECamera(Thane::Entity entity, Thane::Entity target, const AABB2D& bounds) : Entity(entity) {
        auto& camera = AddComponent<CameraComponent>();
        camera.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        camera.Camera.SetOrthographic(ViewHeight, -1.0f, 1.0f);

        auto& follow = AddComponent<CameraFollowComponent2D>(target);
        follow.Smoothing = Smoothing;
        follow.Bounds = bounds;
    }
}
