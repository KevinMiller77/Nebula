#include <exit.h>

#include <player.h>

using namespace Thane;

namespace Exit {
    void Leave::OnOverlapBegin(const Contact2D& contact) {
        if (contact.AlreadyInside || !contact.Other.Is<Player::EPlayer>())
            return;

        const auto& goal = GetComponent<Goal>();
        Scenes::Switch(goal.Scene, { .EntryPoint = goal.EntryPoint });
    }
}
