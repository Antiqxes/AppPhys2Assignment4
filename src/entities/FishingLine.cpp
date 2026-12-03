#include "entities/FishingLine.h"

#include <algorithm>
#include <cmath>

#include "physics/PhysicsConstants.h"

namespace game {

    FishingLine::FishingLine(b2World& world, b2Vec2 anchorPos, b2Body* targetBody) {
        b2BodyDef anchorDef;
        anchorDef.position = anchorPos;
        anchor_ = world.CreateBody(&anchorDef);

        b2PolygonShape segShape;
        segShape.SetAsBox(kLineSegmentHalfThick, kLineSegmentHalfLen);

        b2FixtureDef segFixture;
        segFixture.shape = &segShape;
        segFixture.density = 0.5f;
        segFixture.friction = 0.3f;
        segFixture.filter.categoryBits = kCategoryLine;
        segFixture.filter.maskBits = kCategoryGround | kCategorySand;

        b2Body* prevBody = anchor_;
        b2Vec2 prevAnchorLocal(0.0f, 0.0f);

        float segFullLen = kLineSegmentHalfLen * 2.0f;
        float currentAngle = 0.0f;
        b2Vec2 prevJointWorld = anchorPos;

        for (int i = 0; i < kLineSegments; ++i) {
            float coilRadius = 0.25f + (0.60f * static_cast<float>(i) / static_cast<float>(kLineSegments));
            float dTheta = segFullLen / std::max(coilRadius, 0.25f);
            currentAngle += dTheta;

            b2Vec2 nextJointWorld(anchorPos.x + coilRadius * std::cos(currentAngle),
                                  anchorPos.y + coilRadius * std::sin(currentAngle));

            b2Vec2 segVec = nextJointWorld - prevJointWorld;
            b2Vec2 segCenter = prevJointWorld + 0.5f * segVec;
            float segAngle = std::atan2(segVec.y, segVec.x) + (kPi * 0.5f);

            b2BodyDef segDef;
            segDef.type = b2_dynamicBody;
            segDef.position = segCenter;
            segDef.angle = segAngle;
            segDef.linearDamping = 2.0f;
            segDef.angularDamping = kWaterAngularDamping;
            segDef.gravityScale = 0.05f;
            segDef.bullet = true;

            b2Body* segment = world.CreateBody(&segDef);
            segment->CreateFixture(&segFixture);
            segments_.push_back(segment);

            b2RevoluteJointDef revDef;
            revDef.bodyA = prevBody;
            revDef.bodyB = segment;
            revDef.localAnchorA = prevAnchorLocal;
            revDef.localAnchorB.Set(0.0f, kLineSegmentHalfLen);
            revDef.collideConnected = false;
            world.CreateJoint(&revDef);

            prevBody = segment;
            prevAnchorLocal.Set(0.0f, -kLineSegmentHalfLen);
            prevJointWorld = nextJointWorld;
        }

        tipAnchorLocal_ = prevAnchorLocal;

        if (targetBody != nullptr) {
            attachTip(world, targetBody);
        }
    }

    void FishingLine::attachTip(b2World& world, b2Body* targetBody) {
        if (segments_.empty() || !targetBody) return;

        b2Body* lastSeg = segments_.back();

        b2RevoluteJointDef tipRevDef;
        tipRevDef.bodyA = lastSeg;
        tipRevDef.bodyB = targetBody;
        tipRevDef.localAnchorA = tipAnchorLocal_;
        tipRevDef.localAnchorB.Set(0.0f, 0.0f);
        tipRevDef.collideConnected = false;
        tipJoint_ = static_cast<b2RevoluteJoint*>(world.CreateJoint(&tipRevDef));

        attachedBody_ = targetBody;
    }

    void FishingLine::detachTip(b2World& world) {
        if (tipJoint_) {
            world.DestroyJoint(tipJoint_);
            tipJoint_ = nullptr;
        }
        if (tensionJoint_) {
            world.DestroyJoint(tensionJoint_);
            tensionJoint_ = nullptr;
        }
        attachedBody_ = nullptr;
    }

    void FishingLine::setFrozen(bool frozen) {
        b2BodyType targetType = frozen ? b2_staticBody : b2_dynamicBody;
        for (b2Body* seg : segments_) {
            seg->SetType(targetType);
            if (!frozen) {
                seg->SetAwake(true);
            }
        }
    }

    void FishingLine::destroy(b2World& world) {
        if (tensionJoint_) {
            world.DestroyJoint(tensionJoint_);
            tensionJoint_ = nullptr;
        }
        for (b2Body* seg : segments_) {
            world.DestroyBody(seg);
        }
        segments_.clear();

        if (anchor_) {
            world.DestroyBody(anchor_);
            anchor_ = nullptr;
        }
        tipJoint_ = nullptr;
        attachedBody_ = nullptr;
    }

    void FishingLine::render(const gfx::Renderer& renderer, const Camera& camera) const {
        if (segments_.empty() || !anchor_) return;

        b2Vec2 prevPos = anchor_->GetPosition();
        for (const b2Body* seg : segments_) {
            b2Vec2 currPos = seg->GetPosition();
            renderer.drawLinePx(
                camera.metersToPixelsX(prevPos.x),
                camera.metersToPixelsY(prevPos.y),
                camera.metersToPixelsX(currPos.x),
                camera.metersToPixelsY(currPos.y),
                kLineThickness, 0.85f, 0.9f, 0.95f
            );
            prevPos = currPos;
        }

        if (attachedBody_) {
            b2Vec2 tipPos = attachedBody_->GetPosition();
            renderer.drawLinePx(
                camera.metersToPixelsX(prevPos.x),
                camera.metersToPixelsY(prevPos.y),
                camera.metersToPixelsX(tipPos.x),
                camera.metersToPixelsY(tipPos.y),
                kLineThickness, 0.85f, 0.9f, 0.95f
            );
        }
    }

}  // namespace game
