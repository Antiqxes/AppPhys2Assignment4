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
#include "entities/Piston.h"
#include "entities/SandBed.h"
#include "graphics/Camera.h"
#include "graphics/Renderer.h"
#include "physics/ContactListener.h"
#include "physics/PhysicsConstants.h"
#include "world/LevelBuilder.h"

namespace game {

    enum class GameStatus {
        Play,
        Win,
        Lose
    };

    class GameWorld {
    public:
        GameWorld(int screenWidth, int screenHeight);

        void update(const gfx::InputState& input, float dt);
        void render(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const;

        void toggleFogOfWar() { fogOfWarEnabled_ = !fogOfWarEnabled_; }
        bool isFogOfWarEnabled() const { return fogOfWarEnabled_; }
        void detachActiveLine();

        GameStatus status() const { return status_; }
        float timer() const { return timer_; }

    private:
        void createShaftWalls();
        void cleanupDestroyedRocks();
        void updateSceneLighting(const gfx::Renderer& renderer, bool magnetPulling) const;
        std::vector<float> buildVisibilityPolygonPixels() const;
        void renderWorldGeometry(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const;
        void renderRockBox(const gfx::Renderer& renderer, const RockBox& rock) const;
        void renderRockCracks(const gfx::Renderer& renderer, const RockBox& rock) const;
        void drawOffscreenAnchorIndicator(const gfx::Renderer& renderer) const;

        b2World world_;
        Camera camera_;
        ParticleSystem particles_;
        SandContactListener contactListener_;

        std::unique_ptr<Magnet> magnet_;
        std::deque<RockBox> rocks_;
        std::vector<SandBed> sandBeds_;
        std::vector<CurrentZone> currentZones_;
        std::vector<Piston> pistons_;
        std::vector<FishingLine> fishingLines_;
        std::deque<BodyData> bodyDataList_;
        std::vector<b2Body*> balls_;
        std::vector<Checkpoint> checkpoints_;

        bool fogOfWarEnabled_ = true;
        GameStatus status_ = GameStatus::Play;
        float timer_ = 240.0f;
    };

}  // namespace game
