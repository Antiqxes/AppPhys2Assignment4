#include "entities/SandBed.h"

#include <algorithm>
#include <cmath>

#include "physics/PhysicsConstants.h"

namespace game {

    SandBed::SandBed(b2World& world, float startX, float endX, float restY, float thickness)
        : startX_(startX),
          endX_(endX),
          restY_(restY),
          floorY_((restY - thickness) + 0.5f) {
        float width = endX_ - startX_;
        float centerX = (startX_ + endX_) * 0.5f;

        b2BodyDef containerDef;
        containerDef.position.Set(0.0f, 0.0f);
        container_ = world.CreateBody(&containerDef);

        float coreBottomY = floorY_ - 0.5f;
        float coreTopY = restY_ - kSandNodeRadius * 0.5f;
        float coreCenterY = (coreBottomY + coreTopY) * 0.5f;
        float coreHalfHeight = (coreTopY - coreBottomY) * 0.5f;

        b2PolygonShape boxShape;
        b2FixtureDef wallFix;
        wallFix.shape = &boxShape;
        wallFix.friction = 0.8f;
        wallFix.filter.categoryBits = kCategoryGround;

        boxShape.SetAsBox(width * 0.5f, coreHalfHeight, b2Vec2(centerX, coreCenterY), 0.0f);
        container_->CreateFixture(&wallFix);

        float insetStartX = startX_ + kSandNodeRadius;
        float insetEndX = endX_ - kSandNodeRadius;
        float insetWidth = std::max(0.1f, insetEndX - insetStartX);

        int nodeCount = std::max(2, static_cast<int>(std::round(insetWidth / 0.5f)) + 1);
        float spacing = insetWidth / static_cast<float>(nodeCount - 1);

        b2CircleShape nodeShape;
        nodeShape.m_radius = kSandNodeRadius;

        b2FixtureDef nodeFix;
        nodeFix.shape = &nodeShape;
        nodeFix.density = 4.0f;
        nodeFix.friction = 0.9f;
        nodeFix.restitution = 0.0f;
        nodeFix.filter.categoryBits = kCategorySand;

        for (int i = 0; i < nodeCount; ++i) {
            float x = insetStartX + i * spacing;
            b2BodyDef nodeDef;
            nodeDef.type = b2_dynamicBody;
            nodeDef.position.Set(x, restY_);
            nodeDef.linearDamping = kSandLinearDamping;
            nodeDef.angularDamping = kWaterAngularDamping;
            nodeDef.gravityScale = 0.0f;
            nodeDef.fixedRotation = true;

            b2Body* node = world.CreateBody(&nodeDef);
            node->CreateFixture(&nodeFix);
            nodes_.push_back(node);

            b2PrismaticJointDef prismDef;
            prismDef.Initialize(container_, node, node->GetPosition(), b2Vec2(0.0f, 1.0f));
            prismDef.enableLimit = true;
            prismDef.lowerTranslation = -(restY_ - (floorY_ + 0.5f + kSandNodeRadius));
            prismDef.upperTranslation = 1.5f;
            world.CreateJoint(&prismDef);
        }

        for (int i = 0; i < nodeCount - 1; ++i) {
            b2DistanceJointDef springDef;
            springDef.Initialize(nodes_[i], nodes_[i + 1],
                                 nodes_[i]->GetPosition(), nodes_[i + 1]->GetPosition());
            b2LinearStiffness(springDef.stiffness, springDef.damping,
                              kSandSpringHz, kSandDampingRatio,
                              nodes_[i], nodes_[i + 1]);
            springDef.collideConnected = false;
            world.CreateJoint(&springDef);
        }

        auto pinEdgeNode = [&](b2Body* edgeNode) {
            b2DistanceJointDef edgeSpring;
            edgeSpring.Initialize(container_, edgeNode,
                                  edgeNode->GetPosition(), edgeNode->GetPosition());
            b2LinearStiffness(edgeSpring.stiffness, edgeSpring.damping,
                              kSandSpringHz, kSandDampingRatio,
                              container_, edgeNode);
            world.CreateJoint(&edgeSpring);
        };
        pinEdgeNode(nodes_.front());
        pinEdgeNode(nodes_.back());
    }

    void SandBed::update() {
        for (b2Body* node : nodes_) {
            float displacement = restY_ - node->GetPosition().y;
            if (std::abs(displacement) > 0.001f) {
                node->ApplyForceToCenter(b2Vec2(0.0f, displacement * kSandRestoreStiffness), true);
            }
        }
    }

    void SandBed::render(const gfx::Renderer& renderer, const Camera& camera) const {
        if (nodes_.size() < 2) return;

        float bottomPxY = camera.metersToPixelsY(floorY_ - 0.5f);
        float startPxX = camera.metersToPixelsX(startX_);
        float endPxX = camera.metersToPixelsX(endX_);
        float spacingPx = (endPxX - startPxX) / static_cast<float>(nodes_.size() - 1);

        for (size_t i = 0; i < nodes_.size(); ++i) {
            b2Vec2 pos = nodes_[i]->GetPosition();
            float surfaceY = pos.y + kSandNodeRadius;
            float topPxY = camera.metersToPixelsY(surfaceY);
            float heightPx = std::max(0.0f, bottomPxY - topPxY);
            float centerPxY = topPxY + heightPx * 0.5f;

            float nodePxX = camera.metersToPixelsX(pos.x);
            float colLeftPx = (i == 0) ? startPxX : std::max(startPxX, nodePxX - spacingPx * 0.5f);
            float colRightPx = (i == nodes_.size() - 1) ? endPxX : std::min(endPxX, nodePxX + spacingPx * 0.5f);
            float clampedWidthPx = std::max(0.0f, colRightPx - colLeftPx) + 0.5f;
            float clampedCenterPxX = (colLeftPx + colRightPx) * 0.5f;

            renderer.drawBox(clampedCenterPxX, centerPxY, clampedWidthPx, heightPx,
                             0.0f, 0.76f, 0.65f, 0.42f);
        }

        float shelfWidth = endX_ - startX_;
        float coreBottomY = floorY_ - 0.5f;
        float coreTopY = restY_ - kSandNodeRadius * 0.5f;
        float coreCenterY = (coreBottomY + coreTopY) * 0.5f;
        float coreHeight = coreTopY - coreBottomY;
        float rockCenterX = (startX_ + endX_) * 0.5f;

        renderer.drawBox(camera.metersToPixelsX(rockCenterX), camera.metersToPixelsY(coreCenterY),
                         shelfWidth * kPixelsPerMeter, coreHeight * kPixelsPerMeter,
                         0.0f, 0.28f, 0.30f, 0.35f);

        for (size_t i = 0; i < nodes_.size() - 1; ++i) {
            b2Vec2 p1 = nodes_[i]->GetPosition();
            b2Vec2 p2 = nodes_[i + 1]->GetPosition();
            if (i == 0) p1.x = startX_;
            if (i + 1 == nodes_.size() - 1) p2.x = endX_;
            p1.y += kSandNodeRadius;
            p2.y += kSandNodeRadius;
            renderer.drawLinePx(camera.metersToPixelsX(p1.x), camera.metersToPixelsY(p1.y),
                                camera.metersToPixelsX(p2.x), camera.metersToPixelsY(p2.y),
                                kLineThickness, 0.88f, 0.78f, 0.52f);
        }
    }

    std::array<b2Vec2, 4> SandBed::getCoreCorners() const {
        // Extend top corners to restY_ + kSandNodeRadius so raycast shadow corners meet flush
        // with rock shelves stacked on top of or beside the sandbed (no 0.14m light-leak gap)
        float coreBottom = floorY_ - 0.5f;
        float visualTop = restY_ + kSandNodeRadius;
        return {
            b2Vec2(startX_, coreBottom),
            b2Vec2(endX_, coreBottom),
            b2Vec2(endX_, visualTop),
            b2Vec2(startX_, visualTop)
        };
    }

}  // namespace game
