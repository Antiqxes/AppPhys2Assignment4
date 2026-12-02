#include "world/GameWorld.h"

#include <glad/glad.h>
#include <algorithm>
#include <cmath>

namespace {
    class ShadowRayCallback : public b2RayCastCallback {
    public:
        b2Vec2 hitPoint{ 0.0f, 0.0f };

        float ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2&, float fraction) override {
            if (fixture->IsSensor()) return -1.0f;
            if (fixture->GetFilterData().categoryBits == game::kCategoryGround) {
                hitPoint = point;
                return fraction;
            }
            return -1.0f;
        }
    };
}  // namespace

namespace game {

    GameWorld::GameWorld(int screenWidth, int screenHeight)
        : world_(b2Vec2(0.0f, -kGravity)),
          camera_(screenWidth, screenHeight, kPixelsPerMeter),
          contactListener_(particles_) {
        world_.SetContactListener(&contactListener_);
        createShaftWalls();

        LevelBuilder::buildShallows(world_, rocks_, sandBeds_, currentZones_,
                                    bodyDataList_, balls_, cavesCheckpoint_);

        b2Vec2 rodAnchorPos(kRodAnchorX, kRodAnchorY);
        magnet_ = std::make_unique<Magnet>(world_, rodAnchorPos, kCategoryBall);
        magnet_->setVelocity(b2Vec2(0.0f, -20.0f));

        fishingLines_.emplace_back(world_, rodAnchorPos, magnet_->body());
    }

    void GameWorld::update(const gfx::InputState& input, float dt) {
        magnet_->updateMovement(input, camera_, dt);
        magnet_->applyMagneticField(world_, input);

        for (SandBed& bed : sandBeds_) {
            bed.update();
        }
        for (CurrentZone& zone : currentZones_) {
            zone.update(*magnet_, balls_, dt);
        }

        world_.Step(dt, kVelocityIterations, kPositionIterations);

        b2Vec2 anchorPos = (!fishingLines_.empty() && fishingLines_.back().anchor() != nullptr)
                               ? fishingLines_.back().anchor()->GetPosition()
                               : magnet_->position();
        camera_.update(magnet_->position(), anchorPos, dt);

        particles_.update(dt);
        cavesCheckpoint_.update(world_, balls_, *magnet_, fishingLines_);
        magnet_->syncFromBody();
    }

    void GameWorld::render(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const {
        updateSceneLighting(renderer, pullActive);
        glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        // PASS 1: Ambient depth baseline
        float depthRatio = std::clamp(-camera_.position().y / (-kCameraMinY), 0.0f, 1.0f);
        float ambR = 0.90f - 0.78f * depthRatio;
        float ambG = 0.95f - 0.80f * depthRatio;
        float ambB = 1.00f - 0.78f * depthRatio;
        float shadowDim = 0.80f - 0.45f * depthRatio;
        renderer.setLighting(ambR * shadowDim, ambG * shadowDim, ambB * shadowDim, {});
        renderWorldGeometry(renderer, pullActive, timeSeconds);

        // PASS 2: Write visibility polygon to stencil buffer
        glEnable(GL_STENCIL_TEST);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

        renderer.drawTriangleFan(buildVisibilityPolygonPixels(), 1.0f, 1.0f, 1.0f, 1.0f);

        // PASS 3: Render lit zone inside visibility polygon with radial fog fade
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glStencilFunc(GL_EQUAL, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

        b2Vec2 magPx = camera_.metersToPixels(magnet_->position());
        renderer.setFogFade(fogOfWarEnabled_, magPx.x, magPx.y,
                            kInnerVisRadius * kPixelsPerMeter,
                            kMaxVisRadius * kPixelsPerMeter,
                            kFogR, kFogG, kFogB);

        updateSceneLighting(renderer, pullActive);
        renderWorldGeometry(renderer, pullActive, timeSeconds);

        // PASS 4: Fill area outside visibility polygon with solid fog
        renderer.setFogFade(false, 0.0f, 0.0f, 0.0f, 0.0f, kFogR, kFogG, kFogB);
        if (fogOfWarEnabled_) {
            glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
            renderer.setLighting(1.0f, 1.0f, 1.0f, {});
            renderer.drawBox(renderer.screenWidth() * 0.5f, renderer.screenHeight() * 0.5f,
                             static_cast<float>(renderer.screenWidth()),
                             static_cast<float>(renderer.screenHeight()),
                             0.0f, kFogR, kFogG, kFogB);
        }

        glDisable(GL_STENCIL_TEST);
    }

    void GameWorld::renderWorldGeometry(const gfx::Renderer& renderer, bool pullActive, float timeSeconds) const {
        for (const CurrentZone& zone : currentZones_) {
            zone.render(renderer, camera_);
        }
        for (const RockBox& rock : rocks_) {
            b2Vec2 px = camera_.metersToPixels(rock.body->GetPosition());
            renderer.drawBox(px.x, px.y,
                             rock.halfWidth * 2.0f * kPixelsPerMeter,
                             rock.halfHeight * 2.0f * kPixelsPerMeter,
                             -rock.body->GetAngle(), rock.r, rock.g, rock.b);
        }
        for (const SandBed& bed : sandBeds_) {
            bed.render(renderer, camera_);
        }
        particles_.render(renderer, camera_);

        for (const b2Body* ball : balls_) {
            auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
            b2Vec2 px = camera_.metersToPixels(ball->GetPosition());
            if (data && data->isMagnetic) {
                renderer.drawCirclePx(px.x, px.y, kBallRadius * kPixelsPerMeter, 1.0f, 0.35f, 0.35f);
            } else {
                renderer.drawCirclePx(px.x, px.y, kBallRadius * kPixelsPerMeter, 0.6f, 0.6f, 0.65f);
            }
        }

        for (const FishingLine& line : fishingLines_) {
            line.render(renderer, camera_);
        }
        if (!cavesCheckpoint_.unlocked()) {
            cavesCheckpoint_.nextLine().render(renderer, camera_);
        }

        magnet_->render(renderer, camera_, pullActive, timeSeconds);
        cavesCheckpoint_.render(renderer, camera_);
        drawOffscreenAnchorIndicator(renderer);
    }

    void GameWorld::drawOffscreenAnchorIndicator(const gfx::Renderer& renderer) const {
        if (fishingLines_.empty() || fishingLines_.back().anchor() == nullptr) return;

        b2Vec2 anchorPos = fishingLines_.back().anchor()->GetPosition();
        float px = camera_.metersToPixelsX(anchorPos.x);
        float py = camera_.metersToPixelsY(anchorPos.y);

        if (px >= 0.0f && px <= static_cast<float>(kWindowWidth) &&
            py >= 0.0f && py <= static_cast<float>(kWindowHeight)) {
            return;
        }

        float marginPx = 28.0f;
        float clampedPx = std::clamp(px, marginPx, static_cast<float>(kWindowWidth) - marginPx);
        float clampedPy = std::clamp(py, marginPx, static_cast<float>(kWindowHeight) - marginPx);

        renderer.drawCirclePx(clampedPx, clampedPy, 0.25f * kPixelsPerMeter, 1.0f, 0.85f, 0.3f);
    }

    void GameWorld::createShaftWalls() {
        b2BodyDef wallBodyDef;
        b2Body* walls = world_.CreateBody(&wallBodyDef);

        b2PolygonShape boxShape;
        b2FixtureDef wallFix;
        wallFix.shape = &boxShape;
        wallFix.friction = 0.8f;
        wallFix.filter.categoryBits = kCategoryGround;

        float midY = (kViewHeight + kDeepestFloorY) * 0.5f;
        float halfHeight = (kViewHeight - kDeepestFloorY) * 0.5f;

        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(-0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(kWorldWidth + 0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        boxShape.SetAsBox(kWorldWidth * 0.5f, 0.5f, b2Vec2(kWorldWidth * 0.5f, kDeepestFloorY - 0.5f), 0.0f);
        walls->CreateFixture(&wallFix);
    }

    void GameWorld::updateSceneLighting(const gfx::Renderer& renderer, bool magnetPulling) const {
        float depthRatio = std::clamp(-camera_.position().y / (-kCameraMinY), 0.0f, 1.0f);
        float ambientR = 0.85f - 0.72f * depthRatio;
        float ambientG = 0.92f - 0.76f * depthRatio;
        float ambientB = 1.00f - 0.75f * depthRatio;

        glClearColor(0.18f * ambientR, 0.32f * ambientG, 0.38f * ambientB, 1.0f);

        std::vector<gfx::Light2D> lights;
        lights.reserve(16);

        b2Vec2 magPx = camera_.metersToPixels(magnet_->position());
        b2Vec2 aim = magnet_->aimDir();

        lights.push_back({ .x = magPx.x, .y = magPx.y, .radius = 4.5f * kPixelsPerMeter,
                           .r = 0.45f, .g = 0.80f, .b = 1.0f, .intensity = 0.65f, .coneCos = -1.0f });

        float beamRange = magnetPulling ? (kMagnetPullRadius * 1.6f) : (kMagnetPullRadius * 1.1f);
        float beamHalfAngle = magnetPulling ? (kMagnetConeHalfAngleRad * 1.3f) : (22.0f * kPi / 180.0f);
        lights.push_back({ .x = magPx.x, .y = magPx.y, .radius = beamRange * kPixelsPerMeter,
                           .r = 0.65f, .g = 0.92f, .b = 1.0f, .intensity = magnetPulling ? 1.35f : 0.85f,
                           .dirX = aim.x, .dirY = -aim.y, .coneCos = std::cos(beamHalfAngle) });

        b2Vec2 cpPx = camera_.metersToPixels(cavesCheckpoint_.position());
        lights.push_back({ .x = cpPx.x, .y = cpPx.y, .radius = 5.5f * kPixelsPerMeter,
                           .r = cavesCheckpoint_.unlocked() ? 0.3f : 1.0f,
                           .g = cavesCheckpoint_.unlocked() ? 1.0f : 0.75f,
                           .b = cavesCheckpoint_.unlocked() ? 0.5f : 0.25f,
                           .intensity = 0.95f, .coneCos = -1.0f });

        for (const b2Body* ball : balls_) {
            if (lights.size() >= 16) break;
            auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
            if (data && data->isMagnetic) {
                b2Vec2 bPx = camera_.metersToPixels(ball->GetPosition());
                lights.push_back({ .x = bPx.x, .y = bPx.y, .radius = 2.0f * kPixelsPerMeter,
                                   .r = 1.0f, .g = 0.35f, .b = 0.30f, .intensity = 0.55f, .coneCos = -1.0f });
            }
        }

        renderer.setLighting(ambientR, ambientG, ambientB, lights);
    }

    std::vector<float> GameWorld::buildVisibilityPolygonPixels() const {
        b2Vec2 originWorld = magnet_->position();
        std::vector<float> angles;
        angles.reserve(rocks_.size() * 12 + sandBeds_.size() * 12 + 48);

        constexpr int kRingSamples = 36;
        for (int i = 0; i < kRingSamples; ++i) {
            angles.push_back(-kPi + (2.0f * kPi * static_cast<float>(i)) / kRingSamples);
        }

        auto addCornerAngles = [&](b2Vec2 corner) {
            if ((corner - originWorld).LengthSquared() > (kMaxVisRadius + 1.0f) * (kMaxVisRadius + 1.0f)) return;
            float baseAngle = std::atan2(corner.y - originWorld.y, corner.x - originWorld.x);
            angles.push_back(baseAngle - 0.0015f);
            angles.push_back(baseAngle);
            angles.push_back(baseAngle + 0.0015f);
        };

        for (const RockBox& rock : rocks_) {
            b2Vec2 localCorners[4] = {
                { -rock.halfWidth, -rock.halfHeight }, { rock.halfWidth, -rock.halfHeight },
                {  rock.halfWidth,  rock.halfHeight }, { -rock.halfWidth, rock.halfHeight }
            };
            for (const b2Vec2& lc : localCorners) addCornerAngles(rock.body->GetWorldPoint(lc));
        }

        for (const SandBed& bed : sandBeds_) {
            for (const b2Vec2& corner : bed.getCoreCorners()) addCornerAngles(corner);
        }

        std::sort(angles.begin(), angles.end());

        std::vector<float> fanPixels;
        fanPixels.reserve((angles.size() + 2) * 2);
        b2Vec2 originPx = camera_.metersToPixels(originWorld);
        fanPixels.push_back(originPx.x);
        fanPixels.push_back(originPx.y);

        for (float angle : angles) {
            b2Vec2 endPoint(originWorld.x + kMaxVisRadius * std::cos(angle),
                            originWorld.y + kMaxVisRadius * std::sin(angle));
            ShadowRayCallback callback;
            callback.hitPoint = endPoint;
            world_.RayCast(&callback, originWorld, endPoint);

            b2Vec2 hitPx = camera_.metersToPixels(callback.hitPoint);
            fanPixels.push_back(hitPx.x);
            fanPixels.push_back(hitPx.y);
        }

        if (fanPixels.size() >= 4) {
            fanPixels.push_back(fanPixels[2]);
            fanPixels.push_back(fanPixels[3]);
        }

        return fanPixels;
    }

}  // namespace game
