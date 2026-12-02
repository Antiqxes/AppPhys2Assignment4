#include "physics/ContactListener.h"

#include "entities/ParticleSystem.h"
#include "physics/PhysicsConstants.h"

namespace game {

    SandContactListener::SandContactListener(ParticleSystem& particlesRef)
        : particles_(particlesRef) {}

    void SandContactListener::PostSolve(b2Contact* contact, const b2ContactImpulse* impulse) {
        b2Fixture* fixA = contact->GetFixtureA();
        b2Fixture* fixB = contact->GetFixtureB();

        uint16 catA = fixA->GetFilterData().categoryBits;
        uint16 catB = fixB->GetFilterData().categoryBits;

        if (catA != kCategorySand && catB != kCategorySand) {
            return;
        }

        float normalImpulse = (impulse->count > 0) ? impulse->normalImpulses[0] : 0.0f;
        if (normalImpulse < kSandParticleMinImpulse) {
            return;
        }

        b2WorldManifold worldManifold;
        contact->GetWorldManifold(&worldManifold);
        particles_.spawnSiltBurst(worldManifold.points[0], normalImpulse);
    }

}  // namespace game
