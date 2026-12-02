#include "entities/Magnet.h"

#include <algorithm>
#include <cmath>

#include "graphics/Camera.h"
#include "physics/PhysicsConstants.h"

namespace {
    class MagnetConeRayCallback : public b2RayCastCallback {
    public:
        b2Body* hitMagneticBody = nullptr;
        float closestFraction = 1.0f;

        float ReportFixture(b2Fixture* fixture, const b2Vec2&, const b2Vec2&, float fraction) override {
            if (fixture->IsSensor()) return -1.0f;

            b2Body* body = fixture->GetBody();
            uint16 category = fixture->GetFilterData().categoryBits;

            if (category == game::kCategoryGround) {
                hitMagneticBody = nullptr;
                closestFraction = fraction;
                return fraction;
            }

            auto* data = reinterpret_cast<game::BodyData*>(body->GetUserData().pointer);
            if (data && data->isMagnetic) {
                hitMagneticBody = body;
                closestFraction = fraction;
                return fraction;
            }

            return -1.0f;
        }
    };
}  // namespace

namespace game {

    Magnet::Magnet(b2World& world, b2Vec2 startPos, uint16 categoryBits)
        : pos_(startPos) {
        b2BodyDef bodyDef;
        bodyDef.type = b2_dynamicBody;
        bodyDef.position = startPos;
        bodyDef.gravityScale = 0.0f;
        bodyDef.fixedRotation = false;
        bodyDef.angularDamping = 10.0f;
        bodyDef.bullet = true;
        body_ = world.CreateBody(&bodyDef);

        b2CircleShape shape;
        shape.m_radius = kMagnetRadius;

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.density = 5.0f;
        fixtureDef.friction = 0.2f;
        fixtureDef.filter.categoryBits = categoryBits;
        body_->CreateFixture(&fixtureDef);
    }

    void Magnet::updateMovement(const gfx::InputState& input, const Camera& camera, float dt) {
        b2Vec2 mouseWorldPos = camera.pixelsToMeters(input.mousePixelPos);
        b2Vec2 toMouse = mouseWorldPos - body_->GetPosition();
        if (toMouse.LengthSquared() > 0.0001f) {
            toMouse.Normalize();
            aimDir_ = toMouse;
        }

        if (repelPulseTimer_ > 0.0f) {
            repelPulseTimer_ = std::max(0.0f, repelPulseTimer_ - dt);
        }

        float targetAngle = std::atan2(aimDir_.y, aimDir_.x);
        float angleDiff = targetAngle - body_->GetAngle();
        while (angleDiff > kPi) angleDiff -= 2.0f * kPi;
        while (angleDiff < -kPi) angleDiff += 2.0f * kPi;

        constexpr float kMaxTurnSpeed = 18.0f;
        body_->SetAngularVelocity(std::clamp(angleDiff / dt, -kMaxTurnSpeed, kMaxTurnSpeed));

        if (dockPauseTimer_ > 0.0f) {
            dockPauseTimer_ = std::max(0.0f, dockPauseTimer_ - dt);
            wasDockPaused_ = true;
            vel_.SetZero();
            acc_.SetZero();
            body_->SetLinearVelocity(b2Vec2(0.0f, 0.0f));
            return;
        }

        if (wasDockPaused_) {
            wasDockPaused_ = false;
            vel_.Set(0.0f, -12.0f);
            body_->SetLinearVelocity(vel_);
        }

        vel_ = body_->GetLinearVelocity();
        b2Vec2 halfVel = vel_ + 0.5f * dt * acc_;
        pos_ += dt * halfVel;

        b2Vec2 newAcc = (kMagnetAccel * input.move) + (-kMagnetDrag * halfVel);
        vel_ = halfVel + 0.5f * dt * newAcc;
        acc_ = newAcc;

        float speed = vel_.Length();
        if (input.move.LengthSquared() > 0.0f && speed > kMagnetMaxSpeed) {
            vel_ *= (kMagnetMaxSpeed / speed);
        }

        body_->SetLinearVelocity(vel_);
    }

    std::vector<b2Body*> Magnet::findTargetsInCone(b2World& world) const {
        std::vector<b2Body*> targets;
        b2Vec2 origin = body_->GetPosition();
        float baseAngle = std::atan2(aimDir_.y, aimDir_.x);

        for (int i = 0; i < kMagnetRayCount; ++i) {
            float t = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(kMagnetRayCount - 1);
            float rayAngle = baseAngle + t * kMagnetConeHalfAngleRad;

            b2Vec2 endPoint(origin.x + kMagnetPullRadius * std::cos(rayAngle),
                            origin.y + kMagnetPullRadius * std::sin(rayAngle));

            MagnetConeRayCallback callback;
            world.RayCast(&callback, origin, endPoint);

            if (callback.hitMagneticBody != nullptr) {
                if (std::find(targets.begin(), targets.end(), callback.hitMagneticBody) == targets.end()) {
                    targets.push_back(callback.hitMagneticBody);
                }
            }
        }
        return targets;
    }

    void Magnet::applyMagneticField(b2World& world, const gfx::InputState& input) {
        b2Vec2 magnetPos = body_->GetPosition();

        if (input.repelTriggered) {
            repelPulseTimer_ = kRepelPulseDuration;
            if (!attachedJoints_.empty()) {
                for (b2Joint* joint : attachedJoints_) {
                    b2Body* heldBody = joint->GetBodyB();
                    world.DestroyJoint(joint);

                    b2Vec2 launchPos = magnetPos + (kMagnetRadius + kBallRadius + 0.05f) * aimDir_;
                    heldBody->SetTransform(launchPos, heldBody->GetAngle());
                    heldBody->SetLinearVelocity(vel_);
                    heldBody->ApplyLinearImpulseToCenter(kMagnetPuntImpulse * aimDir_, true);
                }
                attachedJoints_.clear();
                return;
            }

            for (b2Body* target : findTargetsInCone(world)) {
                float dist = (target->GetPosition() - magnetPos).Length();
                float falloff = std::max(0.0f, 1.0f - (dist / kMagnetPullRadius));
                target->ApplyLinearImpulseToCenter((kMagnetPuntImpulse * falloff) * aimDir_, true);
            }
            return;
        }

        if (!input.pullActive) {
            for (b2Joint* joint : attachedJoints_) {
                world.DestroyJoint(joint);
            }
            attachedJoints_.clear();
            return;
        }

        for (b2Body* target : findTargetsInCone(world)) {
            bool alreadyAttached = std::any_of(attachedJoints_.begin(), attachedJoints_.end(),
                                               [target](b2Joint* j) { return j->GetBodyB() == target; });
            if (alreadyAttached) continue;

            b2Vec2 targetPos = target->GetPosition();
            b2Vec2 toMagnet = magnetPos - targetPos;
            float dist = toMagnet.Length();

            if (dist <= kMagnetSnapDist) {
                b2WeldJointDef weldDef;
                weldDef.Initialize(body_, target, targetPos);
                weldDef.collideConnected = false;
                attachedJoints_.push_back(world.CreateJoint(&weldDef));
                continue;
            }

            if (dist > 0.001f) {
                toMagnet.Normalize();
                float falloff = std::max(0.0f, 1.0f - (dist / kMagnetPullRadius));
                target->ApplyForceToCenter((kMagnetPullStrength * falloff) * toMagnet, true);
            }
        }
    }

    void Magnet::dockAt(b2Vec2 position, float pauseDuration) {
        body_->SetTransform(position, body_->GetAngle());
        body_->SetLinearVelocity(b2Vec2(0.0f, 0.0f));
        pos_ = position;
        vel_.SetZero();
        acc_.SetZero();
        dockPauseTimer_ = pauseDuration;
    }

    void Magnet::releaseJointForBody(b2World& world, b2Body* targetBody) {
        for (auto it = attachedJoints_.begin(); it != attachedJoints_.end();) {
            if ((*it)->GetBodyB() == targetBody) {
                world.DestroyJoint(*it);
                it = attachedJoints_.erase(it);
            } else {
                ++it;
            }
        }
    }

    void Magnet::syncFromBody() {
        pos_ = body_->GetPosition();
        vel_ = body_->GetLinearVelocity();
    }

    void Magnet::render(const gfx::Renderer& renderer, const Camera& camera,
                        bool pullActive, float timeSeconds) const {
        b2Vec2 origin = body_->GetPosition();
        float baseAngle = std::atan2(aimDir_.y, aimDir_.x);
        float leftAngle = baseAngle + kMagnetConeHalfAngleRad;
        float rightAngle = baseAngle - kMagnetConeHalfAngleRad;
        constexpr int kArcSegments = 10;

        auto drawWorldLine = [&](b2Vec2 a, b2Vec2 b, float r, float g, float bl) {
            b2Vec2 pa = camera.metersToPixels(a);
            b2Vec2 pb = camera.metersToPixels(b);
            renderer.drawLinePx(pa.x, pa.y, pb.x, pb.y, kLineThickness, r, g, bl);
        };

        if (repelPulseTimer_ > 0.0f) {
            float progress = 1.0f - (repelPulseTimer_ / kRepelPulseDuration);
            float shockRadius = kMagnetRadius + progress * (kMagnetPullRadius - kMagnetRadius);

            for (int i = 0; i < kArcSegments; ++i) {
                float a1 = rightAngle + (static_cast<float>(i) / kArcSegments) * (leftAngle - rightAngle);
                float a2 = rightAngle + (static_cast<float>(i + 1) / kArcSegments) * (leftAngle - rightAngle);
                drawWorldLine(
                    { origin.x + shockRadius * std::cos(a1), origin.y + shockRadius * std::sin(a1) },
                    { origin.x + shockRadius * std::cos(a2), origin.y + shockRadius * std::sin(a2) },
                    0.55f, 0.92f, 1.00f);
            }
        }

        if (!pullActive) {
            if (repelPulseTimer_ <= 0.0f) {
                drawWorldLine(origin, origin + 1.0f * aimDir_, 0.35f, 0.65f, 0.90f);
            }
        } else {
            drawWorldLine(origin, { origin.x + kMagnetPullRadius * std::cos(leftAngle),
                                    origin.y + kMagnetPullRadius * std::sin(leftAngle) }, 0.15f, 0.40f, 0.65f);
            drawWorldLine(origin, { origin.x + kMagnetPullRadius * std::cos(rightAngle),
                                    origin.y + kMagnetPullRadius * std::sin(rightAngle) }, 0.15f, 0.40f, 0.65f);

            constexpr int kWaveCount = 4;
            constexpr float kPulseSpeed = 1.6f;
            float t = timeSeconds * kPulseSpeed;

            for (int w = 0; w < kWaveCount; ++w) {
                float phase = std::fmod(t + static_cast<float>(w) / kWaveCount, 1.0f);
                float waveRadius = kMagnetPullRadius - phase * (kMagnetPullRadius - kMagnetRadius);
                float intensity = std::sin(phase * kPi);

                for (int i = 0; i < kArcSegments; ++i) {
                    float a1 = rightAngle + (static_cast<float>(i) / kArcSegments) * (leftAngle - rightAngle);
                    float a2 = rightAngle + (static_cast<float>(i + 1) / kArcSegments) * (leftAngle - rightAngle);
                    drawWorldLine(
                        { origin.x + waveRadius * std::cos(a1), origin.y + waveRadius * std::sin(a1) },
                        { origin.x + waveRadius * std::cos(a2), origin.y + waveRadius * std::sin(a2) },
                        0.15f + 0.25f * intensity, 0.50f + 0.40f * intensity, 0.85f + 0.15f * intensity);
                }
            }
        }

        b2Vec2 magPx = camera.metersToPixels(origin);
        renderer.drawCirclePx(magPx.x, magPx.y, kMagnetRadius * kPixelsPerMeter, 0.3f, 0.7f, 1.0f);
    }

}  // namespace game
