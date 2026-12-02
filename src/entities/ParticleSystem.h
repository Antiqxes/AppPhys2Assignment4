#pragma once

#include <box2d/b2_math.h>
#include <vector>

#include "graphics/Camera.h"
#include "graphics/Renderer.h"

namespace game {

    struct Particle {
        b2Vec2 pos{ 0.0f, 0.0f };
        b2Vec2 vel{ 0.0f, 0.0f };
        float life = 0.0f;
        float maxLife = 1.0f;
        float sizePx = 4.0f;
        float r = 0.86f;
        float g = 0.76f;
        float b = 0.50f;
    };

    class ParticleSystem {
    public:
        void spawnSiltBurst(b2Vec2 hitPoint, float normalImpulse);
        void spawnRockShatter(b2Vec2 center, float halfWidth, float halfHeight);
        void update(float dt);
        void render(const gfx::Renderer& renderer, const Camera& camera) const;

    private:
        static float randomRange(float minVal, float maxVal);
        std::vector<Particle> particles_;
    };

}  // namespace game
