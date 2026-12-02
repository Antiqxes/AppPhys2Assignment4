#pragma once

#include <box2d/b2_math.h>
#include <random>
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
    };

    class ParticleSystem {
    public:
        ParticleSystem();

        void spawnSiltBurst(b2Vec2 hitPoint, float normalImpulse);
        void update(float dt);
        void render(const gfx::Renderer& renderer, const Camera& camera) const;

    private:
        float randomRange(float minVal, float maxVal);

        std::vector<Particle> particles_;
        std::mt19937 rng_;
    };

}  // namespace game
