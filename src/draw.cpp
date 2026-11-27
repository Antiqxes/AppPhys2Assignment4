#include "draw.h"

#include <glad/glad.h>

#include <algorithm>
#include <stdexcept>
#include <string>

namespace {

    constexpr int kMaxLights = 16;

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

// Packed light arrays for fast uniform uploads:
// uLightPosRadius[i] = vec4(x, y, radius, intensity)
// uLightColorCone[i] = vec4(r, g, b, coneCos)
// uLightDir[i]       = vec2(dirX, dirY)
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
            // Smooth quadratic distance falloff
            float normDist = dist / radius;
            float atten = clamp(1.0 - normDist * normDist, 0.0, 1.0);
            atten *= atten;

            // Directional spotlight check (coneCos <= -0.99 means full 360° point light)
            float coneCos = uLightColorCone[i].w;
            if (coneCos > -0.99 && dist > 0.001) {
                vec2 dirToFrag = toFrag / dist;
                float alignment = dot(dirToFrag, uLightDir[i]);
                // Soft edge feathering across 0.08 cosine units so the beam edge isn't jagged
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

    struct BoxRenderer {
        GLuint program = 0;
        GLuint vao = 0;
        GLuint vbo = 0;
        GLint centerLoc = -1;
        GLint sizeLoc = -1;
        GLint angleLoc = -1;
        GLint colorLoc = -1;
        GLint ambientLoc = -1;
        GLint lightCountLoc = -1;
        GLint lightPosRadiusLoc = -1;
        GLint lightColorConeLoc = -1;
        GLint lightDirLoc = -1;
        GLint fogEnabledLoc = -1;
        GLint fogCenterLoc = -1;
        GLint fogInnerLoc = -1;
        GLint fogOuterLoc = -1;
        GLint fogColorLoc = -1;
    };

    BoxRenderer gRenderer;

    GLuint compileShader(GLenum type, const char* source) {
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

    GLuint createProgram(const char* vertexSource, const char* fragmentSource) {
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

    // In draw.cpp (inside anonymous namespace):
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

    GLuint gFlatProgram = 0;
    GLuint gFanVao = 0;
    GLuint gFanVbo = 0;
    GLint gFlatColorLoc = -1;

}  // namespace

namespace gfx {

    void initDraw(int screenWidth, int screenHeight) {
        gRenderer.program = createProgram(kVertexShaderSource, kFragmentShaderSource);
        gRenderer.centerLoc = glGetUniformLocation(gRenderer.program, "uCenter");
        gRenderer.sizeLoc = glGetUniformLocation(gRenderer.program, "uSize");
        gRenderer.angleLoc = glGetUniformLocation(gRenderer.program, "uAngle");
        gRenderer.colorLoc = glGetUniformLocation(gRenderer.program, "uColor");
        gRenderer.ambientLoc = glGetUniformLocation(gRenderer.program, "uAmbient");
        gRenderer.lightCountLoc = glGetUniformLocation(gRenderer.program, "uLightCount");
        gRenderer.lightPosRadiusLoc = glGetUniformLocation(gRenderer.program, "uLightPosRadius");
        gRenderer.lightColorConeLoc = glGetUniformLocation(gRenderer.program, "uLightColorCone");
        gRenderer.lightDirLoc = glGetUniformLocation(gRenderer.program, "uLightDir");
        gRenderer.fogEnabledLoc = glGetUniformLocation(gRenderer.program, "uFogEnabled");
        gRenderer.fogCenterLoc = glGetUniformLocation(gRenderer.program, "uFogCenter");
        gRenderer.fogInnerLoc = glGetUniformLocation(gRenderer.program, "uFogInnerRadius");
        gRenderer.fogOuterLoc = glGetUniformLocation(gRenderer.program, "uFogOuterRadius");
        gRenderer.fogColorLoc = glGetUniformLocation(gRenderer.program, "uFogColor");

        glUseProgram(gRenderer.program);
        glUniform2f(glGetUniformLocation(gRenderer.program, "uScreen"),
            static_cast<float>(screenWidth), static_cast<float>(screenHeight));
        glUniform3f(gRenderer.ambientLoc, 1.0f, 1.0f, 1.0f);
        glUniform1i(gRenderer.lightCountLoc, 0);

        constexpr float vertices[] = {
            -0.5f, -0.5f,
             0.5f, -0.5f,
            -0.5f,  0.5f,
             0.5f,  0.5f,
        };

        glGenVertexArrays(1, &gRenderer.vao);
        glGenBuffers(1, &gRenderer.vbo);

        glBindVertexArray(gRenderer.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gRenderer.vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        gFlatProgram = createProgram(kFlatVertexShaderSource, kFlatFragmentShaderSource);
        gFlatColorLoc = glGetUniformLocation(gFlatProgram, "uColor");
        glUseProgram(gFlatProgram);
        glUniform2f(glGetUniformLocation(gFlatProgram, "uScreen"),
            static_cast<float>(screenWidth), static_cast<float>(screenHeight));

        glGenVertexArrays(1, &gFanVao);
        glGenBuffers(1, &gFanVbo);
        glBindVertexArray(gFanVao);
        glBindBuffer(GL_ARRAY_BUFFER, gFanVbo);
        glBufferData(GL_ARRAY_BUFFER, 4096 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    void shutdownDraw() {
        glDeleteVertexArrays(1, &gRenderer.vao);
        glDeleteBuffers(1, &gRenderer.vbo);
        glDeleteProgram(gRenderer.program);
        glDeleteVertexArrays(1, &gFanVao);
        glDeleteBuffers(1, &gFanVbo);
        glDeleteProgram(gFlatProgram);
        gRenderer = BoxRenderer{};
    }

    void setLighting(float ambientR, float ambientG, float ambientB,
        const std::vector<Light2D>& lights) {
        glUseProgram(gRenderer.program);
        glUniform3f(gRenderer.ambientLoc, ambientR, ambientG, ambientB);

        int count = std::min(static_cast<int>(lights.size()), kMaxLights);
        glUniform1i(gRenderer.lightCountLoc, count);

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

            glUniform4fv(gRenderer.lightPosRadiusLoc, count, posRadius);
            glUniform4fv(gRenderer.lightColorConeLoc, count, colorCone);
            glUniform2fv(gRenderer.lightDirLoc, count, dirs);
        }
    }

    void drawBox(float x, float y, float width, float height, float angleRadians, float r, float g,
        float b) {
        glUseProgram(gRenderer.program);
        glUniform2f(gRenderer.centerLoc, x, y);
        glUniform2f(gRenderer.sizeLoc, width, height);
        glUniform1f(gRenderer.angleLoc, angleRadians);
        glUniform3f(gRenderer.colorLoc, r, g, b);
        glBindVertexArray(gRenderer.vao);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    void drawTriangleFan(const std::vector<float>& pixelVertices, float r, float g, float b, float a) {
        if (pixelVertices.size() < 6) return; // Need at least 3 vertices (6 floats)

        glUseProgram(gFlatProgram);
        glUniform4f(gFlatColorLoc, r, g, b, a);

        glBindVertexArray(gFanVao);
        glBindBuffer(GL_ARRAY_BUFFER, gFanVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, pixelVertices.size() * sizeof(float), pixelVertices.data());
        glDrawArrays(GL_TRIANGLE_FAN, 0, static_cast<GLsizei>(pixelVertices.size() / 2));
    }

    void setFogFade(bool enabled, float centerX, float centerY,
        float innerRadiusPx, float outerRadiusPx,
        float fogR, float fogG, float fogB) {
        glUseProgram(gRenderer.program);
        glUniform1i(gRenderer.fogEnabledLoc, enabled ? 1 : 0);
        glUniform2f(gRenderer.fogCenterLoc, centerX, centerY);
        glUniform1f(gRenderer.fogInnerLoc, innerRadiusPx);
        glUniform1f(gRenderer.fogOuterLoc, outerRadiusPx);
        glUniform3f(gRenderer.fogColorLoc, fogR, fogG, fogB);
    }
}  // namespace gfx
