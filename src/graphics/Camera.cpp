#include "graphics/Camera.h"

#include <algorithm>
#include <cmath>

#include "physics/PhysicsConstants.h"

namespace game {

    Camera::Camera(int screenWidth, int screenHeight, float pixelsPerMeter)
        : pos_(kCameraStartX, kCameraStartY),
        screenWidth_(screenWidth),
        screenHeight_(screenHeight),
        pixelsPerMeter_(pixelsPerMeter) {
    }

    void Camera::update(b2Vec2 magnetPos, b2Vec2 anchorPos, float dt) {
        float targetCenterY = magnetPos.y;
        float dyToAnchor = anchorPos.y - magnetPos.y;
        targetCenterY += std::clamp(0.2f * dyToAnchor, -4.0f, 4.0f);

        float viewHeightMeters = static_cast<float>(screenHeight_) / pixelsPerMeter_;
        float desiredBottomY = std::clamp(targetCenterY - viewHeightMeters * 0.5f, kCameraMinY, kCameraStartY);

        pos_.x = kCameraStartX;
        float smoothFactor = 1.0f - std::exp(-6.0f * dt);
        pos_.y += smoothFactor * (desiredBottomY - pos_.y);
    }

    float Camera::metersToPixelsX(float xMeters) const {
        return (xMeters - pos_.x) * pixelsPerMeter_;
    }

    float Camera::metersToPixelsY(float yMeters) const {
        return static_cast<float>(screenHeight_) - (yMeters - pos_.y) * pixelsPerMeter_;
    }

    b2Vec2 Camera::metersToPixels(b2Vec2 worldMeters) const {
        return b2Vec2(metersToPixelsX(worldMeters.x), metersToPixelsY(worldMeters.y));
    }

    float Camera::pixelsToMetersX(float xPixels) const {
        return (xPixels / pixelsPerMeter_) + pos_.x;
    }

    float Camera::pixelsToMetersY(float yPixels) const {
        return ((static_cast<float>(screenHeight_) - yPixels) / pixelsPerMeter_) + pos_.y;
    }

    b2Vec2 Camera::pixelsToMeters(b2Vec2 screenPixels) const {
        return b2Vec2(pixelsToMetersX(screenPixels.x), pixelsToMetersY(screenPixels.y));
    }

}  // namespace game
