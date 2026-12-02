#pragma once

#include <box2d/box2d.h>
#include <vector>

#include "graphics/Camera.h"
#include "graphics/Renderer.h"

namespace game {

    class Magnet;

    struct CurrentParticle {
        float theta = 0.0f;
        float trackScale = 0.75f;
        float alpha = 0.7f;
    };

    class CurrentZone {
    public:
        CurrentZone(b2Vec2 center, float radiusX, float radiusY,
                    float flowSpeed, float grip, bool counterClockwise,
                    int particleCount = 28);

        void update(Magnet& magnet, const std::vector<b2Body*>& balls, float dt);
        void render(const gfx::Renderer& renderer, const Camera& camera) const;

    private:
        void applyToBody(b2Body* body, float dt) const;

        b2Vec2 center_{ 0.0f, 0.0f };
        float radiusX_ = 3.0f;
        float radiusY_ = 3.0f;
        float flowSpeed_ = 3.5f;
        float grip_ = 3.5f;
        bool counterClockwise_ = true;
        std::vector<CurrentParticle> streamParticles_;
    };

}  // namespace game
