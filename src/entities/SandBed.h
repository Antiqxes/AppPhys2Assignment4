#pragma once

#include <box2d/box2d.h>
#include <array>
#include <vector>

#include "graphics/Camera.h"
#include "graphics/Renderer.h"
#include "physics/PhysicsConstants.h"

namespace game {

    class SandBed {
    public:
        SandBed(b2World& world, float startX, float endX, float restY,
                float thickness = kDefaultSandThickness);

        void update();
        void render(const gfx::Renderer& renderer, const Camera& camera) const;

        std::array<b2Vec2, 4> getCoreCorners() const;

    private:
        b2Body* container_ = nullptr;
        std::vector<b2Body*> nodes_;
        float startX_ = 0.0f;
        float endX_ = 0.0f;
        float restY_ = kSandRestY;
        float floorY_ = kSandFloorY;
    };

}  // namespace game
