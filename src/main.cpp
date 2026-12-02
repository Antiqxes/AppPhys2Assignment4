#include <algorithm>
#include <cstdlib>
#include <exception>
#include <iostream>

#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "User32.lib")

#include "core/glfw_context.h"
#include "core/input.h"
#include "core/window.h"
#include "graphics/Renderer.h"
#include "physics/PhysicsConstants.h"
#include "world/GameWorld.h"
#include <GLFW/glfw3.h>

int main() {
    try {
        ShowWindow(GetConsoleWindow(), SW_HIDE);

        gfx::GlfwContext glfw;
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        glfwWindowHint(GLFW_STENCIL_BITS, 8);

        gfx::Window window({ .width = game::kWindowWidth, .height = game::kWindowHeight, .title = "Box2D" });
        gfx::Renderer renderer(game::kWindowWidth, game::kWindowHeight);
        game::GameWorld gameWorld(game::kWindowWidth, game::kWindowHeight);

        double previousTime = glfwGetTime();
        float accumulator = 0.0f;

        while (!window.shouldClose()) {
            gfx::InputState input = gfx::processInput(window);
            if (input.toggleFogTriggered) {
                gameWorld.toggleFogOfWar();
            }

            double now = glfwGetTime();
            float frameTime = std::min(static_cast<float>(now - previousTime), game::kMaxFrameTime);
            previousTime = now;

            accumulator += frameTime;
            while (accumulator >= game::kStepDt) {
                gameWorld.update(input, game::kStepDt);
                accumulator -= game::kStepDt;
            }

            gameWorld.render(renderer, input.pullActive, static_cast<float>(now));

            window.swapBuffers();
            window.pollEvents();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
