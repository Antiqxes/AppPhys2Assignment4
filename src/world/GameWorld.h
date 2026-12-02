#pragma once

#include <box2d/box2d.h>
#include <deque>
#include <memory>
#include <vector>

#include "core/input.h"
#include "entities/Checkpoint.h"
#include "entities/CurrentZone.h"
#include "entities/FishingLine.h"
#include "entities/Magnet.h"
#include "entities/ParticleSystem.h"
#include "entities/SandBed.h"
#include "graphics/Camera.h"
#include "graphics/Renderer.h"
#include "physics/ContactListener.h"
#include "physics/PhysicsConstants.h"
#include "world/LevelBuilder.h"

namespace game {

    class GameWorld {
    public:
        GameWorld(int screenWidth, int screenHeight);

        void update(const gfx::InputState& input, float dt);
        void render(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const;

        void toggleFogOfWar() { fogOfWarEnabled_ = !fogOfWarEnabled_; }

    private:
        void createShaftWalls();
        void updateSceneLighting(const gfx::Renderer& renderer, bool magnetPulling) const;
        std::vector<float> buildVisibilityPolygonPixels() const;
        void renderWorldGeometry(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const;
        void drawOffscreenAnchorIndicator(const gfx::Renderer& renderer) const;

        b2World world_;
        Camera camera_;
        ParticleSystem particles_;
        SandContactListener contactListener_;

        std::unique_ptr<Magnet> magnet_;
        std::vector<RockBox> rocks_;
        std::vector<SandBed> sandBeds_;
        std::vector<CurrentZone> currentZones_;
        std::vector<FishingLine> fishingLines_;
        std::deque<BodyData> bodyDataList_;
        std::vector<b2Body*> balls_;
        Checkpoint cavesCheckpoint_;

        bool fogOfWarEnabled_ = true;
    };

}  // namespace game
