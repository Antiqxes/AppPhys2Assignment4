#pragma once

#include <box2d/box2d.h>

namespace game {

    class ParticleSystem;

    class SandContactListener : public b2ContactListener {
    public:
        explicit SandContactListener(ParticleSystem& particlesRef);

        void PostSolve(b2Contact* contact, const b2ContactImpulse* impulse) override;

    private:
        ParticleSystem& particles_;
    };

}  // namespace game
