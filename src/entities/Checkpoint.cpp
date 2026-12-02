#include "entities/Checkpoint.h"

#include <algorithm>
#include <cmath>

#include "entities/Magnet.h"
#include "physics/PhysicsConstants.h"

namespace game {

    Checkpoint::Checkpoint(b2World& world, b2Vec2 zonePos)
        : pos_(zonePos),
          nextLine_(world, zonePos, nullptr) {
        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position = zonePos;
        sensorBody_ = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(kCheckpointHalfWidth, kCheckpointHalfHeight);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.isSensor = true;
        fixtureDef.filter.categoryBits = kCategorySensor;
        sensorBody_->CreateFixture(&fixtureDef);

        nextLine_.setFrozen(true);
    }

    void Checkpoint::update(b2World& world, std::vector<b2Body*>& balls,
                            Magnet& magnet, std::vector<FishingLine>& fishingLines) {
        if (unlocked_ || !sensorBody_) return;

        std::vector<b2Body*> toDeposit;

        for (b2ContactEdge* edge = sensorBody_->GetContactList(); edge; edge = edge->next) {
            if (!edge->contact->IsTouching()) continue;

            b2Body* other = edge->other;
            auto* data = reinterpret_cast<BodyData*>(other->GetUserData().pointer);
            if (data && data->isMagnetic) {
                if (std::find(toDeposit.begin(), toDeposit.end(), other) == toDeposit.end()) {
                    toDeposit.push_back(other);
                }
            }
        }

        for (b2Body* ball : toDeposit) {
            magnet.releaseJointForBody(world, ball);
            balls.erase(std::remove(balls.begin(), balls.end(), ball), balls.end());
            world.DestroyBody(ball);
            depositedCount_++;
        }

        if (depositedCount_ >= kCheckpointRequiredTrash) {
            b2Vec2 magPos = magnet.position();
            b2Vec2 toCenter = pos_ - magPos;
            float distToCenter = toCenter.Length();

            bool insideSensor = (std::abs(toCenter.x) <= kCheckpointHalfWidth &&
                                 std::abs(toCenter.y) <= kCheckpointHalfHeight);

            if (distToCenter <= kCheckpointCenterRadius) {
                unlocked_ = true;
                magnet.dockAt(pos_, 1.5f);

                FishingLine& currentLine = fishingLines.back();
                currentLine.detachTip(world);
                currentLine.attachTip(world, sensorBody_);

                nextLine_.setFrozen(false);
                nextLine_.attachTip(world, magnet.body());
                fishingLines.push_back(std::move(nextLine_));
            } else if (insideSensor && distToCenter > 0.001f) {
                toCenter.Normalize();
                constexpr float kDockPullSpeed = 2.0f;
                b2Vec2 currentVel = magnet.body()->GetLinearVelocity();
                b2Vec2 targetVel = kDockPullSpeed * toCenter;
                magnet.setVelocity(0.9f * currentVel + 0.1f * targetVel);
            }
        }
    }

    void Checkpoint::render(const gfx::Renderer& renderer, const Camera& camera) const {
        if (!sensorBody_) return;

        bool readyToUnlock = (!unlocked_ && depositedCount_ >= kCheckpointRequiredTrash);

        float r = unlocked_ ? 0.2f : (readyToUnlock ? 0.2f : 0.95f);
        float g = unlocked_ ? 0.9f : (readyToUnlock ? 0.8f : 0.75f);
        float b = unlocked_ ? 0.4f : (readyToUnlock ? 1.0f : 0.2f);

        auto drawWorldLine = [&](b2Vec2 p1, b2Vec2 p2) {
            b2Vec2 px1 = camera.metersToPixels(p1);
            b2Vec2 px2 = camera.metersToPixels(p2);
            renderer.drawLinePx(px1.x, px1.y, px2.x, px2.y, kLineThickness, r, g, b);
        };

        b2Vec2 tl(pos_.x - kCheckpointHalfWidth, pos_.y + kCheckpointHalfHeight);
        b2Vec2 tr(pos_.x + kCheckpointHalfWidth, pos_.y + kCheckpointHalfHeight);
        b2Vec2 br(pos_.x + kCheckpointHalfWidth, pos_.y - kCheckpointHalfHeight);
        b2Vec2 bl(pos_.x - kCheckpointHalfWidth, pos_.y - kCheckpointHalfHeight);

        drawWorldLine(tl, tr);
        drawWorldLine(tr, br);
        drawWorldLine(br, bl);
        drawWorldLine(bl, tl);

        if (readyToUnlock) {
            b2Vec2 centerPx = camera.metersToPixels(pos_);
            renderer.drawCirclePx(centerPx.x, centerPx.y, kCheckpointCenterRadius * kPixelsPerMeter, 0.2f, 0.9f, 1.0f);
        }

        float pipSpacing = 0.45f;
        float startX = pos_.x - ((kCheckpointRequiredTrash - 1) * pipSpacing * 0.5f);
        float pipY = pos_.y + kCheckpointHalfHeight + 0.45f;

        for (int i = 0; i < kCheckpointRequiredTrash; ++i) {
            b2Vec2 pipPx = camera.metersToPixels(b2Vec2(startX + i * pipSpacing, pipY));
            if (i < depositedCount_) {
                renderer.drawCirclePx(pipPx.x, pipPx.y, 0.14f * kPixelsPerMeter, 0.2f, 1.0f, 0.45f);
            } else {
                renderer.drawCirclePx(pipPx.x, pipPx.y, 0.14f * kPixelsPerMeter, 0.45f, 0.45f, 0.5f);
            }
        }
    }

}  // namespace game
