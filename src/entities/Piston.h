#pragma once

#include <box2d/box2d.h>
#include "graphics/Camera.h"
#include "graphics/Renderer.h"

namespace game {

    class Piston {
    public:
        Piston(b2World& world,
               b2Vec2 basePos,
               b2Vec2 slideAxis,
               float strokeLength,
               float headHalfWidth,
               float headHalfHeight,
               float extendSpeed = 10.0f,
               float retractSpeed = 3.0f,
               float holdExtendedTime = 0.45f,
               float holdRetractedTime = 1.1f,
               float phaseOffset = 0.0f);

        void update(float dt);
        void render(const gfx::Renderer& renderer, const Camera& camera) const;

        b2Body* headBody() const { return headBody_; }
        float headHalfWidth() const { return headHalfWidth_; }
        float headHalfHeight() const { return headHalfHeight_; }

    private:
        enum class Phase {
            RetractedHold,
            Extending,
            ExtendedHold,
            Retracting
        };

        b2Body* headBody_ = nullptr;
        b2Vec2 basePos_{ 0.0f, 0.0f };
        b2Vec2 slideDir_{ 1.0f, 0.0f };
        float strokeLength_ = 3.0f;
        float headHalfWidth_ = 0.7f;
        float headHalfHeight_ = 0.4f;

        float extendSpeed_ = 10.0f;
        float retractSpeed_ = 3.0f;
        float holdExtendedTime_ = 0.45f;
        float holdRetractedTime_ = 1.1f;

        Phase phase_ = Phase::RetractedHold;
        float timer_ = 0.0f;
        float currentExtension_ = 0.0f;
    };

}  // namespace game
