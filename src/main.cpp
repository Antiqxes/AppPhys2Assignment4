#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>
#include<deque>
#include<random>

#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "User32.lib")

#include "core/glfw_context.h"
#include "core/input.h"
#include "core/window.h"
#include "draw.h"

namespace {
    constexpr int kWindowWidth = 1200;
    constexpr int kWindowHeight = 900;

    constexpr float kPixelsPerMeter = 32.0f;
    // Underwater net gravity (~20% of Earth's 9.81 m/s^2)
    constexpr float kGravity = 2.0f;
    constexpr float kPi = 3.14159265f;

    // Default water drag for all dynamic bodies
    constexpr float kWaterLinearDamping = 2.5f;
    constexpr float kWaterAngularDamping = 5.0f;

    constexpr float kStepDt = 1.0f / 60.0f;
    constexpr float kMaxFrameTime = 0.05f;
    constexpr int kVelocityIterations = 24;
    constexpr int kPositionIterations = 12;

    constexpr float kGroundX = 18.75f;
    constexpr float kGroundY = 1.0f;
    constexpr float kGroundHalfWidth = 18.75f;
    constexpr float kGroundHalfHeight = 0.5f;
    constexpr float kGroundTop = kGroundY + kGroundHalfHeight;

    constexpr uint16 kCategoryGround = 0x0001;
    constexpr uint16 kCategoryBall = 0x0002;
    constexpr uint16 kCategoryBlock = 0x0004;
    constexpr uint16 kCategorySensor = 0x0008;
    constexpr uint16 kCategoryLine = 0x0010;
    constexpr uint16 kCategorySand = 0x0020;

    constexpr int kCircleSegments = 24;

    constexpr float kBallRadius = 0.2f;
    constexpr float kBallDensity = 3.0f;

    constexpr float kMagnetRadius = 0.35f;
    constexpr float kMagnetAccel = 15.0f;     // Acceleration in m/s^2
    constexpr float kMagnetDrag = 4.0f;       // Water drag deceleration when keys are released
    constexpr float kMagnetMaxSpeed = 8.0f;   // Terminal velocity in m/s
    constexpr float kMagnetPullRadius = 6.0f;    // Maximum pull range in meters
    constexpr float kMagnetPullStrength = 35.0f; // Base pull force in Newtons
    constexpr float kMagnetSnapDist = 0.65f;     // Distance at which ball locks onto magnet
    constexpr float kMagnetPuntImpulse = 14.0f; // Launch strength when punting/repelling
    constexpr float kRepelPulseDuration = 0.25f; // How long the outward shockwave lasts (seconds)

    constexpr float kMagnetConeHalfAngleDeg = 15.0f;
    constexpr float kMagnetConeHalfAngleRad = kMagnetConeHalfAngleDeg * (kPi / 180.0f);
    constexpr int kMagnetRayCount = 7; // 7 rays fanned across 30° (every 5°)

    constexpr float kRodAnchorX = 150.0f / kPixelsPerMeter; // 4.6875f meters from left edge
    constexpr float kRodAnchorY = kWindowHeight / kPixelsPerMeter; // 28.125f meters (top edge)
    constexpr float kLineThickness = 2.0f;
    constexpr int kLineSegments = 54;
    constexpr float kLineSegmentHalfLen = 0.35f;
    constexpr float kLineSegmentHalfThick = 0.04f;
    constexpr float kMaxLineLength = kLineSegments * (kLineSegmentHalfLen * 2.0f);

    constexpr int kSandNodeCount = 75;            // 1 node every 0.5m across 37.5m width
    constexpr float kSandRestY = 3.0f;            // Resting height of the sand surface (meters)
    constexpr float kSandFloorY = 0.5f;           // Static bottom floor center Y
    constexpr float kSandNodeRadius = 0.28f;      // Slightly larger than half-spacing so balls can't slip through
    constexpr float kSandLinearDamping = 9.0f;    // High damping so sand settles like wet silt, not water
    constexpr float kSandSpringHz = 2.5f;         // Neighbor stiffness (lower = softer, deeper dents)
    constexpr float kSandDampingRatio = 0.9f;     // Prevents trampoline bouncing
    constexpr float kSandRestoreStiffness = 12.0f; // Higher = levels out faster, Lower = lingers longer
    constexpr float kSandParticleMinImpulse = 0.8f; // Prevents resting balls from emitting dust
    constexpr float kDefaultSandThickness = 1.5f; // Uniform thickness (meters) for standard sandbeds

    constexpr int kCheckpointRequiredTrash = 5;
    constexpr float kCheckpointHalfWidth = 1.2f;
    constexpr float kCheckpointHalfHeight = 1.2f;
    constexpr float kCheckpointCenterRadius = 0.1f;

    constexpr float kViewWidth = kWindowWidth / kPixelsPerMeter;   // 37.5m visible width
    constexpr float kViewHeight = kWindowHeight / kPixelsPerMeter; // 28.125m visible height

    constexpr float kCameraStartX = 0.0f;
    constexpr float kCameraStartY = 0.0f;
    constexpr float kCameraMinY = -kViewHeight * 2.0f;

    constexpr float kCaveEntranceCenterX = 30.75f;
    constexpr float kCaveEntranceStartX = kCaveEntranceCenterX - kCheckpointHalfWidth; // 29.55f
    constexpr float kCaveEntranceEndX = kCaveEntranceCenterX + kCheckpointHalfWidth;   // 31.95f


    // Deepest floor at the bottom of the camera scroll (-56.25m)
    constexpr float kDeepestFloorY = kCameraMinY;

    constexpr float kFogCellSize = 1.25f; // Size of each fog tile in meters
    constexpr float kMaxVisRadius = 8.5f;   // Outer fog cutoff radius around magnet (meters)
    constexpr float kInnerVisRadius = 4.5f; // Radius where quick fade into fog begins (meters)
    constexpr float kFogR = 0.03f;
    constexpr float kFogG = 0.06f;
    constexpr float kFogB = 0.10f;

    struct Camera {
        b2Vec2 pos{ 0.0f, 0.0f }; // Bottom-left world coordinate of the camera viewport
    };

    Camera gCamera;

    struct Magnet {
        b2Body* body = nullptr;
        b2Vec2 pos{ 0.0f, 0.0f };
        b2Vec2 vel{ 0.0f, 0.0f };
        b2Vec2 acc{ 0.0f, 0.0f };
        b2Vec2 aimDir{ 1.0f, 0.0f };
        float dockPauseTimer = 0.0f;
        bool wasDockPaused = false;
        float repelPulseTimer = 0.0f; // Counts down from kRepelPulseDuration when repelling
    };

    struct BodyData {
        bool isMagnetic = false;
    };

    struct FishingLine {
        b2Body* anchor = nullptr;
        std::vector<b2Body*> segments;
        b2RevoluteJoint* tipJoint = nullptr;
        b2Vec2 tipAnchorLocal{ 0.0f, 0.0f };
        b2DistanceJoint* tensionJoint = nullptr;
        b2Body* attachedBody = nullptr; // Tracks whether it's attached to the magnet or a checkpoint
    };


    struct SandBed {
        b2Body* container = nullptr; // Static bottom support under this sand shelf
        std::vector<b2Body*> nodes;  // Dynamic top surface nodes
        float startX = 0.0f;
        float endX = 0.0f;
        float restY = kSandRestY;
        float floorY = kSandFloorY;
    };

    struct RockBox {
        b2Body* body = nullptr;
        float halfWidth = 0.0f;
        float halfHeight = 0.0f;
        float r = 0.28f;
        float g = 0.30f;
        float b = 0.35f;
    };

    struct Checkpoint {
        b2Body* sensorBody = nullptr;
        b2Vec2 pos{ 0.0f, 0.0f };
        int depositedCount = 0;
        bool unlocked = false;
        FishingLine nextLine; // Pre-spawned frozen line waiting at this checkpoint
    };

    struct Particle {
        b2Vec2 pos{ 0.0f, 0.0f };
        b2Vec2 vel{ 0.0f, 0.0f };
        float life = 0.0f;
        float maxLife = 1.0f;
        float sizePx = 4.0f;
    };

    float randomRange(float minVal, float maxVal) {
        static std::mt19937 rng(42);
        std::uniform_real_distribution<float> dist(minVal, maxVal);
        return dist(rng);
    }

    constexpr float kWorldWidth = kWindowWidth / kPixelsPerMeter;

    float metersToPixelsX(float xMeters) {
        return (xMeters - gCamera.pos.x) * kPixelsPerMeter;
    }

    float metersToPixelsY(float yMeters) {
        return kWindowHeight - (yMeters - gCamera.pos.y) * kPixelsPerMeter;
    }

    float pixelsToMetersX(float xPixels) {
        return (xPixels / kPixelsPerMeter) + gCamera.pos.x;
    }

    float pixelsToMetersY(float yPixels) {
        return ((kWindowHeight - yPixels) / kPixelsPerMeter) + gCamera.pos.y;
    }

    

    class SandContactListener : public b2ContactListener {
    public:
        explicit SandContactListener(std::vector<Particle>& particlesRef)
            : particles(particlesRef) {
        }

        void PostSolve(b2Contact* contact, const b2ContactImpulse* impulse) override {
            b2Fixture* fixA = contact->GetFixtureA();
            b2Fixture* fixB = contact->GetFixtureB();

            uint16 catA = fixA->GetFilterData().categoryBits;
            uint16 catB = fixB->GetFilterData().categoryBits;

            // Only trigger when one of the fixtures is a sand surface node
            if (catA != kCategorySand && catB != kCategorySand) {
                return;
            }

            // Read collision strength
            float normalImpulse = (impulse->count > 0) ? impulse->normalImpulses[0] : 0.0f;
            if (normalImpulse < kSandParticleMinImpulse) {
                return;
            }

            // Get exact world contact point and surface normal
            b2WorldManifold worldManifold;
            contact->GetWorldManifold(&worldManifold);
            b2Vec2 hitPoint = worldManifold.points[0];

            // Scale particle count and burst speed with impact force (clamped to avoid huge bursts)
            float strength = std::min(normalImpulse, 12.0f);
            int spawnCount = std::clamp(static_cast<int>(strength * 1.5f), 4, 18);

            for (int i = 0; i < spawnCount; ++i) {
                // Fan particles upward into the water (30° to 150°)
                float angle = randomRange(kPi * 0.15f, kPi * 0.85f);
                float speed = randomRange(0.8f, 1.5f + strength * 0.35f);

                Particle p;
                p.pos = hitPoint + b2Vec2(randomRange(-0.15f, 0.15f), 0.05f);
                p.vel.Set(speed * std::cos(angle), speed * std::sin(angle));
                p.maxLife = randomRange(0.6f, 1.4f);
                p.life = p.maxLife;
                p.sizePx = randomRange(3.0f, 6.5f);

                particles.push_back(p);
            }
        }

    private:
        std::vector<Particle>& particles;
    };

    void updateParticles(std::vector<Particle>& particles, float dt) {
        for (size_t i = 0; i < particles.size(); ) {
            Particle& p = particles[i];
            p.life -= dt;

            if (p.life <= 0.0f) {
                // Swap-and-pop removal for O(1) cleanup
                p.life = 0.0f;
                particles[i] = particles.back();
                particles.pop_back();
                continue;
            }

            // Underwater drag + gentle downward settling
            p.vel *= std::pow(0.08f, dt); // Smooth water resistance
            p.vel.y -= 0.45f * dt;        // Slow silt settling
            p.pos += dt * p.vel;

            ++i;
        }
    }

    void drawParticles(const std::vector<Particle>& particles) {
        for (const Particle& p : particles) {
            float lifeRatio = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
            // Shrink slightly as the silt disperses
            float currentSize = p.sizePx * (0.4f + 0.6f * lifeRatio);

            // Warm sandy silt color
            gfx::drawBox(metersToPixelsX(p.pos.x), metersToPixelsY(p.pos.y),
                currentSize, currentSize, 0.0f, 0.86f, 0.76f, 0.50f);
        }
    }

    void drawBoxBody(const b2Body* body, float halfWidth, float halfHeight, float r, float g,
        float b) {
        b2Vec2 position = body->GetPosition();
        gfx::drawBox(metersToPixelsX(position.x), metersToPixelsY(position.y),
            halfWidth * 2.0f * kPixelsPerMeter, halfHeight * 2.0f * kPixelsPerMeter,
            -body->GetAngle(), r, g, b);
    }

    b2Body* createStaticBox(b2World& world, float x, float y, float halfWidth, float halfHeight) {
        b2BodyDef bodyDef;
        bodyDef.position.Set(x, y);
        b2Body* body = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(halfWidth, halfHeight);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.friction = 0.6f;
        fixtureDef.filter.categoryBits = kCategoryGround;
        body->CreateFixture(&fixtureDef);

        return body;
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
        fixtureDef.filter.categoryBits = kCategoryGround; // Blocks magnet raycasts & snags fishing line
        rock.body->CreateFixture(&fixtureDef);

        return rock;
    }

    void drawRocks(const std::vector<RockBox>& rocks) {
        for (const RockBox& rock : rocks) {
            drawBoxBody(rock.body, rock.halfWidth, rock.halfHeight, rock.r, rock.g, rock.b);
        }
    }

    // A line is a thin box laid between two points.
    void drawLine(b2Vec2 start, b2Vec2 end, float r, float g, float b) {
        float x1 = metersToPixelsX(start.x);
        float y1 = metersToPixelsY(start.y);
        float x2 = metersToPixelsX(end.x);
        float y2 = metersToPixelsY(end.y);
        float dx = x2 - x1;
        float dy = y2 - y1;
        gfx::drawBox((x1 + x2) * 0.5f, (y1 + y2) * 0.5f, std::sqrt(dx * dx + dy * dy) + kLineThickness,
            kLineThickness, std::atan2(dy, dx), r, g, b);
    }

    void drawCircle(b2Vec2 center, float radius, float r, float g, float b) {
        float cx = metersToPixelsX(center.x);
        float cy = metersToPixelsY(center.y);
        float diameterPx = radius * 2.0f * kPixelsPerMeter;

        // Number of overlapping diameter slices (12 slices = smooth filled circle)
        constexpr int kSliceCount = 12;
        float sliceThicknessPx = (kPi * diameterPx) / (2.0f * kSliceCount) + 1.0f;

        for (int i = 0; i < kSliceCount; ++i) {
            float angle = (kPi * static_cast<float>(i)) / static_cast<float>(kSliceCount);
            gfx::drawBox(cx, cy, diameterPx, sliceThicknessPx, angle, r, g, b);
        }
    }

    void drawFishingLine(const FishingLine& line) {
        if (line.segments.empty() || !line.anchor) return;

        b2Vec2 prevPos = line.anchor->GetPosition();
        for (const b2Body* seg : line.segments) {
            b2Vec2 currPos = seg->GetPosition();
            drawLine(prevPos, currPos, 0.85f, 0.9f, 0.95f);
            prevPos = currPos;
        }

        if (line.attachedBody) {
            drawLine(prevPos, line.attachedBody->GetPosition(), 0.85f, 0.9f, 0.95f);
        }
    }

    void drawSandBed(const SandBed& bed) {
        if (bed.nodes.size() < 2) return;

        float bottomPxY = metersToPixelsY(bed.floorY - 0.5f);
        float startPxX = metersToPixelsX(bed.startX);
        float endPxX = metersToPixelsX(bed.endX);
        float spacingPx = (endPxX - startPxX) / static_cast<float>(bed.nodes.size() - 1);

        // 1. Fill sand columns clamped strictly within [startPxX, endPxX]
        for (size_t i = 0; i < bed.nodes.size(); ++i) {
            b2Vec2 pos = bed.nodes[i]->GetPosition();
            float surfaceY = pos.y + kSandNodeRadius;
            float topPxY = metersToPixelsY(surfaceY);
            float heightPx = std::max(0.0f, bottomPxY - topPxY);
            float centerPxY = topPxY + heightPx * 0.5f;

            float nodePxX = metersToPixelsX(pos.x);
            float colLeftPx = (i == 0) ? startPxX : std::max(startPxX, nodePxX - spacingPx * 0.5f);
            float colRightPx = (i == bed.nodes.size() - 1) ? endPxX : std::min(endPxX, nodePxX + spacingPx * 0.5f);
            float clampedWidthPx = std::max(0.0f, colRightPx - colLeftPx) + 0.5f;
            float clampedCenterPxX = (colLeftPx + colRightPx) * 0.5f;

            gfx::drawBox(clampedCenterPxX, centerPxY, clampedWidthPx, heightPx,
                0.0f, 0.76f, 0.65f, 0.42f);
        }

        // 2. Draw solid dark rock core matching the exact static collider bounds
        float shelfWidth = bed.endX - bed.startX;
        float coreBottomY = bed.floorY - 0.5f;
        float coreTopY = bed.restY - kSandNodeRadius * 0.5f;
        float coreCenterY = (coreBottomY + coreTopY) * 0.5f;
        float coreHeight = coreTopY - coreBottomY;
        float rockCenterX = (bed.startX + bed.endX) * 0.5f;

        gfx::drawBox(metersToPixelsX(rockCenterX), metersToPixelsY(coreCenterY),
            shelfWidth * kPixelsPerMeter, coreHeight * kPixelsPerMeter, 0.0f, 0.28f, 0.30f, 0.35f);

        // 3. Draw top sand crust line flush with the left and right edges
        for (size_t i = 0; i < bed.nodes.size() - 1; ++i) {
            b2Vec2 p1 = bed.nodes[i]->GetPosition();
            b2Vec2 p2 = bed.nodes[i + 1]->GetPosition();
            if (i == 0) p1.x = bed.startX;
            if (i + 1 == bed.nodes.size() - 1) p2.x = bed.endX;
            p1.y += kSandNodeRadius;
            p2.y += kSandNodeRadius;
            drawLine(p1, p2, 0.88f, 0.78f, 0.52f);
        }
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

    Magnet createMagnet(b2World& world, b2Vec2 startPos) {
        b2BodyDef bodyDef;
        bodyDef.type = b2_dynamicBody;   // Collides with static ground & walls
        bodyDef.position = startPos;
        bodyDef.gravityScale = 0.0f;     // Neutrally buoyant (won't sink)
        bodyDef.fixedRotation = false;   // Allow magnet to rotate toward mouse aim
        bodyDef.angularDamping = 10.0f;  // Prevents wild spinning when bumped
        bodyDef.bullet = true;           // Prevents tunneling at max speed
        b2Body* body = world.CreateBody(&bodyDef);

        b2CircleShape shape;
        shape.m_radius = kMagnetRadius;

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.density = 5.0f;       // Heavy enough not to get pushed around easily by small balls
        fixtureDef.friction = 0.2f;      // Low friction so it slides smoothly along ground/walls
        fixtureDef.filter.categoryBits = kCategoryBall;
        body->CreateFixture(&fixtureDef);

        Magnet magnet;
        magnet.body = body;
        magnet.pos = startPos;
        return magnet;
    }

    void updateMagnetVerlet(Magnet& magnet, const gfx::InputState& input, float dt) {
        // 1. Update aim direction toward mouse cursor
        b2Vec2 mouseWorldPos(pixelsToMetersX(input.mousePixelPos.x),
            pixelsToMetersY(input.mousePixelPos.y));
        b2Vec2 toMouse = mouseWorldPos - magnet.body->GetPosition();
        if (toMouse.LengthSquared() > 0.0001f) {
            toMouse.Normalize();
            magnet.aimDir = toMouse;
        }

        if (magnet.repelPulseTimer > 0.0f) {
            magnet.repelPulseTimer = std::max(0.0f, magnet.repelPulseTimer - dt);
        }

        // Rotate magnet body toward aimDir so welded objects orbit with it
        float targetAngle = std::atan2(magnet.aimDir.y, magnet.aimDir.x);
        float angleDiff = targetAngle - magnet.body->GetAngle();
        // Wrap angleDiff into [-pi, pi] so the magnet always takes the shortest turn
        while (angleDiff > kPi) angleDiff -= 2.0f * kPi;
        while (angleDiff < -kPi) angleDiff += 2.0f * kPi;

        constexpr float kMaxTurnSpeed = 18.0f; // rad/s
        float angularVel = std::clamp(angleDiff / dt, -kMaxTurnSpeed, kMaxTurnSpeed);
        magnet.body->SetAngularVelocity(angularVel);

        // Freeze linear movement while docked
        if (magnet.dockPauseTimer > 0.0f) {
            magnet.dockPauseTimer = std::max(0.0f, magnet.dockPauseTimer - dt);
            magnet.wasDockPaused = true;
            magnet.vel.SetZero();
            magnet.acc.SetZero();
            magnet.body->SetLinearVelocity(b2Vec2(0.0f, 0.0f));
            return;
        }

        // Launch downward right as the dock pause finishes
        if (magnet.wasDockPaused) {
            magnet.wasDockPaused = false;
            constexpr float kPostDockPlungeSpeed = -12.0f; // Adjust downward push strength (m/s)
            magnet.vel.Set(0.0f, kPostDockPlungeSpeed);
            magnet.body->SetLinearVelocity(magnet.vel);
        }


        // 2. Velocity Verlet Step 1: Half-step velocity & full-step position
        magnet.vel = magnet.body->GetLinearVelocity();

        b2Vec2 halfVel = magnet.vel + 0.5f * dt * magnet.acc;
        magnet.pos += dt * halfVel;

        // 3. Compute new acceleration (WASD thrust minus water drag)
        b2Vec2 thrust = kMagnetAccel * input.move;
        b2Vec2 drag = -kMagnetDrag * halfVel;
        b2Vec2 newAcc = thrust + drag;

        // 4. Velocity Verlet Step 2: Complete velocity update & clamp to max speed
        magnet.vel = halfVel + 0.5f * dt * newAcc;
        magnet.acc = newAcc;

        float speed = magnet.vel.Length();
        if (input.move.LengthSquared() > 0.0f && speed > kMagnetMaxSpeed) {
            magnet.vel *= (kMagnetMaxSpeed / speed);
        }

        // 5. Sync velocity with Box2D body
        magnet.body->SetLinearVelocity(magnet.vel);
    }


    class MagnetConeRayCallback : public b2RayCastCallback {
    public:
        b2Body* hitMagneticBody = nullptr;
        float closestFraction = 1.0f;

        float ReportFixture(b2Fixture* fixture, const b2Vec2& point,
            const b2Vec2& normal, float fraction) override {
            if (fixture->IsSensor()) {
                return -1.0f; // Ignore sensors
            }

            b2Body* body = fixture->GetBody();
            uint16 category = fixture->GetFilterData().categoryBits;

            // Walls block the ray completely at this distance
            if (category == kCategoryGround) {
                hitMagneticBody = nullptr;
                closestFraction = fraction;
                return fraction;
            }

            // Record magnetic bodies and clip the ray to their surface
            auto* data = reinterpret_cast<BodyData*>(body->GetUserData().pointer);
            if (data && data->isMagnetic) {
                hitMagneticBody = body;
                closestFraction = fraction;
                return fraction;
            }

            return -1.0f; // Ignore non-magnetic balls, sand, and fishing line
        }
    };

    void drawMagnetCone(const Magnet& magnet, bool active) {
        b2Vec2 origin = magnet.body->GetPosition();
        float baseAngle = std::atan2(magnet.aimDir.y, magnet.aimDir.x);
        float leftAngle = baseAngle + kMagnetConeHalfAngleRad;
        float rightAngle = baseAngle - kMagnetConeHalfAngleRad;
        constexpr int kArcSegments = 10;

        // 1. Outward Repel Shockwave (Right Click / E)
        if (magnet.repelPulseTimer > 0.0f) {
            // progress goes from 0.0 (just fired) -> 1.0 (reached outer edge)
            float progress = 1.0f - (magnet.repelPulseTimer / kRepelPulseDuration);
            float shockRadius = kMagnetRadius + progress * (kMagnetPullRadius - kMagnetRadius);

            // Bright cyan-white shockwave color
            float r = 0.55f;
            float g = 0.92f;
            float b = 1.00f;

            for (int i = 0; i < kArcSegments; ++i) {
                float t1 = static_cast<float>(i) / static_cast<float>(kArcSegments);
                float t2 = static_cast<float>(i + 1) / static_cast<float>(kArcSegments);
                float a1 = rightAngle + t1 * (leftAngle - rightAngle);
                float a2 = rightAngle + t2 * (leftAngle - rightAngle);

                b2Vec2 p1(origin.x + shockRadius * std::cos(a1),
                    origin.y + shockRadius * std::sin(a1));
                b2Vec2 p2(origin.x + shockRadius * std::cos(a2),
                    origin.y + shockRadius * std::sin(a2));
                drawLine(p1, p2, r, g, b);
            }
        }

        // 2. Idle aim indicator when not pulling
        if (!active) {
            if (magnet.repelPulseTimer <= 0.0f) {
                drawLine(origin, origin + 1.0f * magnet.aimDir, 0.35f, 0.65f, 0.90f);
            }
            return;
        }

        // 3. Faint outer cone guide rails while pulling
        b2Vec2 leftEnd(origin.x + kMagnetPullRadius * std::cos(leftAngle),
            origin.y + kMagnetPullRadius * std::sin(leftAngle));
        b2Vec2 rightEnd(origin.x + kMagnetPullRadius * std::cos(rightAngle),
            origin.y + kMagnetPullRadius * std::sin(rightAngle));
        drawLine(origin, leftEnd, 0.15f, 0.40f, 0.65f);
        drawLine(origin, rightEnd, 0.15f, 0.40f, 0.65f);

        // 4. Inward pulsing blue pull waves
        constexpr int kWaveCount = 4;
        constexpr float kPulseSpeed = 1.6f;
        float time = static_cast<float>(glfwGetTime()) * kPulseSpeed;

        for (int w = 0; w < kWaveCount; ++w) {
            float phase = std::fmod(time + static_cast<float>(w) / static_cast<float>(kWaveCount), 1.0f);
            float waveRadius = kMagnetPullRadius - phase * (kMagnetPullRadius - kMagnetRadius);

            float intensity = std::sin(phase * kPi);
            float r = 0.15f + 0.25f * intensity;
            float g = 0.50f + 0.40f * intensity;
            float b = 0.85f + 0.15f * intensity;

            for (int i = 0; i < kArcSegments; ++i) {
                float t1 = static_cast<float>(i) / static_cast<float>(kArcSegments);
                float t2 = static_cast<float>(i + 1) / static_cast<float>(kArcSegments);
                float a1 = rightAngle + t1 * (leftAngle - rightAngle);
                float a2 = rightAngle + t2 * (leftAngle - rightAngle);

                b2Vec2 p1(origin.x + waveRadius * std::cos(a1),
                    origin.y + waveRadius * std::sin(a1));
                b2Vec2 p2(origin.x + waveRadius * std::cos(a2),
                    origin.y + waveRadius * std::sin(a2));
                drawLine(p1, p2, r, g, b);
            }
        }
    }




    std::vector<b2Body*> findMagneticTargetsInCone(b2World& world, const Magnet& magnet) {
        std::vector<b2Body*> targets;
        b2Vec2 origin = magnet.body->GetPosition();
        float baseAngle = std::atan2(magnet.aimDir.y, magnet.aimDir.x);

        for (int i = 0; i < kMagnetRayCount; ++i) {
            float t = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(kMagnetRayCount - 1);
            float rayAngle = baseAngle + t * kMagnetConeHalfAngleRad;

            b2Vec2 endPoint(origin.x + kMagnetPullRadius * std::cos(rayAngle),
                origin.y + kMagnetPullRadius * std::sin(rayAngle));

            MagnetConeRayCallback callback;
            world.RayCast(&callback, origin, endPoint);

            if (callback.hitMagneticBody != nullptr) {
                if (std::find(targets.begin(), targets.end(), callback.hitMagneticBody) == targets.end()) {
                    targets.push_back(callback.hitMagneticBody);
                }
            }
        }

        return targets;
    }


    void applyMagnetField(b2World& world, Magnet& magnet,
        std::vector<b2Joint*>& attachedJoints, const gfx::InputState& input) {
        b2Vec2 magnetPos = magnet.body->GetPosition();

        // 1. PUNT / REPEL (Right Click or E)
        if (input.repelTriggered) {
            magnet.repelPulseTimer = kRepelPulseDuration;
            if (!attachedJoints.empty()) {
                for (b2Joint* joint : attachedJoints) {
                    b2Body* heldBody = joint->GetBodyB();
                    world.DestroyJoint(joint);

                    // Launch straight along mouse aim direction from the front of the magnet
                    b2Vec2 launchPos = magnetPos + (kMagnetRadius + kBallRadius + 0.05f) * magnet.aimDir;
                    heldBody->SetTransform(launchPos, heldBody->GetAngle());
                    heldBody->SetLinearVelocity(magnet.vel);
                    heldBody->ApplyLinearImpulseToCenter(kMagnetPuntImpulse * magnet.aimDir, true);
                }
                attachedJoints.clear();
                return;
            }
            else {
                // Repel only bodies hit by the ±15° mouse-aimed ray fan
                std::vector<b2Body*> targets = findMagneticTargetsInCone(world, magnet);
                for (b2Body* target : targets) {
                    float dist = (target->GetPosition() - magnetPos).Length();
                    float falloff = std::max(0.0f, 1.0f - (dist / kMagnetPullRadius));
                    target->ApplyLinearImpulseToCenter((kMagnetPuntImpulse * falloff) * magnet.aimDir, true);
                }
                return;
            }
        }

        // 2. DROP GENTLY (Neither pull nor repel active)
        if (!input.pullActive) {
            for (b2Joint* joint : attachedJoints) {
                world.DestroyJoint(joint);
            }
            attachedJoints.clear();
            return;
        }

        // 3. PULL & HOLD (Only bodies hit by the ±15° mouse-aimed ray fan)
        std::vector<b2Body*> targets = findMagneticTargetsInCone(world, magnet);
        for (b2Body* target : targets) {
            bool alreadyAttached = false;
            for (b2Joint* joint : attachedJoints) {
                if (joint->GetBodyB() == target) {
                    alreadyAttached = true;
                    break;
                }
            }
            if (alreadyAttached) continue;

            b2Vec2 targetPos = target->GetPosition();
            b2Vec2 toMagnet = magnetPos - targetPos;
            float dist = toMagnet.Length();

            if (dist <= kMagnetSnapDist) {
                b2WeldJointDef weldDef;
                weldDef.Initialize(magnet.body, target, targetPos);
                weldDef.collideConnected = false;
                attachedJoints.push_back(world.CreateJoint(&weldDef));
                continue;
            }

            if (dist > 0.001f) {
                toMagnet.Normalize();
                float falloff = std::max(0.0f, 1.0f - (dist / kMagnetPullRadius));
                target->ApplyForceToCenter((kMagnetPullStrength * falloff) * toMagnet, true);
            }
        }
    }

    void attachFishingLineTip(b2World& world, FishingLine& line, b2Body* targetBody, b2Vec2 anchorPos) {
        if (line.segments.empty() || !targetBody) return;

        b2Body* lastSeg = line.segments.back();

        b2RevoluteJointDef tipRevDef;
        tipRevDef.bodyA = lastSeg;
        tipRevDef.bodyB = targetBody;
        tipRevDef.localAnchorA = line.tipAnchorLocal;
        tipRevDef.localAnchorB.Set(0.0f, 0.0f);
        tipRevDef.collideConnected = false;
        line.tipJoint = static_cast<b2RevoluteJoint*>(world.CreateJoint(&tipRevDef));

        line.attachedBody = targetBody;
    }

    void detachFishingLineTip(b2World& world, FishingLine& line) {
        if (line.tipJoint) {
            world.DestroyJoint(line.tipJoint);
            line.tipJoint = nullptr;
        }
        if (line.tensionJoint) {
            world.DestroyJoint(line.tensionJoint);
            line.tensionJoint = nullptr;
        }
        line.attachedBody = nullptr;
    }

    void setFishingLineFrozen(FishingLine& line, bool frozen) {
        b2BodyType targetType = frozen ? b2_staticBody : b2_dynamicBody;
        for (b2Body* seg : line.segments) {
            seg->SetType(targetType);
            if (!frozen) {
                seg->SetAwake(true);
            }
        }
    }

    FishingLine createFishingLine(b2World& world, b2Vec2 anchorPos, b2Body* targetBody) {
        FishingLine line;

        b2BodyDef anchorDef;
        anchorDef.position = anchorPos;
        line.anchor = world.CreateBody(&anchorDef);

        b2PolygonShape segShape;
        segShape.SetAsBox(kLineSegmentHalfThick, kLineSegmentHalfLen);

        b2FixtureDef segFixture;
        segFixture.shape = &segShape;
        segFixture.density = 0.5f;   // Heavy enough to resist magnet tension without stretching
        segFixture.friction = 0.3f;  // Slight grip on rock corners
        segFixture.filter.categoryBits = kCategoryLine;
        segFixture.filter.maskBits = kCategoryGround | kCategorySand;

        b2Body* prevBody = line.anchor;
        b2Vec2 prevAnchorLocal(0.0f, 0.0f);

        float segFullLen = kLineSegmentHalfLen * 2.0f;
        float currentAngle = 0.0f;
        b2Vec2 prevJointWorld = anchorPos;

        for (int i = 0; i < kLineSegments; ++i) {
            float coilRadius = 0.25f + (0.60f * static_cast<float>(i) / static_cast<float>(kLineSegments));
            float dTheta = segFullLen / std::max(coilRadius, 0.25f);
            currentAngle += dTheta;

            b2Vec2 nextJointWorld(anchorPos.x + coilRadius * std::cos(currentAngle),
                anchorPos.y + coilRadius * std::sin(currentAngle));

            b2Vec2 segVec = nextJointWorld - prevJointWorld;
            b2Vec2 segCenter = prevJointWorld + 0.5f * segVec;
            float segAngle = std::atan2(segVec.y, segVec.x) + (kPi * 0.5f);

            b2BodyDef segDef = makeUnderwaterBodyDef(segCenter, 0.05f);
            segDef.bullet = true;        // Prevents segments from tunneling through rock corners
            segDef.angle = segAngle;
            segDef.linearDamping = 2.0f;

            b2Body* segment = world.CreateBody(&segDef);
            segment->CreateFixture(&segFixture);
            line.segments.push_back(segment);

            b2RevoluteJointDef revDef;
            revDef.bodyA = prevBody;
            revDef.bodyB = segment;
            revDef.localAnchorA = prevAnchorLocal;
            revDef.localAnchorB.Set(0.0f, kLineSegmentHalfLen);
            revDef.collideConnected = false;
            world.CreateJoint(&revDef);

            prevBody = segment;
            prevAnchorLocal.Set(0.0f, -kLineSegmentHalfLen);
            prevJointWorld = nextJointWorld;
        }

        line.tipAnchorLocal = prevAnchorLocal;

        if (targetBody != nullptr) {
            attachFishingLineTip(world, line, targetBody, anchorPos);
        }

        return line;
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

        // Left shaft wall (from surface all the way to the Depths)
        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(-0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        // Right shaft wall
        boxShape.SetAsBox(0.5f, halfHeight, b2Vec2(kWorldWidth + 0.5f, midY), 0.0f);
        walls->CreateFixture(&wallFix);

        // Bottom-most floor at the very bottom of the Depths
        boxShape.SetAsBox(kWorldWidth * 0.5f, 0.5f, b2Vec2(kWorldWidth * 0.5f, bottomY - 0.5f), 0.0f);
        walls->CreateFixture(&wallFix);
    }

    SandBed createSandBed(b2World& world, float startX, float endX, float restY,
        float thickness = kDefaultSandThickness) {
        SandBed bed;
        bed.startX = startX;
        bed.endX = endX;
        bed.restY = restY;
        // Since drawSandBed and coreBottomY use (floorY - 0.5f), this sets exact total thickness:
        bed.floorY = (restY - thickness) + 0.5f;

        float width = endX - startX;
        float centerX = (startX + endX) * 0.5f;

        // 1. Static rock/packed-sand core underneath the top deformable sand layer
        // Spans from (floorY - 0.5f) all the way up to (restY - kSandNodeRadius * 0.5f)
        // so nothing can slip sideways underneath the sand bed at cave openings
        b2BodyDef containerDef;
        containerDef.position.Set(0.0f, 0.0f);
        bed.container = world.CreateBody(&containerDef);

        float coreBottomY = bed.floorY - 0.5f;
        float coreTopY = restY - kSandNodeRadius * 0.5f;
        float coreCenterY = (coreBottomY + coreTopY) * 0.5f;
        float coreHalfHeight = (coreTopY - coreBottomY) * 0.5f;

        b2PolygonShape boxShape;
        b2FixtureDef wallFix;
        wallFix.shape = &boxShape;
        wallFix.friction = 0.8f;
        wallFix.filter.categoryBits = kCategoryGround;

        boxShape.SetAsBox(width * 0.5f, coreHalfHeight, b2Vec2(centerX, coreCenterY), 0.0f);
        bed.container->CreateFixture(&wallFix);

        // 2. Spawn sand nodes inset by kSandNodeRadius so circle edges stay flush with [startX, endX]
        float insetStartX = startX + kSandNodeRadius;
        float insetEndX = endX - kSandNodeRadius;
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
            b2BodyDef nodeDef = makeUnderwaterBodyDef(b2Vec2(x, restY), 0.0f);
            nodeDef.linearDamping = kSandLinearDamping;
            nodeDef.fixedRotation = true;

            b2Body* node = world.CreateBody(&nodeDef);
            node->CreateFixture(&nodeFix);
            bed.nodes.push_back(node);

            b2PrismaticJointDef prismDef;
            prismDef.Initialize(bed.container, node, node->GetPosition(), b2Vec2(0.0f, 1.0f));
            prismDef.enableLimit = true;
            prismDef.lowerTranslation = -(restY - (bed.floorY + 0.5f + kSandNodeRadius));
            prismDef.upperTranslation = 1.5f;
            world.CreateJoint(&prismDef);
        }

        // 3. Connect adjacent nodes with damped springs
        for (int i = 0; i < nodeCount - 1; ++i) {
            b2DistanceJointDef springDef;
            springDef.Initialize(bed.nodes[i], bed.nodes[i + 1],
                bed.nodes[i]->GetPosition(), bed.nodes[i + 1]->GetPosition());
            b2LinearStiffness(springDef.stiffness, springDef.damping,
                kSandSpringHz, kSandDampingRatio,
                bed.nodes[i], bed.nodes[i + 1]);
            springDef.collideConnected = false;
            world.CreateJoint(&springDef);
        }

        // Pin both shelf ends to the static shelf container
        auto pinEdgeNode = [&](b2Body* edgeNode) {
            b2DistanceJointDef edgeSpring;
            edgeSpring.Initialize(bed.container, edgeNode,
                edgeNode->GetPosition(), edgeNode->GetPosition());
            b2LinearStiffness(edgeSpring.stiffness, edgeSpring.damping,
                kSandSpringHz, kSandDampingRatio,
                bed.container, edgeNode);
            world.CreateJoint(&edgeSpring);
            };
        pinEdgeNode(bed.nodes.front());
        pinEdgeNode(bed.nodes.back());

        return bed;
    }

    void updateSandBed(SandBed& bed) {
        for (b2Body* node : bed.nodes) {
            float displacement = bed.restY - node->GetPosition().y;
            if (std::abs(displacement) > 0.001f) {
                node->ApplyForceToCenter(b2Vec2(0.0f, displacement * kSandRestoreStiffness), true);
            }
        }
    }

    Checkpoint createCheckpoint(b2World& world, b2Vec2 zonePos) {
        Checkpoint cp;
        cp.pos = zonePos;

        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position = zonePos;
        cp.sensorBody = world.CreateBody(&bodyDef);

        b2PolygonShape shape;
        shape.SetAsBox(kCheckpointHalfWidth, kCheckpointHalfHeight);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &shape;
        fixtureDef.isSensor = true;
        fixtureDef.filter.categoryBits = kCategorySensor;
        cp.sensorBody->CreateFixture(&fixtureDef);

        // Pre-spawn frozen line coiled at the checkpoint center
        cp.nextLine = createFishingLine(world, zonePos, nullptr);
        setFishingLineFrozen(cp.nextLine, true);

        return cp;
    }

    void destroyFishingLine(b2World& world, FishingLine& line) {
        if (line.tensionJoint) {
            world.DestroyJoint(line.tensionJoint);
            line.tensionJoint = nullptr;
        }
        for (b2Body* seg : line.segments) {
            world.DestroyBody(seg); // Destroying segment bodies automatically destroys their RevoluteJoints
        }
        line.segments.clear();

        if (line.anchor) {
            world.DestroyBody(line.anchor);
            line.anchor = nullptr;
        }
    }

    void updateCheckpoint(b2World& world, Checkpoint& cp, std::vector<b2Body*>& balls,
        std::vector<b2Joint*>& attachedJoints, std::vector<FishingLine>& fishingLines,
        Magnet& magnet) {
        if (cp.unlocked) return;

        std::vector<b2Body*> toDeposit;

        for (b2ContactEdge* edge = cp.sensorBody->GetContactList(); edge; edge = edge->next) {
            if (!edge->contact->IsTouching()) continue;

            b2Body* other = edge->other;
            auto* data = reinterpret_cast<BodyData*>(other->GetUserData().pointer);
            if (data && data->isMagnetic) {
                if (std::find(toDeposit.begin(), toDeposit.end(), other) == toDeposit.end()) {
                    toDeposit.push_back(other);
                }
            }
        }

        for (b2Body* ball : toDeposit) {
            for (auto it = attachedJoints.begin(); it != attachedJoints.end(); ) {
                if ((*it)->GetBodyB() == ball) {
                    world.DestroyJoint(*it);
                    it = attachedJoints.erase(it);
                }
                else {
                    ++it;
                }
            }

            balls.erase(std::remove(balls.begin(), balls.end(), ball), balls.end());
            world.DestroyBody(ball);

            cp.depositedCount++;
        }

        if (cp.depositedCount >= kCheckpointRequiredTrash) {
            b2Vec2 magPos = magnet.body->GetPosition();
            b2Vec2 toCenter = cp.pos - magPos;
            float distToCenter = toCenter.Length();

            bool insideSensor = (std::abs(toCenter.x) <= kCheckpointHalfWidth &&
                std::abs(toCenter.y) <= kCheckpointHalfHeight);

            if (distToCenter <= kCheckpointCenterRadius) {
                cp.unlocked = true;

                magnet.body->SetTransform(cp.pos, magnet.body->GetAngle());
                magnet.body->SetLinearVelocity(b2Vec2(0.0f, 0.0f));
                magnet.pos = cp.pos;
                magnet.vel.SetZero();
                magnet.acc.SetZero();
                magnet.dockPauseTimer = 1.5f;

                // 1. Detach old line from magnet and attach its tip to the checkpoint
                FishingLine& currentLine = fishingLines.back();
                detachFishingLineTip(world, currentLine);
                attachFishingLineTip(world, currentLine, cp.sensorBody, currentLine.anchor->GetPosition());

                // 2. Unfreeze checkpoint's waiting line, attach it to the magnet, and add to vector
                setFishingLineFrozen(cp.nextLine, false);
                attachFishingLineTip(world, cp.nextLine, magnet.body, cp.pos);
                fishingLines.push_back(std::move(cp.nextLine));
            }
            else if (insideSensor && distToCenter > 0.001f) {
                toCenter.Normalize();
                constexpr float kDockPullSpeed = 2.0f;
                b2Vec2 currentVel = magnet.body->GetLinearVelocity();
                b2Vec2 targetVel = kDockPullSpeed * toCenter;
                magnet.body->SetLinearVelocity(0.9f * currentVel + 0.1f * targetVel);
            }
        }
    }


    void drawCheckpoint(const Checkpoint& cp) {
        bool readyToUnlock = (!cp.unlocked && cp.depositedCount >= kCheckpointRequiredTrash);

        float r = cp.unlocked ? 0.2f : (readyToUnlock ? 0.2f : 0.95f);
        float g = cp.unlocked ? 0.9f : (readyToUnlock ? 0.8f : 0.75f);
        float b = cp.unlocked ? 0.4f : (readyToUnlock ? 1.0f : 0.2f);

        b2Vec2 tl(cp.pos.x - kCheckpointHalfWidth, cp.pos.y + kCheckpointHalfHeight);
        b2Vec2 tr(cp.pos.x + kCheckpointHalfWidth, cp.pos.y + kCheckpointHalfHeight);
        b2Vec2 br(cp.pos.x + kCheckpointHalfWidth, cp.pos.y - kCheckpointHalfHeight);
        b2Vec2 bl(cp.pos.x - kCheckpointHalfWidth, cp.pos.y - kCheckpointHalfHeight);

        // Draw deposit zone outline
        drawLine(tl, tr, r, g, b);
        drawLine(tr, br, r, g, b);
        drawLine(br, bl, r, g, b);
        drawLine(bl, tl, r, g, b);

        // Draw center docking ring when 5 trash are submitted
        if (readyToUnlock) {
            drawCircle(cp.pos, kCheckpointCenterRadius, 0.2f, 0.9f, 1.0f);
            drawCircle(cp.pos, 0.1f, 0.2f, 0.9f, 1.0f); // Optional bullseye dot in center
        }

        // Draw 5 progress pips above the checkpoint
        float pipSpacing = 0.45f;
        float startX = cp.pos.x - ((kCheckpointRequiredTrash - 1) * pipSpacing * 0.5f);
        float pipY = cp.pos.y + kCheckpointHalfHeight + 0.45f;

        for (int i = 0; i < kCheckpointRequiredTrash; ++i) {
            b2Vec2 pipPos(startX + i * pipSpacing, pipY);
            if (i < cp.depositedCount) {
                drawCircle(pipPos, 0.14f, 0.2f, 1.0f, 0.45f); // Filled green pip
            }
            else {
                drawCircle(pipPos, 0.14f, 0.45f, 0.45f, 0.5f); // Empty gray pip
            }
        }
    }

    void updateCamera(Camera& cam, const Magnet& magnet, const std::vector<FishingLine>& fishingLines, float dt) {
        b2Vec2 magnetPos = magnet.body->GetPosition();
        float targetCenterY = magnetPos.y;

        if (!fishingLines.empty() && fishingLines.back().anchor != nullptr) {
            float dyToAnchor = fishingLines.back().anchor->GetPosition().y - magnetPos.y;
            float anchorBiasY = std::clamp(0.2f * dyToAnchor, -4.0f, 4.0f);
            targetCenterY += anchorBiasY;
        }

        float desiredBottomY = targetCenterY - kViewHeight * 0.5f;

        // Lock X to 0.0f, never go higher than kCameraStartY (0.0f), and clamp at bottom depth
        cam.pos.x = kCameraStartX;
        desiredBottomY = std::clamp(desiredBottomY, kCameraMinY, kCameraStartY);

        float smoothFactor = 1.0f - std::exp(-6.0f * dt);
        cam.pos.y += smoothFactor * (desiredBottomY - cam.pos.y);
    }

    void drawOffscreenAnchorIndicator(const std::vector<FishingLine>& fishingLines) {
        if (fishingLines.empty() || fishingLines.back().anchor == nullptr) return;

        b2Vec2 anchorPos = fishingLines.back().anchor->GetPosition();
        float px = metersToPixelsX(anchorPos.x);
        float py = metersToPixelsY(anchorPos.y);

        // Only draw if anchor is outside the visible screen
        if (px >= 0.0f && px <= static_cast<float>(kWindowWidth) &&
            py >= 0.0f && py <= static_cast<float>(kWindowHeight)) {
            return;
        }

        float marginPx = 28.0f;
        float clampedPx = std::clamp(px, marginPx, static_cast<float>(kWindowWidth) - marginPx);
        float clampedPy = std::clamp(py, marginPx, static_cast<float>(kWindowHeight) - marginPx);

        b2Vec2 indicatorWorld(pixelsToMetersX(clampedPx), pixelsToMetersY(clampedPy));
        drawCircle(indicatorWorld, 0.25f, 1.0f, 0.85f, 0.3f); // Gold buoy indicator at screen edge
    }

    struct CurrentParticle {
        float theta = 0.0f;       // Angle around the ellipse (radians)
        float trackScale = 0.75f; // Radial band inside the loop (0.55 to 0.95)
        float alpha = 0.7f;       // Brightness variation
    };

    struct CurrentZone {
        b2Vec2 center{ 0.0f, 0.0f };
        float radiusX = 3.0f;
        float radiusY = 3.0f;
        float flowSpeed = 3.5f;   // Target drift speed along the loop (m/s)
        float grip = 3.5f;        // How smoothly the stream guides objects into the track
        bool counterClockwise = true;
        std::vector<CurrentParticle> streamParticles;
    };

    void initCurrentZoneParticles(CurrentZone& zone, int count = 28) {
        zone.streamParticles.clear();
        zone.streamParticles.reserve(count);
        for (int i = 0; i < count; ++i) {
            CurrentParticle p;
            p.theta = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(count) + randomRange(-0.1f, 0.1f);
            p.trackScale = randomRange(0.55f, 0.95f);
            p.alpha = randomRange(0.45f, 0.95f);
            zone.streamParticles.push_back(p);
        }
    }

    void applyCurrentToBody(b2Body* body, const CurrentZone& zone, float dt) {
        if (!body || body->GetType() != b2_dynamicBody) return;

        b2Vec2 rel = body->GetPosition() - zone.center;
        float nx = rel.x / zone.radiusX;
        float ny = rel.y / zone.radiusY;
        float normDist = std::sqrt(nx * nx + ny * ny);

        // Outside the outer boundary or dead-center
        if (normDist > 1.0f || normDist < 0.001f) return;

        // 1. Tangent direction along the ellipse loop
        b2Vec2 tangent(-ny * zone.radiusX, nx * zone.radiusY);
        if (!zone.counterClockwise) {
            tangent = -tangent;
        }
        tangent.Normalize();

        // 2. Radial correction toward the main current track (75% of outer radius)
        // Pushes inward if near the outer edge, pushes outward if near the center
        b2Vec2 radialOut(nx / zone.radiusX, ny / zone.radiusY);
        radialOut.Normalize();
        float trackOffset = normDist - 0.75f; // Positive = too far out, Negative = too far in
        b2Vec2 radialCorrection = -std::clamp(trackOffset * 2.0f, -0.6f, 0.6f) * radialOut;

        // 3. Desired stream velocity along the loop
        b2Vec2 desiredFlowVel = zone.flowSpeed * (tangent + radialCorrection);

        // 4. Gently steer current velocity toward desiredFlowVel (never flings)
        b2Vec2 currentVel = body->GetLinearVelocity();
        float blend = 1.0f - std::exp(-zone.grip * dt);
        b2Vec2 newVel = currentVel + blend * (desiredFlowVel - currentVel);
        body->SetLinearVelocity(newVel);
    }


    void updateCurrentZones(std::vector<CurrentZone>& zones,
        Magnet& magnet,
        const std::vector<b2Body*>& balls,
        float dt) {
        for (CurrentZone& zone : zones) {
            // 1. Steer physical bodies
            applyCurrentToBody(magnet.body, zone, dt);
            for (b2Body* ball : balls) {
                applyCurrentToBody(ball, zone, dt);
            }

            // 2. Advance visual stream particles along the elliptical path
            float avgRadius = 0.5f * (zone.radiusX + zone.radiusY);
            float angularSpeed = zone.flowSpeed / std::max(avgRadius, 0.5f);
            float dirSign = zone.counterClockwise ? 1.0f : -1.0f;

            for (CurrentParticle& p : zone.streamParticles) {
                p.theta += dirSign * angularSpeed * dt;
                if (p.theta > 2.0f * kPi) p.theta -= 2.0f * kPi;
                if (p.theta < 0.0f) p.theta += 2.0f * kPi;
            }
        }
        magnet.vel = magnet.body->GetLinearVelocity();
    }


    void drawCurrentZones(const std::vector<CurrentZone>& zones) {
        for (const CurrentZone& zone : zones) {
            float dirSign = zone.counterClockwise ? 1.0f : -1.0f;
            float avgRadius = 0.5f * (zone.radiusX + zone.radiusY);
            // Streak angular length proportional to flowSpeed (~0.45m long streaks)
            float streakArc = (0.45f / std::max(avgRadius, 0.5f)) * dirSign;

            for (const CurrentParticle& p : zone.streamParticles) {
                float rx = zone.radiusX * p.trackScale;
                float ry = zone.radiusY * p.trackScale;

                float tailTheta = p.theta - streakArc;
                b2Vec2 tailPos(zone.center.x + rx * std::cos(tailTheta),
                    zone.center.y + ry * std::sin(tailTheta));
                b2Vec2 headPos(zone.center.x + rx * std::cos(p.theta),
                    zone.center.y + ry * std::sin(p.theta));

                // Cool aerated underwater stream color (soft cyan-blue)
                float r = 0.45f * p.alpha;
                float g = 0.80f * p.alpha;
                float b = 0.95f * p.alpha;
                drawLine(tailPos, headPos, r, g, b);
            }
        }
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

        // 1. Tall Left Sand Plateau (custom thickness = 19.5m so it reaches all the way down to y = 0.0f)
        sandBeds.push_back(createSandBed(world, 0.0f, 12.5f, 19.5f, 19.5f));

        // 2. Bottom Split Sand Bed (uses standard thickness)
        sandBeds.push_back(createSandBed(world, 12.5f, kCaveEntranceStartX, kSandRestY));
        sandBeds.push_back(createSandBed(world, kCaveEntranceEndX, kWorldWidth, kSandRestY));

        // 3. Top-Right Elevated Sand Shelf (uses standard thickness)
        sandBeds.push_back(createSandBed(world, 19.5f, kWorldWidth, 19.5f));

        // 4. Mid-Left Sand Shelf (uses standard thickness)
        sandBeds.push_back(createSandBed(world, 12.5f, 24.0f, 13.0f));

        // 5. Lower-Middle Sand Shelf (uses standard thickness)
        sandBeds.push_back(createSandBed(world, 15.0f, 22.0f, 8.0f));

        // 6. Small Right Wall Sand Ledge (uses standard thickness)
        sandBeds.push_back(createSandBed(world, 34.0f, kWorldWidth, 11.0f));

        // 7. Gray Rock Structures:
        // L-shaped rock hook hanging under the Mid-Left Sand Shelf (holds Trash #4)
        rocks.push_back(createRockBox(world, 18.2f, 11.0f, 0.65f, 1.0f));  // Vertical stem
        rocks.push_back(createRockBox(world, 17.3f, 10.0f, 1.55f, 0.25f)); // Horizontal lip

        // Tall vertical gray rock pillar next to the lower sand shelf
        rocks.push_back(createRockBox(world, 22.8f, 5.75f, 0.8f, 2.5f));

        // 8. Four Alternating Vertical Current Loops above the Top-Right Sand Shelf
        // Alternating Clockwise (false) and Counter-Clockwise (true) so adjacent edges flow together
        constexpr float loopStartX = 22.8f;
        constexpr float loopSpacingX = 3.3f;
        constexpr float loopCenterY = 23.3f;
        for (int i = 0; i < 4; ++i) {
            bool ccw = (i % 2 == 1); // Loop 0: CW, Loop 1: CCW, Loop 2: CW, Loop 3: CCW
            currentZones.push_back(CurrentZone{
                .center = b2Vec2(loopStartX + i * loopSpacingX, loopCenterY),
                .radiusX = 1.55f,
                .radiusY = 3.5f,
                .flowSpeed = 3.8f,
                .grip = 3.8f,
                .counterClockwise = ccw
                });
            initCurrentZoneParticles(currentZones.back(), 24);
        }

        // 9. Place the 5 Magnetic Trash Pieces matching your sketch:
        spawnTrash(5.5f, 20.5f, true);   // #1: Atop the tall left sand plateau
        spawnTrash(36.0f, 19.8f, true);  // #2: Past the 4 alternating currents on the upper-right shelf
        spawnTrash(35.8f, 12.3f, true);  // #3: On the small right wall sand ledge
        spawnTrash(16.4f, 8.8f, true);   // #4: Tucked inside the gray L-hook
        spawnTrash(18.5f, 3.8f, true);   // #5: Tucked under the lower thin sand shelf

        // 10. Checkpoint filling the bottom-right chute opening
        outCavesCheckpoint = createCheckpoint(world, b2Vec2(kCaveEntranceCenterX, kSandRestY));
    }


    void updateSceneLighting(const Magnet& magnet,
        const Checkpoint& cavesCheckpoint,
        const std::vector<b2Body*>& balls,
        bool magnetPulling) {
        // 1. Depth-based ambient light: bright in Shallows (y >= 0), dark in Caves & Depths
        float depthRatio = std::clamp(-gCamera.pos.y / (-kCameraMinY), 0.0f, 1.0f);
        float ambientR = 0.85f - 0.72f * depthRatio; // 0.85 in Shallows -> 0.13 in Depths
        float ambientG = 0.92f - 0.76f * depthRatio; // 0.92 in Shallows -> 0.16 in Depths
        float ambientB = 1.00f - 0.75f * depthRatio; // 1.00 in Shallows -> 0.25 in Depths

        // Also darken the water background color smoothly as you descend
        glClearColor(0.18f * ambientR, 0.32f * ambientG, 0.38f * ambientB, 1.0f);

        std::vector<gfx::Light2D> lights;
        lights.reserve(16);

        b2Vec2 magPos = magnet.body->GetPosition();
        float magPxX = metersToPixelsX(magPos.x);
        float magPxY = metersToPixelsY(magPos.y);

        // 2. Magnet personal halo (soft 360° glow around the player)
        lights.push_back(gfx::Light2D{
            .x = magPxX,
            .y = magPxY,
            .radius = 4.5f * kPixelsPerMeter,
            .r = 0.45f, .g = 0.80f, .b = 1.0f,
            .intensity = 0.65f,
            .coneCos = -1.0f // Point light
            });

        // 3. Magnet directional spotlight beam (brighter & wider when pulling!)
        float beamRangeMeters = magnetPulling ? (kMagnetPullRadius * 1.6f) : (kMagnetPullRadius * 1.1f);
        float beamHalfAngleRad = magnetPulling ? (kMagnetConeHalfAngleRad * 1.3f) : (22.0f * kPi / 180.0f);
        lights.push_back(gfx::Light2D{
            .x = magPxX,
            .y = magPxY,
            .radius = beamRangeMeters * kPixelsPerMeter,
            .r = 0.65f, .g = 0.92f, .b = 1.0f,
            .intensity = magnetPulling ? 1.35f : 0.85f,
            .dirX = magnet.aimDir.x,
            .dirY = -magnet.aimDir.y, // Flip Y for screen pixel space
            .coneCos = std::cos(beamHalfAngleRad)
            });

        // 4. Checkpoint beacon glow
        lights.push_back(gfx::Light2D{
            .x = metersToPixelsX(cavesCheckpoint.pos.x),
            .y = metersToPixelsY(cavesCheckpoint.pos.y),
            .radius = 5.5f * kPixelsPerMeter,
            .r = cavesCheckpoint.unlocked ? 0.3f : 1.0f,
            .g = cavesCheckpoint.unlocked ? 1.0f : 0.75f,
            .b = cavesCheckpoint.unlocked ? 0.5f : 0.25f,
            .intensity = 0.95f,
            .coneCos = -1.0f
            });

        // 5. Subtle red/orange glint on magnetic trash so players can spot it in dark caves
        for (const b2Body* ball : balls) {
            if (lights.size() >= 16) break;
            auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
            if (data && data->isMagnetic) {
                b2Vec2 bPos = ball->GetPosition();
                lights.push_back(gfx::Light2D{
                    .x = metersToPixelsX(bPos.x),
                    .y = metersToPixelsY(bPos.y),
                    .radius = 2.0f * kPixelsPerMeter,
                    .r = 1.0f, .g = 0.35f, .b = 0.30f,
                    .intensity = 0.55f,
                    .coneCos = -1.0f
                    });
            }
        }

        gfx::setLighting(ambientR, ambientG, ambientB, lights);
    }

    class ShadowRayCallback : public b2RayCastCallback {
    public:
        b2Vec2 hitPoint{ 0.0f, 0.0f };
        float closestFraction = 1.0f;

        float ReportFixture(b2Fixture* fixture, const b2Vec2& point,
            const b2Vec2& normal, float fraction) override {
            if (fixture->IsSensor()) return -1.0f;

            // Only solid rock/ground walls cast hard shadows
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
        const std::vector<SandBed>& sandBeds) {
        std::vector<float> angles;
        angles.reserve(rocks.size() * 12 + sandBeds.size() * 12 + 48);

        // 1. Add 36 evenly spaced ring angles so open-water visibility forms a smooth circle
        constexpr int kRingSamples = 36;
        for (int i = 0; i < kRingSamples; ++i) {
            float a = -kPi + (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(kRingSamples);
            angles.push_back(a);
        }

        auto addCornerAngles = [&](b2Vec2 corner) {
            // Skip corners outside kMaxVisRadius so rays stay tightly focused
            if ((corner - originWorld).LengthSquared() > (kMaxVisRadius + 1.0f) * (kMaxVisRadius + 1.0f)) {
                return;
            }
            float baseAngle = std::atan2(corner.y - originWorld.y, corner.x - originWorld.x);
            angles.push_back(baseAngle - 0.0015f);
            angles.push_back(baseAngle);
            angles.push_back(baseAngle + 0.0015f);
            };

        // 2. Add transformed corners of nearby RockBoxes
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

        // 3. Add corners of nearby SandBed static cores
        for (const SandBed& bed : sandBeds) {
            float coreBottom = bed.floorY - 0.5f;
            float coreTop = bed.restY - kSandNodeRadius * 0.5f;
            addCornerAngles(b2Vec2(bed.startX, coreBottom));
            addCornerAngles(b2Vec2(bed.endX, coreBottom));
            addCornerAngles(b2Vec2(bed.endX, coreTop));
            addCornerAngles(b2Vec2(bed.startX, coreTop));
        }

        // 4. Sort rays counter-clockwise around the magnet
        std::sort(angles.begin(), angles.end());

        // 5. Cast rays capped at kMaxVisRadius
        std::vector<float> fanPixels;
        fanPixels.reserve((angles.size() + 2) * 2);
        fanPixels.push_back(metersToPixelsX(originWorld.x));
        fanPixels.push_back(metersToPixelsY(originWorld.y));

        for (float angle : angles) {
            b2Vec2 endPoint(originWorld.x + kMaxVisRadius * std::cos(angle),
                originWorld.y + kMaxVisRadius * std::sin(angle));

            ShadowRayCallback callback;
            callback.hitPoint = endPoint;
            world.RayCast(&callback, originWorld, endPoint);

            fanPixels.push_back(metersToPixelsX(callback.hitPoint.x));
            fanPixels.push_back(metersToPixelsY(callback.hitPoint.y));
        }

        // Close the triangle fan loop back to the first hit point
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
        gfx::initDraw(kWindowWidth, kWindowHeight);

        b2World world(b2Vec2(0.0f, -kGravity));

        std::vector<Particle> particles;
        SandContactListener contactListener(particles);
        world.SetContactListener(&contactListener);

        createWorldShaftWalls(world);

        std::vector<RockBox> rocks;
        std::vector<SandBed> sandBeds;
        std::deque<BodyData> bodyDataList;
        std::vector<b2Body*> balls;
        std::vector<b2Joint*> attachedJoints;
        Checkpoint cavesCheckpoint;
        std::vector<CurrentZone> currentZones;

        bool fogOfWarEnabled = true;
        buildShallowsLevel(world, rocks, sandBeds, currentZones, bodyDataList, balls, cavesCheckpoint);

        // Spawn right at the rod anchor
        b2Vec2 rodAnchorPos(kRodAnchorX, kRodAnchorY);
        Magnet magnet = createMagnet(world, rodAnchorPos);

        gCamera.pos.Set(kCameraStartX, kCameraStartY);

        // Plunge the magnet downward at a fixed speed to start the game
        b2Vec2 plungeVelocity(0.0f, -20.0f);
        magnet.vel = plungeVelocity;
        magnet.body->SetLinearVelocity(plungeVelocity);

        std::vector<FishingLine> fishingLines;
        fishingLines.push_back(createFishingLine(world, rodAnchorPos, magnet.body));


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
                updateMagnetVerlet(magnet, input, kStepDt);
                applyMagnetField(world, magnet, attachedJoints, input);
                for (SandBed& bed : sandBeds) {
                    updateSandBed(bed);
                }
                updateCurrentZones(currentZones, magnet, balls, kStepDt);
                world.Step(kStepDt, kVelocityIterations, kPositionIterations);
                updateCamera(gCamera, magnet, fishingLines, kStepDt);

                updateParticles(particles, kStepDt);
                updateCheckpoint(world, cavesCheckpoint, balls, attachedJoints, fishingLines, magnet);
                magnet.pos = magnet.body->GetPosition();
                magnet.vel = magnet.body->GetLinearVelocity();
                accumulator -= kStepDt;
            }

            updateSceneLighting(magnet, cavesCheckpoint, balls, input.pullActive);
            glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            // Helper lambda to draw all world geometry
            auto renderWorldGeometry = [&]() {
                drawCurrentZones(currentZones);
                drawRocks(rocks);
                for (const SandBed& bed : sandBeds) {
                    drawSandBed(bed);
                }
                drawParticles(particles);

                for (const b2Body* ball : balls) {
                    auto* data = reinterpret_cast<BodyData*>(ball->GetUserData().pointer);
                    if (data && data->isMagnetic) {
                        drawCircle(ball->GetPosition(), kBallRadius, 1.0f, 0.35f, 0.35f);
                    }
                    else {
                        drawCircle(ball->GetPosition(), kBallRadius, 0.6f, 0.6f, 0.65f);
                    }
                }

                drawMagnetCone(magnet, input.pullActive);
                for (const FishingLine& line : fishingLines) {
                    drawFishingLine(line);
                }
                if (!cavesCheckpoint.unlocked) {
                    drawFishingLine(cavesCheckpoint.nextLine);
                }
                drawCircle(magnet.body->GetPosition(), kMagnetRadius, 0.3f, 0.7f, 1.0f);
                drawCheckpoint(cavesCheckpoint);
                drawOffscreenAnchorIndicator(fishingLines);
                };

            // PASS 1: Draw entire scene with ambient depth light only (shadowed baseline)
            float depthRatio = std::clamp(-gCamera.pos.y / (-kCameraMinY), 0.0f, 1.0f);
            float ambR = 0.90f - 0.78f * depthRatio;
            float ambG = 0.95f - 0.80f * depthRatio;
            float ambB = 1.00f - 0.78f * depthRatio;
            float shadowDim = 0.80f - 0.45f * depthRatio;
            gfx::setLighting(ambR * shadowDim, ambG * shadowDim, ambB * shadowDim, {});
            renderWorldGeometry();

            // PASS 2: Write magnet's raycast visibility polygon into the Stencil Buffer
            glEnable(GL_STENCIL_TEST);
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glStencilFunc(GL_ALWAYS, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

            std::vector<float> visFan = buildVisibilityPolygonPixels(
                world, magnet.body->GetPosition(), rocks, sandBeds);
            gfx::drawTriangleFan(visFan, 1.0f, 1.0f, 1.0f, 1.0f);

            // PASS 3: Re-render scene with full spotlight & quick radial fade into fog
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glStencilFunc(GL_EQUAL, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

            b2Vec2 magWorld = magnet.body->GetPosition();
            gfx::setFogFade(fogOfWarEnabled,
                metersToPixelsX(magWorld.x),
                metersToPixelsY(magWorld.y),
                kInnerVisRadius * kPixelsPerMeter,
                kMaxVisRadius * kPixelsPerMeter,
                kFogR, kFogG, kFogB);

            updateSceneLighting(magnet, cavesCheckpoint, balls, input.pullActive);
            renderWorldGeometry();

            // PASS 4: Fill everything outside the visibility polygon (stencil != 1) with matching fog
            gfx::setFogFade(false, 0.0f, 0.0f, 0.0f, 0.0f, kFogR, kFogG, kFogB);
            if (fogOfWarEnabled) {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                gfx::setLighting(1.0f, 1.0f, 1.0f, {});
                gfx::drawBox(kWindowWidth * 0.5f, kWindowHeight * 0.5f,
                    static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight),
                    0.0f, kFogR, kFogG, kFogB);
            }

            glDisable(GL_STENCIL_TEST);

            window.swapBuffers();
            window.pollEvents();
        }

        gfx::shutdownDraw();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}