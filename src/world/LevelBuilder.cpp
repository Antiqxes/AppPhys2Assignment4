#include "world/LevelBuilder.h"

namespace game {

    RockBox LevelBuilder::createRockBox(b2World& world, float centerX, float centerY,
                                        float halfWidth, float halfHeight, float angleRad) {
        RockBox rock;
        rock.halfWidth = halfWidth;
        rock.halfHeight = halfHeight;

        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position.Set(centerX, centerY);
        bodyDef.angle = angleRad;
        rock.body = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(halfWidth, halfHeight);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.friction = 0.7f;
        fixtureDef.filter.categoryBits = kCategoryGround;
        rock.body->CreateFixture(&fixtureDef);

        return rock;
    }

    b2Body* LevelBuilder::createBall(b2World& world, b2Vec2 position, BodyData* data) {
        b2BodyDef bodyDef;
        bodyDef.type = b2_dynamicBody;
        bodyDef.position = position;
        bodyDef.linearDamping = kWaterLinearDamping;
        bodyDef.angularDamping = kWaterAngularDamping;
        bodyDef.gravityScale = 1.0f;
        bodyDef.bullet = true;
        bodyDef.userData.pointer = reinterpret_cast<uintptr_t>(data);

        b2Body* body = world.CreateBody(&bodyDef);

        b2CircleShape shape;
        shape.m_radius = kBallRadius;

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.density = kBallDensity;
        fixtureDef.friction = 0.4f;
        fixtureDef.restitution = 0.2f;
        fixtureDef.filter.categoryBits = kCategoryBall;
        body->CreateFixture(&fixtureDef);

        return body;
    }

    void LevelBuilder::buildShallows(b2World& world,
                                     std::vector<RockBox>& rocks,
                                     std::vector<SandBed>& sandBeds,
                                     std::vector<CurrentZone>& currentZones,
                                     std::deque<BodyData>& bodyDataList,
                                     std::vector<b2Body*>& balls,
                                     Checkpoint& outCavesCheckpoint) {
        auto spawnTrash = [&](float x, float y, bool isMagnetic) {
            bodyDataList.push_back(BodyData{ .isMagnetic = isMagnetic });
            balls.push_back(createBall(world, b2Vec2(x, y), &bodyDataList.back()));
        };

        // 1. Tall Left Sand Plateau
        sandBeds.emplace_back(world, 0.0f, 12.5f, 19.5f, 19.5f);

        // 2. Bottom Split Sand Bed
        sandBeds.emplace_back(world, 12.5f, kCaveEntranceStartX, kSandRestY);
        sandBeds.emplace_back(world, kCaveEntranceEndX, kWorldWidth, kSandRestY);

        // 3. Top-Right Elevated Sand Shelf
        sandBeds.emplace_back(world, 19.5f, kWorldWidth, 19.5f);

        // 4. Mid-Left Sand Shelf
        sandBeds.emplace_back(world, 12.5f, 24.0f, 13.0f);

        // 5. Lower-Middle Sand Shelf
        sandBeds.emplace_back(world, 15.0f, 22.0f, 8.0f);

        // 6. Small Right Wall Sand Ledge
        sandBeds.emplace_back(world, 34.0f, kWorldWidth, 11.0f);

        // 7. Gray Rock Structures
        rocks.push_back(createRockBox(world, 18.2f, 11.0f, 0.65f, 1.0f));
        rocks.push_back(createRockBox(world, 17.3f, 10.0f, 1.55f, 0.25f));
        rocks.push_back(createRockBox(world, 22.8f, 5.75f, 0.8f, 2.5f));

        // 8. Four Alternating Vertical Current Loops
        constexpr float loopStartX = 22.8f;
        constexpr float loopSpacingX = 3.3f;
        constexpr float loopCenterY = 23.3f;
        for (int i = 0; i < 4; ++i) {
            bool ccw = (i % 2 == 1);
            currentZones.emplace_back(
                b2Vec2(loopStartX + i * loopSpacingX, loopCenterY),
                1.55f, 3.5f, 3.8f, 3.8f, ccw, 24
            );
        }

        // 9. Magnetic Trash Pieces
        spawnTrash(5.5f, 20.5f, true);
        spawnTrash(36.0f, 19.8f, true);
        spawnTrash(35.8f, 12.3f, true);
        spawnTrash(16.4f, 8.8f, true);
        spawnTrash(18.5f, 3.8f, true);

        // 10. Checkpoint filling the bottom-right chute opening
        outCavesCheckpoint = Checkpoint(world, b2Vec2(kCaveEntranceCenterX, kSandRestY));
    }

}  // namespace game
