#include "physics/ContactListener.h"

#include "physics/PhysicsConstants.h"
#include "world/LevelBuilder.h"

namespace game {

    SandContactListener::SandContactListener(ParticleSystem& particlesRef)
        : particles_(particlesRef) {}

    void SandContactListener::PostSolve(b2Contact* contact, const b2ContactImpulse* impulse) {
        b2Fixture* fixA = contact->GetFixtureA();
        b2Fixture* fixB = contact->GetFixtureB();

        uint16 catA = fixA->GetFilterData().categoryBits;
        uint16 catB = fixB->GetFilterData().categoryBits;

        float normalImpulse = (impulse->count > 0) ? impulse->normalImpulses[0] : 0.0f;

        // 1. Sand silt splash on impact
        if (catA == kCategorySand || catB == kCategorySand) {
            if (normalImpulse >= kSandParticleMinImpulse) {
                b2WorldManifold worldManifold;
                contact->GetWorldManifold(&worldManifold);
                particles_.spawnSiltBurst(worldManifold.points[0], normalImpulse);
            }
            return;
        }

        // 2. Destructible rock wall shattered by high-speed magnetic trash (Repel shot)
        b2Fixture* ballFix = nullptr;
        b2Fixture* groundFix = nullptr;
        if (catA == kCategoryBall && catB == kCategoryGround) {
            ballFix = fixA;
            groundFix = fixB;
        } else if (catB == kCategoryBall && catA == kCategoryGround) {
            ballFix = fixB;
            groundFix = fixA;
        }

        if (ballFix && groundFix) {
            auto* ballData = reinterpret_cast<BodyData*>(ballFix->GetBody()->GetUserData().pointer);
            auto* rock = reinterpret_cast<RockBox*>(groundFix->GetBody()->GetUserData().pointer);

            // Minimum impulse required so gentle bumps don't break walls, but a Repel punt shatters them
            constexpr float kBreakWallMinImpulse = 2.2f;
            if (ballData && ballData->isMagnetic && rock && rock->isDestructible && !rock->destroyed) {
                if (normalImpulse >= kBreakWallMinImpulse) {
                    rock->destroyed = true;
                }
            }
        }
    }

}  // namespace game
