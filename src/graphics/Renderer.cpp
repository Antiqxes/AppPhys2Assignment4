#include "graphics/Renderer.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace {
    constexpr int kMaxLights = 16;
    constexpr float kPi = 3.14159265f;

    constexpr const char* kVertexShaderSource = R"(#version 330 core
layout (location = 0) in vec2 aPos;
uniform vec2 uScreen;
uniform vec2 uCenter;
uniform vec2 uSize;
uniform float uAngle;

out vec2 vPixelPos;

void main() {
    vec2 local = aPos * uSize;
    float c = cos(uAngle);
    float s = sin(uAngle);
    vec2 pixel = uCenter + vec2(c * local.x - s * local.y, s * local.x + c * local.y);
    vPixelPos = pixel;
    gl_Position = vec4(pixel.x / uScreen.x * 2.0 - 1.0, 1.0 - pixel.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

    constexpr const char* kFragmentShaderSource = R"(#version 330 core
in vec2 vPixelPos;
out vec4 FragColor;

uniform vec3 uColor;
uniform vec3 uAmbient;
uniform int uLightCount;
uniform int uFogEnabled;
uniform vec2 uFogCenter;
uniform float uFogInnerRadius;
uniform float uFogOuterRadius;
uniform vec3 uFogColor;

uniform vec4 uLightPosRadius[16];
uniform vec4 uLightColorCone[16];
uniform vec2 uLightDir[16];

void main() {
    vec3 totalLight = uAmbient;

    for (int i = 0; i < uLightCount; ++i) {
        vec2 lightPos = uLightPosRadius[i].xy;
        float radius = uLightPosRadius[i].z;
        float intensity = uLightPosRadius[i].w;

        vec2 toFrag = vPixelPos - lightPos;
        float dist = length(toFrag);

        if (dist < radius && radius > 0.001) {
            float normDist = dist / radius;
            float atten = clamp(1.0 - normDist * normDist, 0.0, 1.0);
            atten *= atten;

            float coneCos = uLightColorCone[i].w;
            if (coneCos > -0.99 && dist > 0.001) {
                vec2 dirToFrag = toFrag / dist;
                float alignment = dot(dirToFrag, uLightDir[i]);
                float spotFactor = smoothstep(coneCos - 0.08, coneCos + 0.04, alignment);
                atten *= spotFactor;
            }

            totalLight += uLightColorCone[i].rgb * (intensity * atten);
        }
    }

    vec3 litColor = uColor * totalLight;

    if (uFogEnabled == 1) {
        float fogDist = length(vPixelPos - uFogCenter);
        float fogFactor = smoothstep(uFogInnerRadius, uFogOuterRadius, fogDist);
        litColor = mix(litColor, uFogColor, fogFactor);
    }

    FragColor = vec4(litColor, 1.0);
}
)";

    constexpr const char* kFlatVertexShaderSource = R"(#version 330 core
layout (location = 0) in vec2 aPos;
uniform vec2 uScreen;
void main() {
    gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

    constexpr const char* kFlatFragmentShaderSource = R"(#version 330 core
out vec4 FragColor;
uniform vec4 uColor;
void main() { FragColor = uColor; }
)";
}  // namespace

namespace gfx {

    GLuint Renderer::compileShader(GLenum type, const char* source) {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint compiled = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[512];
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            glDeleteShader(shader);
            throw std::runtime_error(std::string("Shader compilation failed: ") + log);
        }
        return shader;
    }

    GLuint Renderer::createProgram(const char* vertexSource, const char* fragmentSource) {
        GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
        GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);

        GLuint program = glCreateProgram();
        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glLinkProgram(program);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        GLint linked = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512];
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);
            glDeleteProgram(program);
            throw std::runtime_error(std::string("Program linking failed: ") + log);
        }
        return program;
    }

    Renderer::Renderer(int screenWidth, int screenHeight)
        : screenWidth_(screenWidth), screenHeight_(screenHeight) {
        boxProgram_ = createProgram(kVertexShaderSource, kFragmentShaderSource);
        centerLoc_ = glGetUniformLocation(boxProgram_, "uCenter");
        sizeLoc_ = glGetUniformLocation(boxProgram_, "uSize");
        angleLoc_ = glGetUniformLocation(boxProgram_, "uAngle");
        colorLoc_ = glGetUniformLocation(boxProgram_, "uColor");
        ambientLoc_ = glGetUniformLocation(boxProgram_, "uAmbient");
        lightCountLoc_ = glGetUniformLocation(boxProgram_, "uLightCount");
        lightPosRadiusLoc_ = glGetUniformLocation(boxProgram_, "uLightPosRadius");
        lightColorConeLoc_ = glGetUniformLocation(boxProgram_, "uLightColorCone");
        lightDirLoc_ = glGetUniformLocation(boxProgram_, "uLightDir");
        fogEnabledLoc_ = glGetUniformLocation(boxProgram_, "uFogEnabled");
        fogCenterLoc_ = glGetUniformLocation(boxProgram_, "uFogCenter");
        fogInnerLoc_ = glGetUniformLocation(boxProgram_, "uFogInnerRadius");
        fogOuterLoc_ = glGetUniformLocation(boxProgram_, "uFogOuterRadius");
        fogColorLoc_ = glGetUniformLocation(boxProgram_, "uFogColor");

        glUseProgram(boxProgram_);
        glUniform2f(glGetUniformLocation(boxProgram_, "uScreen"),
                    static_cast<float>(screenWidth_), static_cast<float>(screenHeight_));
        glUniform3f(ambientLoc_, 1.0f, 1.0f, 1.0f);
        glUniform1i(lightCountLoc_, 0);

        constexpr float vertices[] = {
            -0.5f, -0.5f,
             0.5f, -0.5f,
            -0.5f,  0.5f,
             0.5f,  0.5f,
        };

        glGenVertexArrays(1, &boxVao_);
        glGenBuffers(1, &boxVbo_);
        glBindVertexArray(boxVao_);
        glBindBuffer(GL_ARRAY_BUFFER, boxVbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        flatProgram_ = createProgram(kFlatVertexShaderSource, kFlatFragmentShaderSource);
        flatColorLoc_ = glGetUniformLocation(flatProgram_, "uColor");
        glUseProgram(flatProgram_);
        glUniform2f(glGetUniformLocation(flatProgram_, "uScreen"),
                    static_cast<float>(screenWidth_), static_cast<float>(screenHeight_));

        glGenVertexArrays(1, &fanVao_);
        glGenBuffers(1, &fanVbo_);
        glBindVertexArray(fanVao_);
        glBindBuffer(GL_ARRAY_BUFFER, fanVbo_);
        glBufferData(GL_ARRAY_BUFFER, 4096 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    Renderer::~Renderer() {
        glDeleteVertexArrays(1, &boxVao_);
        glDeleteBuffers(1, &boxVbo_);
        glDeleteProgram(boxProgram_);
        glDeleteVertexArrays(1, &fanVao_);
        glDeleteBuffers(1, &fanVbo_);
        glDeleteProgram(flatProgram_);
    }

    void Renderer::setLighting(float ambientR, float ambientG, float ambientB,
                               const std::vector<Light2D>& lights) const {
        glUseProgram(boxProgram_);
        glUniform3f(ambientLoc_, ambientR, ambientG, ambientB);

        int count = std::min(static_cast<int>(lights.size()), kMaxLights);
        glUniform1i(lightCountLoc_, count);

        if (count > 0) {
            float posRadius[kMaxLights * 4] = {};
            float colorCone[kMaxLights * 4] = {};
            float dirs[kMaxLights * 2] = {};

            for (int i = 0; i < count; ++i) {
                posRadius[i * 4 + 0] = lights[i].x;
                posRadius[i * 4 + 1] = lights[i].y;
                posRadius[i * 4 + 2] = lights[i].radius;
                posRadius[i * 4 + 3] = lights[i].intensity;

                colorCone[i * 4 + 0] = lights[i].r;
                colorCone[i * 4 + 1] = lights[i].g;
                colorCone[i * 4 + 2] = lights[i].b;
                colorCone[i * 4 + 3] = lights[i].coneCos;

                dirs[i * 2 + 0] = lights[i].dirX;
                dirs[i * 2 + 1] = lights[i].dirY;
            }

            glUniform4fv(lightPosRadiusLoc_, count, posRadius);
            glUniform4fv(lightColorConeLoc_, count, colorCone);
            glUniform2fv(lightDirLoc_, count, dirs);
        }
    }

    void Renderer::setFogFade(bool enabled, float centerX, float centerY,
                              float innerRadiusPx, float outerRadiusPx,
                              float fogR, float fogG, float fogB) const {
        glUseProgram(boxProgram_);
        glUniform1i(fogEnabledLoc_, enabled ? 1 : 0);
        glUniform2f(fogCenterLoc_, centerX, centerY);
        glUniform1f(fogInnerLoc_, innerRadiusPx);
        glUniform1f(fogOuterLoc_, outerRadiusPx);
        glUniform3f(fogColorLoc_, fogR, fogG, fogB);
    }

    void Renderer::drawBox(float x, float y, float width, float height,
                           float angleRadians, float r, float g, float b) const {
        glUseProgram(boxProgram_);
        glUniform2f(centerLoc_, x, y);
        glUniform2f(sizeLoc_, width, height);
        glUniform1f(angleLoc_, angleRadians);
        glUniform3f(colorLoc_, r, g, b);
        glBindVertexArray(boxVao_);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    void Renderer::drawLinePx(float x1, float y1, float x2, float y2,
                              float thickness, float r, float g, float b) const {
        float dx = x2 - x1;
        float dy = y2 - y1;
        drawBox((x1 + x2) * 0.5f, (y1 + y2) * 0.5f,
                std::sqrt(dx * dx + dy * dy) + thickness,
                thickness, std::atan2(dy, dx), r, g, b);
    }

    void Renderer::drawCirclePx(float cx, float cy, float radiusPx,
                                float r, float g, float b) const {
        float diameterPx = radiusPx * 2.0f;
        constexpr int kSliceCount = 12;
        float sliceThicknessPx = (kPi * diameterPx) / (2.0f * kSliceCount) + 1.0f;

        for (int i = 0; i < kSliceCount; ++i) {
            float angle = (kPi * static_cast<float>(i)) / static_cast<float>(kSliceCount);
            drawBox(cx, cy, diameterPx, sliceThicknessPx, angle, r, g, b);
        }
    }

    void Renderer::drawTriangleFan(const std::vector<float>& pixelVertices,
                                   float r, float g, float b, float a) const {
        if (pixelVertices.size() < 6) return;

        glUseProgram(flatProgram_);
        glUniform4f(flatColorLoc_, r, g, b, a);

        glBindVertexArray(fanVao_);
        glBindBuffer(GL_ARRAY_BUFFER, fanVbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, pixelVertices.size() * sizeof(float), pixelVertices.data());
        glDrawArrays(GL_TRIANGLE_FAN, 0, static_cast<GLsizei>(pixelVertices.size() / 2));
    }

}  // namespace gfx
