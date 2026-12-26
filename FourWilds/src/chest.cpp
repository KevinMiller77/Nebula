#include <chest.h>

using namespace Thane;

namespace Chest {
    static constexpr char s_OpenSprite[] = "Open Chest";

    void Lid::Open() {
        GetComponent<SpriteRendererComponent>().Sprite = AssetManager::Load<Sprite>(s_OpenSprite);
    }
}
