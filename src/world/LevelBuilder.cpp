#include "world/LevelBuilder.h"

namespace game {

    void LevelBuilder::addRockBox(b2World& world, std::deque<RockBox>& rocks,
                                  float centerX, float centerY,
                                  float halfWidth, float halfHeight,
                                  float angleRad, bool isDestructible) {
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

        // 1. Tall Left Sand Plateau
        sandBeds.emplace_back(world, 0.0f, 12.5f, 19.5f, 19.5f);

        // 2. Bottom Split Sand Bed (Caves chute opening at kCaveEntranceCenterX)
        sandBeds.emplace_back(world, 12.5f, kCaveEntranceStartX, kSandRestY);
        sandBeds.emplace_back(world, kCaveEntranceEndX, kWorldWidth, kSandRestY);

        // 3. Top-Right Elevated Sand Shelf
        sandBeds.emplace_back(world, 19.5f, kWorldWidth, 19.5f);

        // 4. Mid-Left Sand Shelf (bottom at y = 13.0 - 1.5 = 11.5)
        sandBeds.emplace_back(world, 12.5f, 24.0f, 13.0f);

        // 5. Lower-Middle Sand Shelf (bottom at y = 8.0 - 1.5 = 6.5)
        sandBeds.emplace_back(world, 15.0f, 22.0f, 8.0f);

        // 6. Small Right Wall Sand Ledge
        sandBeds.emplace_back(world, 34.0f, kWorldWidth, 11.0f);

        // 7. Gray Rock Structures (flush against shelf undersides, zero overlap into sand)
        // L-hook hanging flush below Mid-Left Sand Shelf (y = 11.5 down to 10.0)
        addRockBox(world, rocks, 18.2f, 10.75f, 0.65f, 0.75f);  // y = 10.0 .. 11.5
        addRockBox(world, rocks, 17.3f, 9.75f, 1.55f, 0.25f);   // y = 9.5 .. 10.0
        // Pillar sitting flush between Lower-Middle Shelf bottom (6.5) and Floor top (3.0)
        addRockBox(world, rocks, 22.8f, 4.75f, 0.8f, 1.75f);    // y = 3.0 .. 6.5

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

        // 9. Shallows Magnetic Trash Pieces (5 total)
        spawnTrash(5.5f, 20.5f, true);
        spawnTrash(36.0f, 19.8f, true);
        spawnTrash(35.8f, 12.3f, true);
        spawnTrash(16.4f, 8.8f, true);
        spawnTrash(18.5f, 3.8f, true);

        // 10. Caves Entrance Checkpoint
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

        // Clean axis-aligned architectural grid (zero jagged tilts, zero gaps, zero rock-in-sand overlap):
        // Shallows floor bottom = y = 1.50m (since restY = 3.0m, thickness = 1.5m)
        // Caves floor surface   = y = -25.125m, thickness = 3.0m (bottom at y = -28.125m = kDeepestFloorY)
        // Left column:   x = 0.0m  .. 11.5m  (width = 11.5m)
        // Left pillar:   x = 11.5m .. 12.7m  (centerX = 12.1m, halfW = 0.6m)
        // Center column: x = 12.7m .. 27.3m  (width = 14.6m)
        // Right pillar:  x = 27.3m .. 28.5m  (centerX = 27.9m, halfW = 0.6m)
        // Right column:  x = 28.5m .. 37.5m  (width = 9.0m)

        constexpr float kShallowsCeilingY = 1.5f;
        constexpr float kCavesFloorY = -25.125f;
        constexpr float kCavesFloorThickness = 3.0f;
        constexpr float kGateBottomY = -7.5f;

        // 1. Two Tall Vertical Dividing Pillars (flush from kCavesFloorY = -25.125 up to kGateBottomY = -7.5)
        // Height = 17.625m -> halfHeight = 8.8125m, centerY = -16.3125m
        addRockBox(world, rocks, 12.1f, -16.3125f, 0.6f, 8.8125f);
        addRockBox(world, rocks, 27.9f, -16.3125f, 0.6f, 8.8125f);

        // 2. Four Destructible Green Rock Walls (shoot with Repel trash to shatter!)
        // Height from kGateBottomY (-7.5) to kShallowsCeilingY (1.5) = 9.0m -> halfHeight = 4.5m, centerY = -3.0m
        addRockBox(world, rocks, 27.9f, -3.0f, 0.6f, 4.5f, 0.0f, true);   // Gate A: Right -> Center
        addRockBox(world, rocks, 12.1f, -3.0f, 0.6f, 4.5f, 0.0f, true);   // Gate B: Center -> Left

        // Gate C: Left shaft upper horizontal blocker (x = 5.6 .. 11.5, y = -9.7 .. -7.5, flush with left pillar)
        addRockBox(world, rocks, 8.55f, -8.6f, 2.95f, 1.1f, 0.0f, true);
        // Gate D: Left shaft lower horizontal blocker (x = 0.0 .. 6.2, y = -18.6 .. -16.4, flush with left wall)
        addRockBox(world, rocks, 3.1f, -17.5f, 3.1f, 1.1f, 0.0f, true);

        // 3. Left Column Sand Shelves (flush with walls and destructible gates, zero overlap)
        // Upper-left sand shelf (x = 0.0 .. 5.6, top at -7.5, thickness = 2.2 -> bottom at -9.7, matching Gate C)
        sandBeds.emplace_back(world, 0.0f, 5.6f, -7.5f, 2.2f);
        // Lower-mid sand shelf (x = 6.2 .. 11.5, top at -16.4, thickness = 2.2 -> bottom at -18.6, matching Gate D)
        sandBeds.emplace_back(world, 6.2f, 11.5f, -16.4f, 2.2f);
        // Bottom-left floor split flush around Depths Checkpoint (x = 3.6, y = -25.125)
        constexpr float kDepthsCheckpointX = 3.6f;
        sandBeds.emplace_back(world, 0.0f, kDepthsCheckpointX - kCheckpointHalfWidth, kCavesFloorY, kCavesFloorThickness);
        sandBeds.emplace_back(world, kDepthsCheckpointX + kCheckpointHalfWidth, 11.5f, kCavesFloorY, kCavesFloorThickness);

        // 4. Center Chamber Horizontal Ledges & Sand Caps (clean flat geometry, flush against pillars)
        // Upper-left rock shelf (x = 12.7 .. 17.5, y = -8.7 .. -7.5) + vertical hook wall (x = 12.7 .. 13.7, y = -11.5 .. -8.7)
        addRockBox(world, rocks, 15.1f, -8.1f, 2.4f, 0.6f);
        addRockBox(world, rocks, 13.2f, -10.1f, 0.5f, 1.4f);
        sandBeds.emplace_back(world, 12.7f, 17.5f, -6.3f, 1.2f); // Rests cleanly on top of y = -7.5

        // Upper-right rock shelf (x = 20.5 .. 27.3, y = -8.7 .. -7.5) with sand cap (y = -7.5 .. -6.3)
        addRockBox(world, rocks, 23.9f, -8.1f, 3.4f, 0.6f);
        sandBeds.emplace_back(world, 20.5f, 27.3f, -6.3f, 1.2f);

        // Mid-center stepped rock shelf (x = 12.7 .. 22.5, y = -16.2 .. -15.0) with sand cap (y = -15.0 .. -13.7)
        addRockBox(world, rocks, 17.6f, -15.6f, 4.9f, 0.6f);
        sandBeds.emplace_back(world, 12.7f, 22.5f, -13.7f, 1.3f);

        // Lower-center sand bridge (flush between both pillars: x = 12.7 .. 27.3)
        sandBeds.emplace_back(world, 12.7f, 27.3f, -20.6f, 1.2f);
        // Center column solid floor (flush between both pillars: x = 12.7 .. 27.3)
        sandBeds.emplace_back(world, 12.7f, 27.3f, kCavesFloorY, kCavesFloorThickness);

        // 5. Right Descent Shaft (clean horizontal ledges flush against right pillar & right wall)
        // Upper-right rock overhang (x = 32.5 .. 37.5, y = -9.2 .. -8.0) with sand cap (y = -8.0 .. -6.8)
        addRockBox(world, rocks, 35.0f, -8.6f, 2.5f, 0.6f);
        sandBeds.emplace_back(world, 32.5f, kWorldWidth, -6.8f, 1.2f);

        // Staggered horizontal sand ledges down the right shaft (flush with x = 28.5 and x = 37.5)
        sandBeds.emplace_back(world, 28.5f, 32.6f, -12.6f, 1.4f);
        sandBeds.emplace_back(world, 33.4f, kWorldWidth, -16.8f, 1.5f);
        sandBeds.emplace_back(world, 28.5f, 33.8f, -21.0f, 1.3f);
        // Right column solid floor (flush between right pillar x = 28.5 and right wall x = 37.5)
        sandBeds.emplace_back(world, 28.5f, kWorldWidth, kCavesFloorY, kCavesFloorThickness);

        // 6. Gentle Cave Water Currents in the Right & Center Shafts
        currentZones.emplace_back(b2Vec2(31.0f, -16.8f), 1.8f, 3.0f, 2.6f, 2.6f, false, 18);
        currentZones.emplace_back(b2Vec2(20.0f, -18.2f), 3.2f, 1.4f, 2.5f, 2.5f, true, 18);

        // 7. Caves Magnetic Trash Pieces (5 total in clean reachable pockets)
        spawnTrash(36.2f, -10.2f, true); // #1: Tucked under upper-right rock overhang
        spawnTrash(31.8f, -24.1f, true); // #2: Bottom of right shaft
        spawnTrash(20.0f, -24.1f, true); // #3: Lower center chamber below sand bridge
        spawnTrash(15.2f, -9.8f, true);  // #4: Tucked inside upper-left center rock pocket
        spawnTrash(18.0f, -12.8f, true); // #5: Resting atop the center sand shelf

        // 8. Depths Entrance Checkpoint (bottom-left of Caves)
        checkpoints.emplace_back(world, b2Vec2(kDepthsCheckpointX, kCavesFloorY));
    }

}  // namespace game
