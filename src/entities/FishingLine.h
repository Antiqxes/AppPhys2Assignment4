#pragma once

#include <box2d/box2d.h>
#include <vector>

#include "graphics/Camera.h"
#include "graphics/Renderer.h"

namespace game {

    class FishingLine {
    public:
        FishingLine() = default;
        FishingLine(b2World& world, b2Vec2 anchorPos, b2Body* targetBody);

        void attachTip(b2World& world, b2Body* targetBody);
        void detachTip(b2World& world);
        void setFrozen(bool frozen);
        void destroy(b2World& world);

        void render(const gfx::Renderer& renderer, const Camera& camera) const;

        b2Body* anchor() const { return anchor_; }

    private:
        b2Body* anchor_ = nullptr;
        std::vector<b2Body*> segments_;
        b2RevoluteJoint* tipJoint_ = nullptr;
        b2Vec2 tipAnchorLocal_{ 0.0f, 0.0f };
        b2DistanceJoint* tensionJoint_ = nullptr;
        b2Body* attachedBody_ = nullptr;
    };

}  // namespace game
