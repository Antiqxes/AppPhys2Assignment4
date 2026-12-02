#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <exception>
#include <iostream>
#include <vector>

#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "User32.lib")

#include "core/glfw_context.h"
#include "core/input.h"
#include "core/window.h"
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

using namespace game;

namespace {

    struct RockBox {
        b2Body* body = nullptr;
        float halfWidth = 0.0f;
        float halfHeight = 0.0f;
        float r = 0.28f;
        float g = 0.30f;
        float b = 0.35f;
    };

    void drawBoxBody(const b2Body* body, float halfWidth, float halfHeight, float r, float g, float b,
                     const game::Camera& camera, const gfx::Renderer& renderer) {
        b2Vec2 position = body->GetPosition();
        renderer.drawBox(camera.metersToPixelsX(position.x), camera.metersToPixelsY(position.y),
                         halfWidth * 2.0f * kPixelsPerMeter, halfHeight * 2.0f * kPixelsPerMeter,
                         -body->GetAngle(), r, g, b);
    }

    RockBox createRockBox(b2World& world, float centerX, float centerY,
                          float halfWidth, float halfHeight, float angleRad = 0.0f) {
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

    void drawRocks(const std::vector<RockBox>& rocks, const game::Camera& camera, const gfx::Renderer& renderer) {
        for (const RockBox& rock : rocks) {
            drawBoxBody(rock.body, rock.halfWidth, rock.halfHeight, rock.r, rock.g, rock.b, camera, renderer);
        }
    }

    void drawCircle(b2Vec2 center, float radius, float r, float g, float b,
                    const game::Camera& camera, const gfx::Renderer& renderer) {
        renderer.drawCirclePx(
            camera.metersToPixelsX(center.x),
            camera.metersToPixelsY(center.y),
            radius * kPixelsPerMeter,
            r, g, b
        );
    }

    b2BodyDef makeUnderwaterBodyDef(b2Vec2 position, float gravityScale = 1.0f) {
        b2BodyDef def;
        def.type = b2_dynamicBody;
        def.position = position;
        def.linearDamping = kWaterLinearDamping;
        def.angularDamping = kWaterAngularDamping;
        def.gravityScale = gravityScale;
        return def;
    }

    b2Body* createBall(b2World& world, b2Vec2 position, BodyData* data) {
        b2BodyDef bodyDef = makeUnderwaterBodyDef(position);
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

    void createWorldShaftWalls(b2World& world) {
        b2BodyDef wallBodyDef;
        wallBodyDef.position.Set(0.0f, 0.0f);
        b2Body* walls = world.CreateBody(&wallBodyDef);

        b2PolygonShape boxShape;
        b2FixtureDef wallFix;
        wallFix.shape = &boxShape;
        wallFix.friction = 0.8f;
        wallFix.filter.categoryBits = kCategoryGround;

        float topY = kViewHeight;
        float bottomY = kDeepestFloorY;
        float midY = (topY + bottomY) * 0.5f;
        float halfHeight = (topY - bottomY) * 0.5f;

        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(-0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(kWorldWidth + 0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        boxShape.SetAsBox(kWorldWidth * 0.5f, 0.5f, b2Vec2(kWorldWidth * 0.5f, bottomY - 0.5f), 0.0f);
        walls->CreateFixture(&wallFix);
    }

    void drawOffscreenAnchorIndicator(const std::vector<FishingLine>& fishingLines,
                                      const game::Camera& camera, const gfx::Renderer& renderer) {
        if (fishingLines.empty() || fishingLines.back().anchor() == nullptr) return;

        b2Vec2 anchorPos = fishingLines.back().anchor()->GetPosition();
        float px = camera.metersToPixelsX(anchorPos.x);
        float py = camera.metersToPixelsY(anchorPos.y);

        if (px >= 0.0f && px <= static_cast<float>(kWindowWidth) &&
            py >= 0.0f && py <= static_cast<float>(kWindowHeight)) {
            return;
        }

        float marginPx = 28.0f;
        float clampedPx = std::clamp(px, marginPx, static_cast<float>(kWindowWidth) - marginPx);
        float clampedPy = std::clamp(py, marginPx, static_cast<float>(kWindowHeight) - marginPx);

        b2Vec2 indicatorWorld(camera.pixelsToMetersX(clampedPx), camera.pixelsToMetersY(clampedPy));
        drawCircle(indicatorWorld, 0.25f, 1.0f, 0.85f, 0.3f, camera, renderer);
    }

    void buildShallowsLevel(b2World& world,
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

        sandBeds.emplace_back(world, 0.0f, 12.5f, 19.5f, 19.5f);
        sandBeds.emplace_back(world, 12.5f, kCaveEntranceStartX, kSandRestY);
        sandBeds.emplace_back(world, kCaveEntranceEndX, kWorldWidth, kSandRestY);
        sandBeds.emplace_back(world, 19.5f, kWorldWidth, 19.5f);
        sandBeds.emplace_back(world, 12.5f, 24.0f, 13.0f);
        sandBeds.emplace_back(world, 15.0f, 22.0f, 8.0f);
        sandBeds.emplace_back(world, 34.0f, kWorldWidth, 11.0f);

        rocks.push_back(createRockBox(world, 18.2f, 11.0f, 0.65f, 1.0f));
        rocks.push_back(createRockBox(world, 17.3f, 10.0f, 1.55f, 0.25f));
        rocks.push_back(createRockBox(world, 22.8f, 5.75f, 0.8f, 2.5f));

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

        spawnTrash(5.5f, 20.5f, true);
        spawnTrash(36.0f, 19.8f, true);
        spawnTrash(35.8f, 12.3f, true);
        spawnTrash(16.4f, 8.8f, true);
        spawnTrash(18.5f, 3.8f, true);

        outCavesCheckpoint = Checkpoint(world, b2Vec2(kCaveEntranceCenterX, kSandRestY));
    }

    void updateSceneLighting(const Magnet& magnet, const Checkpoint& cavesCheckpoint,
                             const std::vector<b2Body*>& balls, bool magnetPulling,
                             const game::Camera& camera, const gfx::Renderer& renderer) {
        float depthRatio = std::clamp(-camera.position().y / (-kCameraMinY), 0.0f, 1.0f);
        float ambientR = 0.85f - 0.72f * depthRatio;
        float ambientG = 0.92f - 0.76f * depthRatio;
        float ambientB = 1.00f - 0.75f * depthRatio;

        glClearColor(0.18f * ambientR, 0.32f * ambientG, 0.38f * ambientB, 1.0f);

        std::vector<gfx::Light2D> lights;
        lights.reserve(16);

        b2Vec2 magPos = magnet.position();
        float magPxX = camera.metersToPixelsX(magPos.x);
        float magPxY = camera.metersToPixelsY(magPos.y);

        lights.push_back(gfx::Light2D{
            .x = magPxX,
            .y = magPxY,
            .radius = 4.5f * kPixelsPerMeter,
            .r = 0.45f, .g = 0.80f, .b = 1.0f,
            .intensity = 0.65f,
            .coneCos = -1.0f
        });

        float beamRangeMeters = magnetPulling ? (kMagnetPullRadius * 1.6f) : (kMagnetPullRadius * 1.1f);
        float beamHalfAngleRad = magnetPulling ? (kMagnetConeHalfAngleRad * 1.3f) : (22.0f * kPi / 180.0f);
        lights.push_back(gfx::Light2D{
            .x = magPxX,
            .y = magPxY,
            .radius = beamRangeMeters * kPixelsPerMeter,
            .r = 0.65f, .g = 0.92f, .b = 1.0f,
            .intensity = magnetPulling ? 1.35f : 0.85f,
            .dirX = magnet.aimDir().x,
            .dirY = -magnet.aimDir().y,
            .coneCos = std::cos(beamHalfAngleRad)
        });

        lights.push_back(gfx::Light2D{
            .x = camera.metersToPixelsX(cavesCheckpoint.position().x),
            .y = camera.metersToPixelsY(cavesCheckpoint.position().y),
            .radius = 5.5f * kPixelsPerMeter,
            .r = cavesCheckpoint.unlocked() ? 0.3f : 1.0f,
            .g = cavesCheckpoint.unlocked() ? 1.0f : 0.75f,
            .b = cavesCheckpoint.unlocked() ? 0.5f : 0.25f,
            .intensity = 0.95f,
            .coneCos = -1.0f
        });

        for (const b2Body* ball : balls) {
            if (lights.size() >= 16) break;
            auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
            if (data && data->isMagnetic) {
                b2Vec2 bPos = ball->GetPosition();
                lights.push_back(gfx::Light2D{
                    .x = camera.metersToPixelsX(bPos.x),
                    .y = camera.metersToPixelsY(bPos.y),
                    .radius = 2.0f * kPixelsPerMeter,
                    .r = 1.0f, .g = 0.35f, .b = 0.30f,
                    .intensity = 0.55f,
                    .coneCos = -1.0f
                });
            }
        }

        renderer.setLighting(ambientR, ambientG, ambientB, lights);
    }

    class ShadowRayCallback : public b2RayCastCallback {
    public:
        b2Vec2 hitPoint{ 0.0f, 0.0f };
        float closestFraction = 1.0f;

        float ReportFixture(b2Fixture* fixture, const b2Vec2& point,
                            const b2Vec2&, float fraction) override {
            if (fixture->IsSensor()) return -1.0f;
            if (fixture->GetFilterData().categoryBits == kCategoryGround) {
                hitPoint = point;
                closestFraction = fraction;
                return fraction;
            }
            return -1.0f;
        }
    };

    std::vector<float> buildVisibilityPolygonPixels(b2World& world,
                                                    b2Vec2 originWorld,
                                                    const std::vector<RockBox>& rocks,
                                                    const std::vector<SandBed>& sandBeds,
                                                    const game::Camera& camera) {
        std::vector<float> angles;
        angles.reserve(rocks.size() * 12 + sandBeds.size() * 12 + 48);

        constexpr int kRingSamples = 36;
        for (int i = 0; i < kRingSamples; ++i) {
            float a = -kPi + (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(kRingSamples);
            angles.push_back(a);
        }

        auto addCornerAngles = [&](b2Vec2 corner) {
            if ((corner - originWorld).LengthSquared() > (kMaxVisRadius + 1.0f) * (kMaxVisRadius + 1.0f)) {
                return;
            }
            float baseAngle = std::atan2(corner.y - originWorld.y, corner.x - originWorld.x);
            angles.push_back(baseAngle - 0.0015f);
            angles.push_back(baseAngle);
            angles.push_back(baseAngle + 0.0015f);
        };

        for (const RockBox& rock : rocks) {
            b2Vec2 localCorners[4] = {
                { -rock.halfWidth, -rock.halfHeight },
                {  rock.halfWidth, -rock.halfHeight },
                {  rock.halfWidth,  rock.halfHeight },
                { -rock.halfWidth,  rock.halfHeight }
            };
            for (const b2Vec2& lc : localCorners) {
                addCornerAngles(rock.body->GetWorldPoint(lc));
            }
        }

        for (const SandBed& bed : sandBeds) {
            for (const b2Vec2& corner : bed.getCoreCorners()) {
                addCornerAngles(corner);
            }
        }

        std::sort(angles.begin(), angles.end());

        std::vector<float> fanPixels;
        fanPixels.reserve((angles.size() + 2) * 2);
        fanPixels.push_back(camera.metersToPixelsX(originWorld.x));
        fanPixels.push_back(camera.metersToPixelsY(originWorld.y));

        for (float angle : angles) {
            b2Vec2 endPoint(originWorld.x + kMaxVisRadius * std::cos(angle),
                            originWorld.y + kMaxVisRadius * std::sin(angle));

            ShadowRayCallback callback;
            callback.hitPoint = endPoint;
            world.RayCast(&callback, originWorld, endPoint);

            fanPixels.push_back(camera.metersToPixelsX(callback.hitPoint.x));
            fanPixels.push_back(camera.metersToPixelsY(callback.hitPoint.y));
        }

        if (fanPixels.size() >= 4) {
            fanPixels.push_back(fanPixels[2]);
            fanPixels.push_back(fanPixels[3]);
        }

        return fanPixels;
    }

}  // namespace

int main() {
    try {
        ShowWindow(GetConsoleWindow(), SW_HIDE);

        gfx::GlfwContext glfw;
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        glfwWindowHint(GLFW_STENCIL_BITS, 8);
        gfx::Window window({ .width = kWindowWidth, .height = kWindowHeight, .title = "Box2D" });
        gfx::Renderer renderer(kWindowWidth, kWindowHeight);

        b2World world(b2Vec2(0.0f, -kGravity));

        game::ParticleSystem particles;
        SandContactListener contactListener(particles);
        world.SetContactListener(&contactListener);

        createWorldShaftWalls(world);

        std::vector<RockBox> rocks;
        std::vector<SandBed> sandBeds;
        std::deque<BodyData> bodyDataList;
        std::vector<b2Body*> balls;
        Checkpoint cavesCheckpoint;
        std::vector<CurrentZone> currentZones;

        bool fogOfWarEnabled = true;
        buildShallowsLevel(world, rocks, sandBeds, currentZones, bodyDataList, balls, cavesCheckpoint);

        b2Vec2 rodAnchorPos(kRodAnchorX, kRodAnchorY);
        Magnet magnet(world, rodAnchorPos, kCategoryBall);
        magnet.setVelocity(b2Vec2(0.0f, -20.0f));

        game::Camera camera(kWindowWidth, kWindowHeight, kPixelsPerMeter);

        std::vector<FishingLine> fishingLines;
        fishingLines.emplace_back(world, rodAnchorPos, magnet.body());

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

        double previousTime = glfwGetTime();
        float accumulator = 0.0f;

        while (!window.shouldClose()) {
            gfx::InputState input = gfx::processInput(window);
            if (input.toggleFogTriggered) {
                fogOfWarEnabled = !fogOfWarEnabled;
            }

            double now = glfwGetTime();
            float frameTime = std::min(static_cast<float>(now - previousTime), kMaxFrameTime);
            previousTime = now;

            accumulator += frameTime;
            while (accumulator >= kStepDt) {
                magnet.updateMovement(input, camera, kStepDt);
                magnet.applyMagneticField(world, input);
                for (SandBed& bed : sandBeds) {
                    bed.update();
                }
                for (auto& zone : currentZones) {
                    zone.update(magnet, balls, kStepDt);
                }
                world.Step(kStepDt, kVelocityIterations, kPositionIterations);

                b2Vec2 anchorPos = (!fishingLines.empty() && fishingLines.back().anchor() != nullptr)
                    ? fishingLines.back().anchor()->GetPosition()
                    : magnet.position();
                camera.update(magnet.position(), anchorPos, kStepDt);

                particles.update(kStepDt);
                cavesCheckpoint.update(world, balls, magnet, fishingLines);
                magnet.syncFromBody();
                accumulator -= kStepDt;
            }

            updateSceneLighting(magnet, cavesCheckpoint, balls, input.pullActive, camera, renderer);
            glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            auto renderWorldGeometry = [&]() {
                for (const auto& zone : currentZones) {
                    zone.render(renderer, camera);
                }
                drawRocks(rocks, camera, renderer);
                for (const SandBed& bed : sandBeds) {
                    bed.render(renderer, camera);
                }
                particles.render(renderer, camera);

                for (const b2Body* ball : balls) {
                    auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
                    if (data && data->isMagnetic) {
                        drawCircle(ball->GetPosition(), kBallRadius, 1.0f, 0.35f, 0.35f, camera, renderer);
                    } else {
                        drawCircle(ball->GetPosition(), kBallRadius, 0.6f, 0.6f, 0.65f, camera, renderer);
                    }
                }

                for (const FishingLine& line : fishingLines) {
                    line.render(renderer, camera);
                }
                if (!cavesCheckpoint.unlocked()) {
                    cavesCheckpoint.nextLine().render(renderer, camera);
                }
                magnet.render(renderer, camera, input.pullActive, static_cast<float>(now));
                cavesCheckpoint.render(renderer, camera);
                drawOffscreenAnchorIndicator(fishingLines, camera, renderer);
            };

            // PASS 1: Ambient depth baseline
            float depthRatio = std::clamp(-camera.position().y / (-kCameraMinY), 0.0f, 1.0f);
            float ambR = 0.90f - 0.78f * depthRatio;
            float ambG = 0.95f - 0.80f * depthRatio;
            float ambB = 1.00f - 0.78f * depthRatio;
            float shadowDim = 0.80f - 0.45f * depthRatio;
            renderer.setLighting(ambR * shadowDim, ambG * shadowDim, ambB * shadowDim, {});
            renderWorldGeometry();

            // PASS 2: Stencil visibility polygon
            glEnable(GL_STENCIL_TEST);
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glStencilFunc(GL_ALWAYS, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

            std::vector<float> visFan = buildVisibilityPolygonPixels(
                world, magnet.position(), rocks, sandBeds, camera);
            renderer.drawTriangleFan(visFan, 1.0f, 1.0f, 1.0f, 1.0f);

            // PASS 3: Spotlight & radial fog fade
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glStencilFunc(GL_EQUAL, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

            b2Vec2 magWorld = magnet.position();
            renderer.setFogFade(fogOfWarEnabled,
                                camera.metersToPixelsX(magWorld.x),
                                camera.metersToPixelsY(magWorld.y),
                                kInnerVisRadius * kPixelsPerMeter,
                                kMaxVisRadius * kPixelsPerMeter,
                                kFogR, kFogG, kFogB);

            updateSceneLighting(magnet, cavesCheckpoint, balls, input.pullActive, camera, renderer);
            renderWorldGeometry();

            // PASS 4: Outer fog fill
            renderer.setFogFade(false, 0.0f, 0.0f, 0.0f, 0.0f, kFogR, kFogG, kFogB);
            if (fogOfWarEnabled) {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                renderer.setLighting(1.0f, 1.0f, 1.0f, {});
                renderer.drawBox(kWindowWidth * 0.5f, kWindowHeight * 0.5f,
                                 static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight),
                                 0.0f, kFogR, kFogG, kFogB);
            }

            glDisable(GL_STENCIL_TEST);

            window.swapBuffers();
            window.pollEvents();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() <<' ';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
