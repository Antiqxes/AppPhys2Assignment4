#pragma once

#include <vector>

namespace gfx {

    struct Light2D {
        float x = 0.0f;           // Screen pixel X
        float y = 0.0f;           // Screen pixel Y (top-left origin, matching drawBox)
        float radius = 200.0f;    // Light reach in pixels
        float r = 1.0f;           // Light color R
        float g = 1.0f;           // Light color G
        float b = 1.0f;           // Light color B
        float intensity = 1.0f;   // Brightness multiplier
        float dirX = 1.0f;        // Normalized screen direction X (for spotlights)
        float dirY = 0.0f;        // Normalized screen direction Y (top-left pixel space)
        float coneCos = -1.0f;    // -1.0 = 360° point light, > -1.0 = cos(halfAngle) spotlight
    };

    void initDraw(int screenWidth, int screenHeight);
    void shutdownDraw();

    void setLighting(float ambientR, float ambientG, float ambientB,
        const std::vector<Light2D>& lights);

    void setFogFade(bool enabled, float centerX, float centerY,
        float innerRadiusPx, float outerRadiusPx,
        float fogR, float fogG, float fogB);

    void drawBox(float x, float y, float width, float height, float angleRadians, float r, float g,
        float b);

    void drawTriangleFan(const std::vector<float>& pixelVertices, float r, float g, float b, float a = 1.0f);

}  // namespace gfx
