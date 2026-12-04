#pragma once

#include <box2d/b2_types.h>

namespace game {

    // Window & Conversion Scale
    constexpr int kWindowWidth = 1200;
    constexpr int kWindowHeight = 900;
    constexpr float kPixelsPerMeter = 32.0f;

    constexpr float kViewWidth = kWindowWidth / kPixelsPerMeter;   // 37.5m
    constexpr float kViewHeight = kWindowHeight / kPixelsPerMeter; // 28.125m
    constexpr float kWorldWidth = kViewWidth;

    // Math & Physics Simulation
    constexpr float kPi = 3.14159265f;
    constexpr float kGravity = 2.0f;
    constexpr float kWaterLinearDamping = 2.5f;
    constexpr float kWaterAngularDamping = 5.0f;

    constexpr float kStepDt = 1.0f / 60.0f;
    constexpr float kMaxFrameTime = 0.05f;
    constexpr int kVelocityIterations = 24;
    constexpr int kPositionIterations = 12;

    // Collision Category Bitmasks
    constexpr uint16 kCategoryGround = 0x0001;
    constexpr uint16 kCategoryBall = 0x0002;
    constexpr uint16 kCategoryBlock = 0x0004;
    constexpr uint16 kCategorySensor = 0x0008;
    constexpr uint16 kCategoryLine = 0x0010;
    constexpr uint16 kCategorySand = 0x0020;

    // Game Timer
	constexpr float kGameDuration = 20.0f;
    
    // Trash / Balls
    constexpr float kBallRadius = 0.2f;
    constexpr float kBallDensity = 3.0f;

    // Magnet
    constexpr float kMagnetRadius = 0.35f;
    constexpr float kMagnetAccel = 15.0f;
    constexpr float kMagnetDrag = 4.0f;
    constexpr float kMagnetMaxSpeed = 8.0f;
    constexpr float kMagnetPullRadius = 6.0f;
    constexpr float kMagnetPullStrength = 35.0f;
    constexpr float kMagnetSnapDist = 0.65f;
    constexpr float kMagnetPuntImpulse = 14.0f;
    constexpr float kRepelPulseDuration = 0.25f;

    constexpr float kMagnetConeHalfAngleDeg = 15.0f;
    constexpr float kMagnetConeHalfAngleRad = kMagnetConeHalfAngleDeg * (kPi / 180.0f);
    constexpr int kMagnetRayCount = 7;

    // Fishing Line
    constexpr float kRodAnchorX = 150.0f / kPixelsPerMeter;
    constexpr float kRodAnchorY = kWindowHeight / kPixelsPerMeter;
    constexpr float kLineThickness = 2.0f;
    constexpr int kLineSegments = 64;
    constexpr float kLineSegmentHalfLen = 0.35f;
    constexpr float kLineSegmentHalfThick = 0.04f;
    constexpr float kMaxLineLength = kLineSegments * (kLineSegmentHalfLen * 2.0f);

    // SandBed
    constexpr float kSandRestY = 3.0f;
    constexpr float kSandFloorY = 0.5f;
    constexpr float kSandNodeRadius = 0.28f;
    constexpr float kSandLinearDamping = 9.0f;
    constexpr float kSandSpringHz = 2.5f;
    constexpr float kSandDampingRatio = 0.9f;
    constexpr float kSandRestoreStiffness = 12.0f;
    constexpr float kSandParticleMinImpulse = 0.8f;
    constexpr float kDefaultSandThickness = 1.5f;

    // Checkpoints & Level Bounds
    constexpr int kCheckpointRequiredTrash = 5;
    constexpr float kCheckpointHalfWidth = 1.2f;
    constexpr float kCheckpointHalfHeight = 1.2f;
    constexpr float kCheckpointCenterRadius = 0.1f;

    constexpr float kCameraStartX = 0.0f;
    constexpr float kCameraStartY = 0.0f;
    constexpr float kCameraMinY = -kViewHeight * 2.0f;
    constexpr float kDeepestFloorY = kCameraMinY;

    constexpr float kCaveEntranceCenterX = 30.75f;
    constexpr float kCaveEntranceStartX = kCaveEntranceCenterX - kCheckpointHalfWidth;
    constexpr float kCaveEntranceEndX = kCaveEntranceCenterX + kCheckpointHalfWidth;

    // Visibility & Fog of War
    constexpr float kMaxVisRadius = 5.5f;
    constexpr float kInnerVisRadius = 0.5f;
    constexpr float kFogR = 0.03f;
    constexpr float kFogG = 0.06f;
    constexpr float kFogB = 0.10f;

    // UserData attached to Box2D bodies
    struct BodyData {
        bool isMagnetic = false;
    };

}  // namespace game
