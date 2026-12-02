#pragma once

#include <glad/glad.h>
#include <box2d/b2_math.h>
#include <vector>

namespace gfx {

    struct Light2D {
        float x = 0.0f;
        float y = 0.0f;
        float radius = 200.0f;
        float r = 1.0f;
        float g = 1.0f;
        float b = 1.0f;
        float intensity = 1.0f;
        float dirX = 1.0f;
        float dirY = 0.0f;
        float coneCos = -1.0f;
    };

    class Renderer {
    public:
        Renderer(int screenWidth, int screenHeight);
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        void setLighting(float ambientR, float ambientG, float ambientB,
            const std::vector<Light2D>& lights) const;

        void setFogFade(bool enabled, float centerX, float centerY,
            float innerRadiusPx, float outerRadiusPx,
            float fogR, float fogG, float fogB) const;

        void drawBox(float x, float y, float width, float height,
            float angleRadians, float r, float g, float b) const;

        void drawLinePx(float x1, float y1, float x2, float y2,
            float thickness, float r, float g, float b) const;

        void drawCirclePx(float cx, float cy, float radiusPx,
            float r, float g, float b) const;

        void drawTriangleFan(const std::vector<float>& pixelVertices,
            float r, float g, float b, float a = 1.0f) const;

        int screenWidth() const { return screenWidth_; }
        int screenHeight() const { return screenHeight_; }

    private:
        static GLuint compileShader(GLenum type, const char* source);
        static GLuint createProgram(const char* vertexSource, const char* fragmentSource);

        int screenWidth_ = 0;
        int screenHeight_ = 0;

        GLuint boxProgram_ = 0;
        GLuint boxVao_ = 0;
        GLuint boxVbo_ = 0;

        GLint centerLoc_ = -1;
        GLint sizeLoc_ = -1;
        GLint angleLoc_ = -1;
        GLint colorLoc_ = -1;
        GLint ambientLoc_ = -1;
        GLint lightCountLoc_ = -1;
        GLint lightPosRadiusLoc_ = -1;
        GLint lightColorConeLoc_ = -1;
        GLint lightDirLoc_ = -1;
        GLint fogEnabledLoc_ = -1;
        GLint fogCenterLoc_ = -1;
        GLint fogInnerLoc_ = -1;
        GLint fogOuterLoc_ = -1;
        GLint fogColorLoc_ = -1;

        GLuint flatProgram_ = 0;
        GLuint fanVao_ = 0;
        GLuint fanVbo_ = 0;
        GLint flatColorLoc_ = -1;
    };

}  // namespace gfx
