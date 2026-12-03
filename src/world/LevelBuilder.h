#pragma once

#include <box2d/box2d.h>
#include <deque>
#include <vector>

#include "entities/Checkpoint.h"
#include "entities/CurrentZone.h"
#include "entities/Piston.h"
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
        bool isDestructible = false;
        bool destroyed = false;
    };

    class LevelBuilder {
    public:
        static void buildShallows(b2World& world,
                                  std::deque<RockBox>& rocks,
                                  std::vector<SandBed>& sandBeds,
                                  std::vector<CurrentZone>& currentZones,
                                  std::deque<BodyData>& bodyDataList,
                                  std::vector<b2Body*>& balls,
                                  std::vector<Checkpoint>& checkpoints);

        static void buildCaves(b2World& world,
                               std::deque<RockBox>& rocks,
                               std::vector<SandBed>& sandBeds,
                               std::vector<CurrentZone>& currentZones,
                               std::deque<BodyData>& bodyDataList,
                               std::vector<b2Body*>& balls,
                               std::vector<Checkpoint>& checkpoints);

        static void buildDepths(b2World& world,
                                std::deque<RockBox>& rocks,
                                std::vector<SandBed>& sandBeds,
                                std::vector<CurrentZone>& currentZones,
                                std::vector<Piston>& pistons,
                                std::deque<BodyData>& bodyDataList,
                                std::vector<b2Body*>& balls,
                                std::vector<Checkpoint>& checkpoints);

    private:
        static void addRockBox(b2World& world,
                               std::deque<RockBox>& rocks,
                               float centerX,
                               float centerY,
                               float halfWidth,
                               float halfHeight,
                               float angleRad = 0.0f,
                               bool isDestructible = false);

        static b2Body* createBall(b2World& world, b2Vec2 position, BodyData* data);
    };

}  // namespace game
