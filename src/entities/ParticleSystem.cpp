#include "entities/ParticleSystem.h"

#include <algorithm>
#include <cmath>

#include "physics/PhysicsConstants.h"

namespace game {

    ParticleSystem::ParticleSystem()
        : rng_(42) {}

    float ParticleSystem::randomRange(float minVal, float maxVal) {
        std::uniform_real_distribution<float> dist(minVal, maxVal);
        return dist(rng_);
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

            b2Vec2 px = camera.metersToPixels(p.pos);
            renderer.drawBox(px.x, px.y, currentSize, currentSize, 0.0f, 0.86f, 0.76f, 0.50f);
        }
    }

}  // namespace game
