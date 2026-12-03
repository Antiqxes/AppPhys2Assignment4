#include "world/LevelBuilder.h"

namespace game {

    void LevelBuilder::addRockBox(b2World& world,
                                  std::deque<RockBox>& rocks,
                                  float centerX,
                                  float centerY,
                                  float halfWidth,
                                  float halfHeight,
                                  float angleRad,
                                  bool isDestructible) {
        rocks.push_back(RockBox{
            .body = nullptr,
            .halfWidth = halfWidth,
            .halfHeight = halfHeight,
            .r = isDestructible ? 0.22f : 0.28f,
            .g = isDestructible ? 0.56f : 0.30f,
            .b = isDestructible ? 0.34f : 0.35f,
            .isDestructible = isDestructible,
            .destroyed = false
        });
        RockBox& rock = rocks.back();

        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position.Set(centerX, centerY);
        bodyDef.angle = angleRad;
        bodyDef.userData.pointer = reinterpret_cast<uintptr_t>(&rock);
        rock.body = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(halfWidth, halfHeight);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.friction = 0.7f;
        fixtureDef.filter.categoryBits = kCategoryGround;
        rock.body->CreateFixture(&fixtureDef);
    }

    b2Body* LevelBuilder::createBall(b2World& world, b2Vec2 position, BodyData* data) {
        b2BodyDef def;
        def.type = b2_dynamicBody;
        def.position = position;
        def.linearDamping = kWaterLinearDamping;
        def.angularDamping = kWaterAngularDamping;
        def.gravityScale = 1.0f;
        def.bullet = true;
        def.userData.pointer = reinterpret_cast<uintptr_t>(data);

        b2Body* body = world.CreateBody(&def);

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
                                     std::deque<RockBox>& rocks,
                                     std::vector<SandBed>& sandBeds,
                                     std::vector<CurrentZone>& currentZones,
                                     std::deque<BodyData>& bodyDataList,
                                     std::vector<b2Body*>& balls,
                                     std::vector<Checkpoint>& checkpoints) {
        auto spawnTrash = [&](float x, float y, bool isMagnetic) {
            bodyDataList.push_back(BodyData{ .isMagnetic = isMagnetic });
            balls.push_back(createBall(world, b2Vec2(x, y), &bodyDataList.back()));
        };

        // 1. Tall Left Sand Plateau (y = 0.0 .. 19.5)
        sandBeds.emplace_back(world, 0.0f, 12.5f, 19.5f, 19.5f);

        // 2. Bottom Split Sand Bed (y = 1.5 .. 3.0)
        sandBeds.emplace_back(world, 12.5f, kCaveEntranceStartX, kSandRestY);
        sandBeds.emplace_back(world, kCaveEntranceEndX, kWorldWidth, kSandRestY);

        // 3. Top-Right Elevated Sand Shelf (y = 18.0 .. 19.5)
        sandBeds.emplace_back(world, 19.5f, kWorldWidth, 19.5f);

        // 4. Mid-Left Sand Shelf (y = 11.5 .. 13.0)
        sandBeds.emplace_back(world, 12.5f, 24.0f, 13.0f);

        // 5. Lower-Middle Sand Shelf (y = 6.5 .. 8.0)
        sandBeds.emplace_back(world, 15.0f, 22.0f, 8.0f);

        // 6. Small Right Wall Sand Ledge (y = 9.5 .. 11.0)
        sandBeds.emplace_back(world, 34.0f, kWorldWidth, 11.0f);

        // 7. Gray Rock Structures (flush against sandbed undersides)
        addRockBox(world, rocks, 18.2f, 10.75f, 0.65f, 0.75f);  // y = 10.0 .. 11.5
        addRockBox(world, rocks, 17.3f, 9.75f, 1.55f, 0.25f);   // y = 9.5 .. 10.0
        addRockBox(world, rocks, 22.8f, 4.75f, 0.8f, 1.75f);    // y = 3.0 .. 6.5

        // 8. Four Alternating Vertical Current Loops above Top-Right Shelf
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

        // 9. Five Magnetic Trash Pieces
        spawnTrash(5.5f, 20.5f, true);
        spawnTrash(36.0f, 19.8f, true);
        spawnTrash(35.8f, 12.3f, true);
        spawnTrash(16.4f, 8.8f, true);
        spawnTrash(18.5f, 3.8f, true);

        // 10. Checkpoint 1: Caves Entrance (bottom-right of Shallows)
        checkpoints.emplace_back(world, b2Vec2(kCaveEntranceCenterX, kSandRestY));
    }

    void LevelBuilder::buildCaves(b2World& world,
                                  std::deque<RockBox>& rocks,
                                  std::vector<SandBed>& sandBeds,
                                  std::vector<CurrentZone>& currentZones,
                                  std::deque<BodyData>& bodyDataList,
                                  std::vector<b2Body*>& balls,
                                  std::vector<Checkpoint>& checkpoints) {
        auto spawnTrash = [&](float x, float y, bool isMagnetic) {
            bodyDataList.push_back(BodyData{ .isMagnetic = isMagnetic });
            balls.push_back(createBall(world, b2Vec2(x, y), &bodyDataList.back()));
        };

        constexpr float kCavesFloorY = -25.125f;
        constexpr float kDepthsEntranceX = 6.75f;
        constexpr float kDepthsEntranceStartX = kDepthsEntranceX - kCheckpointHalfWidth;
        constexpr float kDepthsEntranceEndX = kDepthsEntranceX + kCheckpointHalfWidth;

        // 1. Main Column Dividers (flush from Caves floor y = -25.125 up to y = -7.5)
        addRockBox(world, rocks, 12.1f, -16.3125f, 0.6f, 8.8125f);
        addRockBox(world, rocks, 27.9f, -16.3125f, 0.6f, 8.8125f);

        // 2. Destructible Green Gates (flush from y = -7.5 up to Shallows floor y = 1.5)
        addRockBox(world, rocks, 12.1f, -3.0f, 0.6f, 4.5f, 0.0f, true);
        addRockBox(world, rocks, 27.9f, -3.0f, 0.6f, 4.5f, 0.0f, true);

        // 3. Caves Floor Split Sand Bed
        sandBeds.emplace_back(world, 0.0f, kDepthsEntranceStartX, kCavesFloorY);
        sandBeds.emplace_back(world, kDepthsEntranceEndX, kWorldWidth, kCavesFloorY);

        // 4. Right Descent Shaft (x = 28.5 .. 37.5)
        addRockBox(world, rocks, 31.1f, -4.0f, 2.6f, 1.0f);
        sandBeds.emplace_back(world, 28.5f, 33.7f, -1.8f, 1.2f);

        addRockBox(world, rocks, 35.1f, -11.0f, 2.4f, 0.8f);
        sandBeds.emplace_back(world, 32.7f, kWorldWidth, -9.0f, 1.2f);

        addRockBox(world, rocks, 31.2f, -17.5f, 2.7f, 0.8f);
        sandBeds.emplace_back(world, 28.5f, 33.9f, -15.5f, 1.2f);

        // Current positioned cleanly inside open water gap (x = 28.5 .. 32.7, y = -15.5 .. -5.0)
        currentZones.emplace_back(
            b2Vec2(30.6f, -10.2f), 1.8f, 4.5f, 3.2f, 3.4f, true, 22
        );

        // 5. Center Chamber (x = 12.7 .. 27.3)
        addRockBox(world, rocks, 16.5f, -8.5f, 3.8f, 1.0f);
        sandBeds.emplace_back(world, 12.7f, 20.3f, -6.3f, 1.2f);

        addRockBox(world, rocks, 24.4f, -13.0f, 2.9f, 0.9f);
        sandBeds.emplace_back(world, 21.5f, 27.3f, -10.9f, 1.2f);

        addRockBox(world, rocks, 19.6f, -19.5f, 5.2f, 0.9f);
        sandBeds.emplace_back(world, 14.4f, 24.8f, -17.4f, 1.2f);

        // 6. Left Zig-Zag Tunnel & Destructible Blockers (x = 0.0 .. 11.5)
        sandBeds.emplace_back(world, 0.0f, 7.6f, -6.5f, 2.2f);
        addRockBox(world, rocks, 9.55f, -7.6f, 1.95f, 1.1f, 0.0f, true);

        sandBeds.emplace_back(world, 3.9f, 11.5f, -15.0f, 2.2f);
        addRockBox(world, rocks, 1.95f, -16.1f, 1.95f, 1.1f, 0.0f, true);

        // 7. Five Magnetic Trash Pieces across Caves
        spawnTrash(31.2f, -1.0f, true);
        spawnTrash(35.5f, -8.2f, true);
        spawnTrash(24.8f, -10.1f, true);
        spawnTrash(19.6f, -16.6f, true);
        spawnTrash(22.5f, -24.2f, true);

        // 8. Checkpoint 2: Depths Entrance (bottom-left of Caves)
        checkpoints.emplace_back(world, b2Vec2(kDepthsEntranceX, kCavesFloorY));
    }

    void LevelBuilder::buildDepths(b2World& world,
                                   std::deque<RockBox>& rocks,
                                   std::vector<SandBed>& sandBeds,
                                   std::vector<CurrentZone>& currentZones,
                                   std::vector<Piston>& pistons,
                                   std::deque<BodyData>& bodyDataList,
                                   std::vector<b2Body*>& balls,
                                   std::vector<Checkpoint>& checkpoints) {
        auto spawnTrash = [&](float x, float y, bool isMagnetic) {
            bodyDataList.push_back(BodyData{ .isMagnetic = isMagnetic });
            balls.push_back(createBall(world, b2Vec2(x, y), &bodyDataList.back()));
        };

        constexpr float kDepthsRestY = -53.25f;
        constexpr float kWinCheckpointX = 18.75f;
        constexpr float kWinStartX = kWinCheckpointX - kCheckpointHalfWidth;
        constexpr float kWinEndX = kWinCheckpointX + kCheckpointHalfWidth;

        // 1. Abyssal Floor Split Sand Bed
        sandBeds.emplace_back(world, 0.0f, kWinStartX, kDepthsRestY);
        sandBeds.emplace_back(world, kWinEndX, kWorldWidth, kDepthsRestY);

        // 2. Upper Abyssal Trench
        addRockBox(world, rocks, 5.75f, -33.1f, 5.75f, 0.9f);
        sandBeds.emplace_back(world, 0.0f, 11.5f, -31.0f, 1.2f);

        addRockBox(world, rocks, 27.5f, -34.6f, 10.0f, 0.9f);
        sandBeds.emplace_back(world, 17.5f, kWorldWidth, -32.5f, 1.2f);

        pistons.emplace_back(world,
                             b2Vec2(0.8f, -29.8f),
                             b2Vec2(1.0f, 0.0f),
                             8.5f, 0.8f, 0.55f,
                             11.0f, 3.0f, 0.45f, 1.1f, 0.0f);

        pistons.emplace_back(world,
                             b2Vec2(36.7f, -30.5f),
                             b2Vec2(-1.0f, 0.0f),
                             9.0f, 0.8f, 0.55f,
                             11.0f, 3.0f, 0.45f, 1.1f, 0.8f);

        // 3. Mid-Depths Piston Gauntlet & Destructible Vault
        addRockBox(world, rocks, 18.75f, -43.5f, 7.5f, 0.9f);
        addRockBox(world, rocks, 18.75f, -38.5f, 7.5f, 0.8f);
        addRockBox(world, rocks, 11.85f, -40.95f, 0.6f, 1.65f, 0.0f, true);
        addRockBox(world, rocks, 25.65f, -40.95f, 0.6f, 1.65f, 0.0f, true);

        pistons.emplace_back(world,
                             b2Vec2(5.5f, -34.8f),
                             b2Vec2(0.0f, -1.0f),
                             7.5f, 1.1f, 0.65f,
                             10.0f, 2.8f, 0.5f, 1.2f, 0.3f);

        pistons.emplace_back(world,
                             b2Vec2(32.0f, -36.3f),
                             b2Vec2(0.0f, -1.0f),
                             7.5f, 1.1f, 0.65f,
                             10.0f, 2.8f, 0.5f, 1.2f, 1.1f);

        // 4. Lower Abyssal Basin
        pistons.emplace_back(world,
                             b2Vec2(0.8f, -50.8f),
                             b2Vec2(1.0f, 0.0f),
                             10.5f, 0.8f, 0.7f,
                             12.0f, 3.2f, 0.4f, 1.0f, 0.0f);

        pistons.emplace_back(world,
                             b2Vec2(36.7f, -50.8f),
                             b2Vec2(-1.0f, 0.0f),
                             10.5f, 0.8f, 0.7f,
                             12.0f, 3.2f, 0.4f, 1.0f, 0.75f);

        currentZones.emplace_back(
            b2Vec2(6.5f, -47.2f), 3.0f, 2.2f, 3.6f, 3.5f, false, 24
        );
        currentZones.emplace_back(
            b2Vec2(31.0f, -47.2f), 3.0f, 2.2f, 3.6f, 3.5f, true, 24
        );

        // 5. Five Abyssal Magnetic Trash Pieces
        spawnTrash(34.5f, -31.6f, true);
        spawnTrash(3.2f, -45.5f, true);
        spawnTrash(16.0f, -41.8f, true);
        spawnTrash(21.5f, -41.8f, true);
        spawnTrash(34.0f, -45.5f, true);

        // 6. Checkpoint 3: Final Abyssal Win Checkpoint
        checkpoints.emplace_back(world, b2Vec2(kWinCheckpointX, kDepthsRestY));
    }

}  // namespace game
