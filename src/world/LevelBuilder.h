#pragma once

#include <box2d/box2d.h>
#include <deque>
#include <vector>

#include "entities/Checkpoint.h"
#include "entities/CurrentZone.h"
#include "entities/SandBed.h"
#include "physics/PhysicsConstants.h"

namespace game {

    struct RockBox {
        b2Body* body = nullptr;
        float halfWidth = 0.0f;
        float halfHeight = 0.0f;
        float r = 0.28f;
        float g = 0.30f;
        float b = 0.35f;
    };

    class LevelBuilder {
    public:
        static void buildShallows(b2World& world,
                                  std::vector<RockBox>& rocks,
                                  std::vector<SandBed>& sandBeds,
                                  std::vector<CurrentZone>& currentZones,
                                  std::deque<BodyData>& bodyDataList,
                                  std::vector<b2Body*>& balls,
                                  Checkpoint& outCavesCheckpoint);

    private:
        static RockBox createRockBox(b2World& world, float centerX, float centerY,
                                     float halfWidth, float halfHeight, float angleRad = 0.0f);
        static b2Body* createBall(b2World& world, b2Vec2 position, BodyData* data);
    };

}  // namespace game
