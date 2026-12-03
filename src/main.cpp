#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "User32.lib")

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>

#include "core/glfw_context.h"
#include "core/input.h"
#include "core/window.h"
#include "graphics/Renderer.h"
#include "physics/PhysicsConstants.h"
#include "world/GameWorld.h"

using namespace game;

int main() {
    try {
        ShowWindow(GetConsoleWindow(), SW_HIDE);

        gfx::GlfwContext glfw;
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        glfwWindowHint(GLFW_STENCIL_BITS, 8);

        gfx::Window window({
            .width = game::kWindowWidth,
            .height = game::kWindowHeight,
            .title = "ScrapFishing | Play | Timer:180"
        });
        gfx::Renderer renderer(game::kWindowWidth, game::kWindowHeight);
        auto gameWorld = std::make_unique<game::GameWorld>(game::kWindowWidth, game::kWindowHeight);

        double previousTime = glfwGetTime();
        float accumulator = 0.0f;

        while (!window.shouldClose()) {
            gfx::InputState input = gfx::processInput(window);
            if (input.toggleFogTriggered) {
                gameWorld->toggleFogOfWar();
            }
            if (input.restartTriggered) {
                bool keepFog = gameWorld->isFogOfWarEnabled();
                gameWorld = std::make_unique<game::GameWorld>(game::kWindowWidth, game::kWindowHeight);
                if (!keepFog) {
                    gameWorld->toggleFogOfWar();
                }
                accumulator = 0.0f;
            }

            double now = glfwGetTime();
            float frameTime = std::min(static_cast<float>(now - previousTime), game::kMaxFrameTime);
            previousTime = now;

            if (gameWorld->status() == game::GameStatus::Play) {
                accumulator += frameTime;
                while (accumulator >= game::kStepDt) {
                    gameWorld->update(input, game::kStepDt);
                    accumulator -= game::kStepDt;
                    if (gameWorld->status() != game::GameStatus::Play) {
                        accumulator = 0.0f;
                        break;
                    }
                }
            }

            // Format title: ScrapFishing | {Play/Win/Lose} | Timer:x
            const char* statusLabel = "Play";
            if (gameWorld->status() == game::GameStatus::Win) {
                statusLabel = "Win";
            } else if (gameWorld->status() == game::GameStatus::Lose) {
                statusLabel = "Lose";
            }
            int displaySeconds = static_cast<int>(std::ceil(std::max(0.0f, gameWorld->timer())));
            window.setTitle(std::string("ScrapFishing | ") + statusLabel + " | Timer:" + std::to_string(displaySeconds));

            gameWorld->render(renderer, input.pullActive, static_cast<float>(now));

            window.swapBuffers();
            window.pollEvents();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
