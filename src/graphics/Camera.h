#pragma once

#include <box2d/b2_math.h>

namespace game {

    class Camera {
    public:
        Camera(int screenWidth, int screenHeight, float pixelsPerMeter);

        void update(b2Vec2 magnetPos, b2Vec2 anchorPos, float dt);

        float metersToPixelsX(float xMeters) const;
        float metersToPixelsY(float yMeters) const;
        b2Vec2 metersToPixels(b2Vec2 worldMeters) const;

        float pixelsToMetersX(float xPixels) const;
        float pixelsToMetersY(float yPixels) const;
        b2Vec2 pixelsToMeters(b2Vec2 screenPixels) const;

        b2Vec2 position() const { return pos_; }
        void setPosition(b2Vec2 pos) { pos_ = pos; }

    private:
        b2Vec2 pos_{ 0.0f, 0.0f };
        int screenWidth_ = 1200;
        int screenHeight_ = 900;
        float pixelsPerMeter_ = 32.0f;
    };

}  // namespace game
