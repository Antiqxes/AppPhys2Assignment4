#include "entities/CurrentZone.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "entities/Magnet.h"
#include "physics/PhysicsConstants.h"

namespace {
    float randomRange(float minVal, float maxVal) {
        static std::mt19937 rng(42);
        std::uniform_real_distribution<float> dist(minVal, maxVal);
        return dist(rng);
    }
}  // namespace

namespace game {

    CurrentZone::CurrentZone(b2Vec2 center, float radiusX, float radiusY,
                             float flowSpeed, float grip, bool counterClockwise,
                             int particleCount)
        : center_(center),
          radiusX_(radiusX),
          radiusY_(radiusY),
          flowSpeed_(flowSpeed),
          grip_(grip),
          counterClockwise_(counterClockwise) {
        streamParticles_.reserve(particleCount);
        for (int i = 0; i < particleCount; ++i) {
            CurrentParticle p;
            p.theta = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(particleCount) + randomRange(-0.1f, 0.1f);
            p.trackScale = randomRange(0.55f, 0.95f);
            p.alpha = randomRange(0.45f, 0.95f);
            streamParticles_.push_back(p);
        }
    }

    void CurrentZone::applyToBody(b2Body* body, float dt) const {
        if (!body || body->GetType() != b2_dynamicBody) return;

        b2Vec2 rel = body->GetPosition() - center_;
        float nx = rel.x / radiusX_;
        float ny = rel.y / radiusY_;
        float normDist = std::sqrt(nx * nx + ny * ny);

        if (normDist > 1.0f || normDist < 0.001f) return;

        b2Vec2 tangent(-ny * radiusX_, nx * radiusY_);
        if (!counterClockwise_) {
            tangent = -tangent;
        }
        tangent.Normalize();

        b2Vec2 radialOut(nx / radiusX_, ny / radiusY_);
        radialOut.Normalize();
        float trackOffset = normDist - 0.75f;
        b2Vec2 radialCorrection = -std::clamp(trackOffset * 2.0f, -0.6f, 0.6f) * radialOut;

        b2Vec2 desiredFlowVel = flowSpeed_ * (tangent + radialCorrection);

        b2Vec2 currentVel = body->GetLinearVelocity();
        float blend = 1.0f - std::exp(-grip_ * dt);
        b2Vec2 newVel = currentVel + blend * (desiredFlowVel - currentVel);
        body->SetLinearVelocity(newVel);
    }

    void CurrentZone::update(Magnet& magnet, const std::vector<b2Body*>& balls, float dt) {
        applyToBody(magnet.body(), dt);
        for (b2Body* ball : balls) {
            applyToBody(ball, dt);
        }

        float avgRadius = 0.5f * (radiusX_ + radiusY_);
        float angularSpeed = flowSpeed_ / std::max(avgRadius, 0.5f);
        float dirSign = counterClockwise_ ? 1.0f : -1.0f;

        for (CurrentParticle& p : streamParticles_) {
            p.theta += dirSign * angularSpeed * dt;
            if (p.theta > 2.0f * kPi) p.theta -= 2.0f * kPi;
            if (p.theta < 0.0f) p.theta += 2.0f * kPi;
        }

        magnet.syncFromBody();
    }

    void CurrentZone::render(const gfx::Renderer& renderer, const Camera& camera) const {
        float dirSign = counterClockwise_ ? 1.0f : -1.0f;
        float avgRadius = 0.5f * (radiusX_ + radiusY_);
        float streakArc = (0.45f / std::max(avgRadius, 0.5f)) * dirSign;

        for (const CurrentParticle& p : streamParticles_) {
            float rx = radiusX_ * p.trackScale;
            float ry = radiusY_ * p.trackScale;

            float tailTheta = p.theta - streakArc;
            b2Vec2 tailPos(center_.x + rx * std::cos(tailTheta),
                           center_.y + ry * std::sin(tailTheta));
            b2Vec2 headPos(center_.x + rx * std::cos(p.theta),
                           center_.y + ry * std::sin(p.theta));

            b2Vec2 tailPx = camera.metersToPixels(tailPos);
            b2Vec2 headPx = camera.metersToPixels(headPos);

            renderer.drawLinePx(tailPx.x, tailPx.y, headPx.x, headPx.y, kLineThickness,
                                0.45f * p.alpha, 0.80f * p.alpha, 0.95f * p.alpha);
        }
    }

}  // namespace game
