#pragma once

#include <box2d/box2d.h>
#include <vector>

#include "entities/FishingLine.h"
#include "graphics/Camera.h"
#include "graphics/Renderer.h"

namespace game {

    class Magnet;

    class Checkpoint {
    public:
        Checkpoint() = default;
        Checkpoint(b2World& world, b2Vec2 zonePos);

        void update(b2World& world, std::vector<b2Body*>& balls,
                    Magnet& magnet, std::vector<FishingLine>& fishingLines);

        void render(const gfx::Renderer& renderer, const Camera& camera) const;

        b2Vec2 position() const { return pos_; }
        bool unlocked() const { return unlocked_; }
        const FishingLine& nextLine() const { return nextLine_; }

    private:
        b2Body* sensorBody_ = nullptr;
        b2Vec2 pos_{ 0.0f, 0.0f };
        int depositedCount_ = 0;
        bool unlocked_ = false;
        FishingLine nextLine_;
    };

}  // namespace game
