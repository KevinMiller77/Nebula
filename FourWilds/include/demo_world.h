#pragma once

#include <string>

#include <fourwilds_common.h>

namespace Demo {
    Str( Field  );
    Str( Cave   );

    Str( Hero   );
    Str( Friend );
    Str( Chest  );
    Str( Key    );
    Str( Barrel );
    Str( Gate   );

    namespace SpriteNames {
        constexpr char OpenChest[]  = "Open Chest";
        constexpr char RedPotion[]  = "Red Potion";
        constexpr char BluePotion[] = "Blue Potion";
        constexpr char OpenGate[]   = "Open Gate";
    }

    inline const Thane::Vec2f CarriedPlace = { 0.0f, 1.45f };
    inline const Thane::Vec2f InChestPlace = { 0.0f, 0.45f };
    inline const Thane::Vec2f FieldDoor = { 18.3f, 6.0f };
    inline const Thane::Vec2f CaveDoor = { 1.7f, 6.0f };

    struct Hits {
        int Left = 3;

        Fields( Left );
    };

    Thane::Entity FindByName(const std::string& name);
    Thane::Entity FindPersistent(const std::string& name);
    Thane::Entity FindCarried(const std::string& name);
    size_t CountCalled(const std::string& name);

    std::string GetIDText(Thane::Entity entity);
    Thane::Vec2f GetPlace(Thane::Entity entity);

    void Place(Thane::Entity entity, const Thane::Vec2f& place);
    void PutInto(Thane::Entity entity, Thane::Entity parent, const Thane::Vec2f& place);
    void ShowSprite(Thane::Entity entity, const std::string& sprite);

    Thane::Entity AddThing(Thane::Scene& scene, const std::string& name, const std::string& sprite, const Thane::Vec2f& place);

    void BuildField(Thane::Scene& scene);
    void BuildCave(Thane::Scene& scene);
}
