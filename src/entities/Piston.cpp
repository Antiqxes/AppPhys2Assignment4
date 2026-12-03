#include "entities/Piston.h"

#include <algorithm>
#include <cmath>

#include "physics/PhysicsConstants.h"

namespace game {

    Piston::Piston(b2World& world,
                   b2Vec2 basePos,
                   b2Vec2 slideAxis,
                   float strokeLength,
                   float headHalfWidth,
                   float headHalfHeight,
                   float extendSpeed,
                   float retractSpeed,
                   float holdExtendedTime,
                   float holdRetractedTime,
                   float phaseOffset)
        : basePos_(basePos),
          slideDir_(slideAxis),
          strokeLength_(strokeLength),
          headHalfWidth_(headHalfWidth),
          headHalfHeight_(headHalfHeight),
          extendSpeed_(extendSpeed),
          retractSpeed_(retractSpeed),
          holdExtendedTime_(holdExtendedTime),
          holdRetractedTime_(holdRetractedTime) {
        if (slideDir_.LengthSquared() > 0.0001f) {
            slideDir_.Normalize();
        } else {
            slideDir_.Set(1.0f, 0.0f);
        }

        b2BodyDef bodyDef;
        bodyDef.type = b2_kinematicBody;
        bodyDef.position = basePos_;
        bodyDef.fixedRotation = true;
        headBody_ = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(headHalfWidth_, headHalfHeight_);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.friction = 0.6f;
        fixtureDef.restitution = 0.15f;
        fixtureDef.filter.categoryBits = kCategoryGround;
        headBody_->CreateFixture(&fixtureDef);

        // Advance initial phase so multiple pistons can alternate rhythmically
        float remaining = std::max(0.0f, phaseOffset);
        while (remaining > 0.0001f) {
            float step = std::min(remaining, 0.02f);
            update(step);
            remaining -= step;
        }
        headBody_->SetLinearVelocity(b2Vec2(0.0f, 0.0f));
    }

    void Piston::update(float dt) {
        if (dt <= 0.0f) return;

        b2Vec2 desiredVel(0.0f, 0.0f);

        switch (phase_) {
            case Phase::RetractedHold: {
                timer_ += dt;
                if (timer_ >= holdRetractedTime_) {
                    timer_ = 0.0f;
                    phase_ = Phase::Extending;
                }
                break;
            }
            case Phase::Extending: {
                float nextExt = currentExtension_ + extendSpeed_ * dt;
                if (nextExt >= strokeLength_) {
                    float actualDist = strokeLength_ - currentExtension_;
                    currentExtension_ = strokeLength_;
                    desiredVel = (actualDist / dt) * slideDir_;
                    phase_ = Phase::ExtendedHold;
                    timer_ = 0.0f;
                } else {
                    currentExtension_ = nextExt;
                    desiredVel = extendSpeed_ * slideDir_;
                }
                break;
            }
            case Phase::ExtendedHold: {
                timer_ += dt;
                if (timer_ >= holdExtendedTime_) {
                    timer_ = 0.0f;
                    phase_ = Phase::Retracting;
                }
                break;
            }
            case Phase::Retracting: {
                float nextExt = currentExtension_ - retractSpeed_ * dt;
                if (nextExt <= 0.0f) {
                    float actualDist = -currentExtension_;
                    currentExtension_ = 0.0f;
                    desiredVel = (actualDist / dt) * slideDir_;
                    phase_ = Phase::RetractedHold;
                    timer_ = 0.0f;
                } else {
                    currentExtension_ = nextExt;
                    desiredVel = -retractSpeed_ * slideDir_;
                }
                break;
            }
        }

        // Keep exact kinematic sync so dynamic bodies (magnet & trash) get cleanly pushed
        b2Vec2 targetPos = basePos_ + currentExtension_ * slideDir_;
        headBody_->SetTransform(targetPos, 0.0f);
        headBody_->SetLinearVelocity(desiredVel);
    }

    void Piston::render(const gfx::Renderer& renderer, const Camera& camera) const {
        b2Vec2 headPos = headBody_->GetPosition();

        // 1. Draw metallic hydraulic shaft connecting basePos_ to headPos
        b2Vec2 shaftVec = headPos - basePos_;
        if (shaftVec.LengthSquared() > 0.001f) {
            b2Vec2 basePx = camera.metersToPixels(basePos_);
            b2Vec2 headPx = camera.metersToPixels(headPos);
            float shaftThicknessPx = std::min(headHalfWidth_, headHalfHeight_) * 0.75f * kPixelsPerMeter;
            renderer.drawLinePx(basePx.x, basePx.y, headPx.x, headPx.y,
                                std::max(6.0f, shaftThicknessPx), 0.42f, 0.46f, 0.52f);
        }

        // 2. Draw piston base housing block
        b2Vec2 basePx = camera.metersToPixels(basePos_);
        renderer.drawBox(basePx.x, basePx.y,
                         headHalfWidth_ * 1.4f * kPixelsPerMeter,
                         headHalfHeight_ * 1.4f * kPixelsPerMeter,
                         0.0f, 0.20f, 0.22f, 0.26f);

        // 3. Draw heavy industrial piston pusher head (amber-steel warning tint)
        b2Vec2 headPx = camera.metersToPixels(headPos);
        float r = (phase_ == Phase::Extending) ? 0.88f : 0.62f;
        float g = (phase_ == Phase::Extending) ? 0.58f : 0.46f;
        float b = (phase_ == Phase::Extending) ? 0.22f : 0.26f;

        renderer.drawBox(headPx.x, headPx.y,
                         headHalfWidth_ * 2.0f * kPixelsPerMeter,
                         headHalfHeight_ * 2.0f * kPixelsPerMeter,
                         0.0f, r, g, b);
    }

}  // namespace game
