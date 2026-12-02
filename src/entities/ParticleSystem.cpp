#include "entities/ParticleSystem.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "physics/PhysicsConstants.h"

namespace game {

    float ParticleSystem::randomRange(float minVal, float maxVal) {
        static std::mt19937 rng(42);
        std::uniform_real_distribution<float> dist(minVal, maxVal);
        return dist(rng);
    }

    void ParticleSystem::spawnSiltBurst(b2Vec2 hitPoint, float normalImpulse) {
        float strength = std::min(normalImpulse, 12.0f);
        int spawnCount = std::clamp(static_cast<int>(strength * 1.5f), 4, 18);

        for (int i = 0; i < spawnCount; ++i) {
            float angle = randomRange(kPi * 0.15f, kPi * 0.85f);
            float speed = randomRange(0.8f, 1.5f + strength * 0.35f);

            Particle p;
            p.pos = hitPoint + b2Vec2(randomRange(-0.15f, 0.15f), 0.05f);
            p.vel.Set(speed * std::cos(angle), speed * std::sin(angle));
            p.maxLife = randomRange(0.6f, 1.4f);
            p.life = p.maxLife;
            p.sizePx = randomRange(3.0f, 6.5f);
            p.r = 0.86f;
            p.g = 0.76f;
            p.b = 0.50f;

            particles_.push_back(p);
        }
    }

    void ParticleSystem::spawnRockShatter(b2Vec2 center, float halfWidth, float halfHeight) {
        constexpr int kDebrisCount = 26;
        for (int i = 0; i < kDebrisCount; ++i) {
            float angle = randomRange(0.0f, 2.0f * kPi);
            float speed = randomRange(1.5f, 5.5f);

            Particle p;
            p.pos = center + b2Vec2(randomRange(-halfWidth, halfWidth),
                                    randomRange(-halfHeight, halfHeight));
            p.vel.Set(speed * std::cos(angle), speed * std::sin(angle));
            p.maxLife = randomRange(0.7f, 1.5f);
            p.life = p.maxLife;
            p.sizePx = randomRange(5.0f, 10.0f);
            p.r = randomRange(0.22f, 0.35f);
            p.g = randomRange(0.45f, 0.62f);
            p.b = randomRange(0.30f, 0.42f);

            particles_.push_back(p);
        }
    }

    void ParticleSystem::update(float dt) {
        for (size_t i = 0; i < particles_.size();) {
            Particle& p = particles_[i];
            p.life -= dt;

            if (p.life <= 0.0f) {
                particles_[i] = particles_.back();
                particles_.pop_back();
                continue;
            }

            p.vel *= std::pow(0.08f, dt);
            p.vel.y -= 0.45f * dt;
            p.pos += dt * p.vel;
            ++i;
        }
    }

    void ParticleSystem::render(const gfx::Renderer& renderer, const Camera& camera) const {
        for (const Particle& p : particles_) {
            float lifeRatio = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
            float currentSize = p.sizePx * (0.4f + 0.6f * lifeRatio);

            renderer.drawBox(camera.metersToPixelsX(p.pos.x),
                             camera.metersToPixelsY(p.pos.y),
                             currentSize, currentSize, 0.0f, p.r, p.g, p.b);
        }
    }

}  // namespace game
