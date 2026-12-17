#define GLFW_INCLUDE_NONE

#include <GLFW/glfw3.h>

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <iostream>
#include <string>
#include <cmath>
#include <algorithm>
#include <array>
#include <exception>

#include "core/Shader.hpp"
#include "rendering/HelicopterModel.hpp"


// ==============================================
// WINDOW CONFIGURATION
// ==============================================

constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;


// ==============================================
// CAMERA AND INPUT STATE
// ==============================================

struct PreviewState
{
    float yaw = 40.0f;
    float pitch = 20.0f;

    float distance = 15.0f;

    glm::vec3 target{
        0.0f, 1.5f, -1.8f
    };

    bool showGlass = true;
    bool cockpitCloseup = false;

    std::array<bool, GLFW_KEY_LAST + 1>
        previousKeys{};
};


// ==============================================
// MOUSE SCROLL CALLBACK
// ==============================================

void scrollCallback(
    GLFWwindow* window,
    double,
    double yOffset)
{
    auto* state =
        static_cast<PreviewState*>(
            glfwGetWindowUserPointer(window)
        );

    if (!state)
        return;

    state->distance *=
        std::exp(
            -float(yOffset) * 0.12f
        );

    state->distance = std::clamp(
        state->distance,
        1.5f,
        35.0f
    );
}


// ==============================================
// RESET CAMERA
// ==============================================

void resetView(PreviewState& state)
{
    state.yaw = 40.0f;

    state.pitch = 20.0f;

    state.distance = 15.0f;

    state.target =
        glm::vec3(0.0f, 1.5f, -1.8f);

    state.cockpitCloseup = false;
}


// ==============================================
// INPUT PROCESSING
// ==============================================

void processInput(
    GLFWwindow* window,
    PreviewState& state,
    HelicopterModel& helicopter,
    float deltaTime)
{
    auto pressed = [&](int key)
    {
        return glfwGetKey(window, key)
            == GLFW_PRESS;
    };

    auto hit = [&](int key)
    {
        bool current = pressed(key);

        bool result =
            current &&
            !state.previousKeys[key];

        state.previousKeys[key] = current;

        return result;
    };

    if (pressed(GLFW_KEY_ESCAPE))
    {
        glfwSetWindowShouldClose(
            window,
            true
        );
    }


    // ------------------------------------------
    // ORBIT CAMERA
    // ------------------------------------------

    float rotationSpeed = 65.0f;

    if (pressed(GLFW_KEY_LEFT))
    {
        state.yaw -=
            rotationSpeed * deltaTime;
    }

    if (pressed(GLFW_KEY_RIGHT))
    {
        state.yaw +=
            rotationSpeed * deltaTime;
    }

    if (pressed(GLFW_KEY_UP))
    {
        state.pitch +=
            rotationSpeed * deltaTime;
    }

    if (pressed(GLFW_KEY_DOWN))
    {
        state.pitch -=
            rotationSpeed * deltaTime;
    }

    state.pitch = std::clamp(
        state.pitch,
        -70.0f,
        80.0f
    );


    // ------------------------------------------
    // ENGINE CONTROL
    // ------------------------------------------

    if (hit(GLFW_KEY_I))
    {
        helicopter.toggleEngine();

        std::cout
            << "Engine: "
            << (
                helicopter.isEngineRunning()
                    ? "STARTING"
                    : "STOPPING"
            )
            << '\n';
    }


    // ------------------------------------------
    // GLASS INSPECTION
    // ------------------------------------------

    if (hit(GLFW_KEY_G))
    {
        state.showGlass =
            !state.showGlass;
    }


    // ------------------------------------------
    // COCKPIT CLOSE-UP
    // ------------------------------------------

    if (hit(GLFW_KEY_C))
    {
        if (state.cockpitCloseup)
        {
            resetView(state);
        }
        else
        {
            state.cockpitCloseup = true;

            state.target =
                glm::vec3(
                    0.0f,
                    1.55f,
                    1.35f
                );

            state.distance = 3.8f;

            state.yaw = 30.0f;

            state.pitch = 12.0f;
        }
    }


    // ------------------------------------------
    // RESET CAMERA
    // ------------------------------------------

    if (hit(GLFW_KEY_R))
    {
        resetView(state);
    }
}


// ==============================================
// CALCULATE CAMERA POSITION
// ==============================================

glm::vec3 getCameraPosition(
    const PreviewState& state)
{
    float yaw =
        glm::radians(state.yaw);

    float pitch =
        glm::radians(state.pitch);

    glm::vec3 offset(
        state.distance *
            std::sin(yaw) *
            std::cos(pitch),

        state.distance *
            std::sin(pitch),

        state.distance *
            std::cos(yaw) *
            std::cos(pitch)
    );

    return state.target + offset;
}


// ==============================================
// MAIN APPLICATION
// ==============================================

int main()
{
    if (!glfwInit())
    {
        std::cerr
            << "GLFW initialization failed\n";

        return -1;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR,
        3
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR,
        3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window =
        glfwCreateWindow(
            WINDOW_WIDTH,
            WINDOW_HEIGHT,
            "WildFireSim - Helicopter Preview",
            nullptr,
            nullptr
        );

    if (!window)
    {
        std::cerr
            << "Could not create preview window\n";

        glfwTerminate();

        return -1;
    }

    glfwMakeContextCurrent(window);

    glfwSwapInterval(1);

    glEnable(GL_DEPTH_TEST);

    glEnable(GL_MULTISAMPLE);

    glDisable(GL_CULL_FACE);

    PreviewState state;

    glfwSetWindowUserPointer(
        window,
        &state
    );

    glfwSetScrollCallback(
        window,
        scrollCallback
    );

    int exitCode = 0;

    try
    {
        std::cout
            << "\n==================================\n"
            << " WildFireSim - Helicopter Preview\n"
            << "==================================\n";

        std::cout
            << "OpenGL: "
            << glGetString(GL_VERSION)
            << '\n';

        std::cout
            << "GPU: "
            << glGetString(GL_RENDERER)
            << '\n';


        // --------------------------------------
        // LOAD SHADERS
        // --------------------------------------

        const std::string shaders =
            WILDFIRE_SHADER_DIR;

        Shader helicopterShader(
            shaders + "/model.vert",
            shaders + "/helicopter.frag"
        );


        // --------------------------------------
        // LOAD CONVERTED HELICOPTER
        // --------------------------------------

        HelicopterModel helicopter;

        const std::string assets =
            WILDFIRE_ASSET_DIR;

        std::string modelPath =
            assets +
            "/models/helicopter/rescue_compatible.glb";

        if (!helicopter.load(modelPath))
        {
            throw std::runtime_error(
                "Could not load rescue_compatible.glb"
            );
        }


        // --------------------------------------
        // LIGHTING CONFIGURATION
        // --------------------------------------

        glm::vec3 sunDirection(
            0.6f, 1.0f, 0.8f
        );

        glm::vec3 sunColor(
            1.0f, 0.95f, 0.88f
        );

        glm::vec3 skyColor(
            0.62f, 0.76f, 0.86f
        );

        helicopterShader.use();

        helicopterShader.setVec3(
            "uSunDirection",
            sunDirection
        );

        helicopterShader.setVec3(
            "uSunColor",
            sunColor
        );

        helicopterShader.setVec3(
            "uSkyColor",
            skyColor
        );

        glUniform1i(
            glGetUniformLocation(
                helicopterShader.ID,
                "uTexture"
            ),
            0
        );


        // --------------------------------------
        // PRINT CONTROLS
        // --------------------------------------

        std::cout
            << "\nPreview controls:\n"
            << "Arrow keys : Orbit camera\n"
            << "Scroll     : Zoom in/out\n"
            << "I          : Start/stop engine\n"
            << "C          : Cockpit close-up\n"
            << "G          : Inspect without glass\n"
            << "R          : Reset camera\n"
            << "ESC        : Exit\n\n";

        double lastFrame = glfwGetTime();

        double lastFPS = lastFrame;

        int frameCount = 0;


        // ======================================
        // MAIN RENDER LOOP
        // ======================================

        while (!glfwWindowShouldClose(window))
        {
            double now =
                glfwGetTime();

            float deltaTime =
                std::clamp(
                    float(now - lastFrame),
                    0.0f,
                    0.1f
                );

            lastFrame = now;

            glfwPollEvents();

            processInput(
                window,
                state,
                helicopter,
                deltaTime
            );


            // Update engine and rotor animation.

            helicopter.update(deltaTime);


            // Framebuffer size.

            int width, height;

            glfwGetFramebufferSize(
                window,
                &width,
                &height
            );

            if (width <= 0 || height <= 0)
            {
                glfwWaitEventsTimeout(0.05);

                continue;
            }

            glViewport(
                0, 0, width, height
            );


            // ----------------------------------
            // CLEAR BACKGROUND
            // ----------------------------------

            glClearColor(
                0.24f,
                0.29f,
                0.34f,
                1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );


            // ----------------------------------
            // CAMERA MATRICES
            // ----------------------------------

            glm::vec3 cameraPosition =
                getCameraPosition(state);

            glm::mat4 view =
                glm::lookAt(
                    cameraPosition,
                    state.target,
                    glm::vec3(0.0f, 1.0f, 0.0f)
                );

            glm::mat4 projection =
                glm::perspective(
                    glm::radians(45.0f),

                    float(width) /
                        float(height),

                    0.05f,
                    100.0f
                );


            // ----------------------------------
            // HELICOPTER ROOT TRANSFORMATION
            // ----------------------------------

            glm::mat4 root(1.0f);


            // ----------------------------------
            // CONFIGURE SHADER
            // ----------------------------------

            helicopterShader.use();

            helicopterShader.setMat4(
                "uView",
                view
            );

            helicopterShader.setMat4(
                "uProjection",
                projection
            );

            helicopterShader.setVec3(
                "uCameraPosition",
                cameraPosition
            );


            // ----------------------------------
            // DRAW HELICOPTER
            // ----------------------------------

            helicopter.draw(
                helicopterShader,
                root,
                view,
                state.showGlass
            );


            // ----------------------------------
            // WINDOW STATISTICS
            // ----------------------------------

            ++frameCount;

            double elapsed =
                now - lastFPS;

            if (elapsed >= 1.0)
            {
                int fps =
                    int(frameCount / elapsed);

                std::string title =
                    "WildFireSim | Helicopter Preview"

                    " | FPS: " +
                    std::to_string(fps) +

                    " | Engine: " +

                    (
                        helicopter.isEngineRunning()
                            ? "ON"
                            : "OFF"
                    ) +

                    " | Rotor: " +

                    std::to_string(
                        int(helicopter.getRPM())
                    ) +

                    " RPM | Glass: " +

                    (
                        state.showGlass
                            ? "ON"
                            : "HIDDEN"
                    );

                glfwSetWindowTitle(
                    window,
                    title.c_str()
                );

                frameCount = 0;

                lastFPS = now;
            }

            glfwSwapBuffers(window);
        }
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "\nPreview error:\n"
            << error.what()
            << '\n';

        exitCode = -1;
    }

    glfwDestroyWindow(window);

    glfwTerminate();

    return exitCode;
}