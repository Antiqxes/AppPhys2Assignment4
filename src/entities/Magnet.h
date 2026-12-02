#pragma once

#include <box2d/box2d.h>
#include <vector>

#include "core/input.h"
#include "graphics/Renderer.h"

namespace game {

    class Camera;

    class Magnet {
    public:
        Magnet(b2World& world, b2Vec2 startPos, uint16 categoryBits);

        void updateMovement(const gfx::InputState& input, const Camera& camera, float dt);
        void applyMagneticField(b2World& world, const gfx::InputState& input);
        void render(const gfx::Renderer& renderer, const Camera& camera, bool pullActive, float timeSeconds) const;

        void dockAt(b2Vec2 position, float pauseDuration);
        void releaseJointForBody(b2World& world, b2Body* targetBody);
        void syncFromBody();

        b2Body* body() const { return body_; }
        b2Vec2 position() const { return body_->GetPosition(); }
        b2Vec2 velocity() const { return vel_; }
        void setVelocity(b2Vec2 v) { vel_ = v; body_->SetLinearVelocity(v); }
        b2Vec2 aimDir() const { return aimDir_; }

    private:
        std::vector<b2Body*> findTargetsInCone(b2World& world) const;

        b2Body* body_ = nullptr;
        b2Vec2 pos_{ 0.0f, 0.0f };
        b2Vec2 vel_{ 0.0f, 0.0f };
        b2Vec2 acc_{ 0.0f, 0.0f };
        b2Vec2 aimDir_{ 1.0f, 0.0f };

        float dockPauseTimer_ = 0.0f;
        bool wasDockPaused_ = false;
        float repelPulseTimer_ = 0.0f;

        std::vector<b2Joint*> attachedJoints_;
    };

}  // namespace game
