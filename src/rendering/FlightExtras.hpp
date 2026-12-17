#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vector>
#include <array>
#include <string>
#include <cmath>
#include <algorithm>
#include <stdexcept>

#include "core/Shader.hpp"


// ==================================================
// PROCEDURAL HELICOPTER PILOT
// ==================================================

class PilotModel
{
private:

    GLuint vao = 0;
    GLuint vbo = 0;

    GLsizei vertexCount = 0;

    struct Vertex
    {
        float x, y, z;
        float nx, ny, nz;
    };

    static glm::vec3 spherePoint(float theta, float phi)
    {
        return {
            std::sin(theta) * std::cos(phi),
            std::cos(theta),
            std::sin(theta) * std::sin(phi)
        };
    }

    void ellipsoid(
        const Shader& shader,
        const glm::mat4& root,
        glm::vec3 position,
        glm::vec3 scale,
        glm::vec3 color,
        glm::quat rotation =
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f)
    ) const
    {
        glm::mat4 matrix =
            glm::translate(root, position);

        matrix *= glm::mat4_cast(rotation);

        matrix = glm::scale(matrix, scale);

        shader.setMat4("uModel", matrix);

        shader.setVec3("uColor", color);

        glBindVertexArray(vao);

        glDrawArrays(
            GL_TRIANGLES, 0, vertexCount
        );
    }

    void limb(
        const Shader& shader,
        const glm::mat4& root,
        glm::vec3 start,
        glm::vec3 end,
        float radius,
        glm::vec3 color
    ) const
    {
        glm::vec3 difference = end - start;

        float length = glm::length(difference);

        if (length < 0.001f)
            return;

        glm::quat rotation = glm::rotation(
            glm::vec3(0.0f, 1.0f, 0.0f),
            difference / length
        );

        ellipsoid(
            shader,
            root,
            (start + end) * 0.5f,
            {
                radius,
                length * 0.5f + radius * 0.35f,
                radius
            },
            color,
            rotation
        );
    }

public:

    PilotModel()
    {
        constexpr int stacks = 12;
        constexpr int slices = 20;

        constexpr float PI = 3.14159265f;

        std::vector<Vertex> vertices;

        auto add = [&](glm::vec3 p)
        {
            vertices.push_back({
                p.x, p.y, p.z,
                p.x, p.y, p.z
            });
        };

        for (int y = 0; y < stacks; ++y)
        {
            float t0 = PI * y / stacks;
            float t1 = PI * (y + 1) / stacks;

            for (int x = 0; x < slices; ++x)
            {
                float p0 = 2.0f * PI * x / slices;

                float p1 =
                    2.0f * PI * (x + 1) / slices;

                glm::vec3 a = spherePoint(t0, p0);
                glm::vec3 b = spherePoint(t1, p0);
                glm::vec3 c = spherePoint(t1, p1);
                glm::vec3 d = spherePoint(t0, p1);

                add(a); add(b); add(c);
                add(a); add(c); add(d);
            }
        }

        vertexCount =
            static_cast<GLsizei>(vertices.size());

        glGenVertexArrays(1, &vao);

        glGenBuffers(1, &vbo);

        glBindVertexArray(vao);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(Vertex),
            vertices.data(),
            GL_STATIC_DRAW
        );

        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            sizeof(Vertex), nullptr
        );

        glEnableVertexAttribArray(0);

        glVertexAttribPointer(
            1, 3, GL_FLOAT, GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(
                3 * sizeof(float)
            )
        );

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    ~PilotModel()
    {
        glDeleteBuffers(1, &vbo);

        glDeleteVertexArrays(1, &vao);
    }

    PilotModel(const PilotModel&) = delete;

    PilotModel& operator=(const PilotModel&) = delete;

    // All coordinates are local to the helicopter.
    // Model faces positive Z.

    void draw(
        const Shader& shader,
        const glm::mat4& root,
        bool cockpitView
    ) const
    {
        const float x = -0.36f;

        glm::vec3 suit(0.83f, 0.28f, 0.055f);

        glm::vec3 darkSuit(0.55f, 0.16f, 0.035f);

        glm::vec3 helmet(0.88f, 0.90f, 0.91f);

        glm::vec3 visor(0.035f, 0.10f, 0.15f);

        glm::vec3 gloves(0.12f, 0.14f, 0.15f);

        glm::vec3 boots(0.09f, 0.10f, 0.11f);

        shader.use();

        shader.setFloat("uMaterial", 0.0f);

        // Seated hips.

        ellipsoid(
            shader, root,
            {x, 1.03f, 0.69f},
            {0.19f, 0.13f, 0.17f},
            darkSuit
        );

        // Upper body.

        ellipsoid(
            shader, root,
            {x, 1.30f, 0.65f},
            {0.20f, 0.27f, 0.14f},
            suit
        );

        // Protective vest.

        ellipsoid(
            shader, root,
            {x, 1.34f, 0.75f},
            {0.155f, 0.20f, 0.065f},
            glm::vec3(0.17f, 0.20f, 0.18f)
        );

        // Helmet and visor.
        // Hide the head in first person to prevent
        // the camera from intersecting the helmet.

        if (!cockpitView)
        {
            ellipsoid(
                shader, root,
                {x, 1.57f, 0.68f},
                {0.065f, 0.09f, 0.065f},
                darkSuit
            );

            ellipsoid(
                shader, root,
                {x, 1.72f, 0.70f},
                {0.125f, 0.15f, 0.135f},
                helmet
            );

            ellipsoid(
                shader, root,
                {x, 1.72f, 0.793f},
                {0.111f, 0.080f, 0.058f},
                visor
            );

            for (int side : {-1, 1})
            {
                ellipsoid(
                    shader, root,
                    {
                        x + side * 0.122f,
                        1.71f, 0.68f
                    },
                    {0.025f, 0.067f, 0.065f},
                    gloves
                );
            }
        }

        // Legs and boots.

        for (int side : {-1, 1})
        {
            float legX = x + side * 0.095f;

            glm::vec3 hip(
                legX, 1.04f, 0.69f
            );

            glm::vec3 knee(
                legX, 0.98f, 1.05f
            );

            glm::vec3 foot(
                legX, 0.78f, 1.34f
            );

            limb(
                shader, root,
                hip, knee, 0.083f,
                darkSuit
            );

            limb(
                shader, root,
                knee, foot, 0.062f,
                suit
            );

            ellipsoid(
                shader, root,
                foot + glm::vec3(
                    0.0f, -0.025f, 0.065f
                ),
                {0.068f, 0.055f, 0.13f},
                boots
            );
        }

        // Arms reach towards the flight controls.

        for (int side : {-1, 1})
        {
            glm::vec3 shoulder(
                x + side * 0.17f,
                1.43f,
                0.65f
            );

            glm::vec3 elbow(
                x + side * 0.16f,
                1.16f,
                0.84f
            );

            glm::vec3 hand(
                x + side * 0.10f,
                1.16f,
                1.07f
            );

            limb(
                shader, root,
                shoulder, elbow,
                0.060f, suit
            );

            limb(
                shader, root,
                elbow, hand,
                0.048f, suit
            );

            ellipsoid(
                shader, root, hand,
                {0.048f, 0.043f, 0.065f},
                gloves
            );
        }

        glBindVertexArray(0);
    }
};


// ==================================================
// OPENGL HEADS-UP DISPLAY
// ==================================================

class FlightHUD
{
private:

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint program = 0;

    struct Vertex
    {
        float x, y;
        float r, g, b, a;
    };

    std::vector<Vertex> vertices;

    using Glyph = std::array<unsigned char, 7>;

    // Built-in 5 x 7 bitmap font.

    static Glyph glyph(char c)
    {
        switch (c)
        {
            case 'A': return {14,17,17,31,17,17,17};
            case 'B': return {30,17,17,30,17,17,30};
            case 'C': return {14,17,16,16,16,17,14};
            case 'D': return {30,17,17,17,17,17,30};
            case 'E': return {31,16,16,30,16,16,31};
            case 'F': return {31,16,16,30,16,16,16};
            case 'G': return {14,17,16,23,17,17,15};
            case 'H': return {17,17,17,31,17,17,17};
            case 'I': return {31,4,4,4,4,4,31};
            case 'J': return {7,2,2,2,18,18,12};
            case 'K': return {17,18,20,24,20,18,17};
            case 'L': return {16,16,16,16,16,16,31};
            case 'M': return {17,27,21,21,17,17,17};
            case 'N': return {17,25,21,19,17,17,17};
            case 'O': return {14,17,17,17,17,17,14};
            case 'P': return {30,17,17,30,16,16,16};
            case 'Q': return {14,17,17,17,21,18,13};
            case 'R': return {30,17,17,30,20,18,17};
            case 'S': return {15,16,16,14,1,1,30};
            case 'T': return {31,4,4,4,4,4,4};
            case 'U': return {17,17,17,17,17,17,14};
            case 'V': return {17,17,17,17,17,10,4};
            case 'W': return {17,17,17,21,21,21,10};
            case 'X': return {17,17,10,4,10,17,17};
            case 'Y': return {17,17,10,4,4,4,4};
            case 'Z': return {31,1,2,4,8,16,31};

            case '0': return {14,17,19,21,25,17,14};
            case '1': return {4,12,4,4,4,4,14};
            case '2': return {14,17,1,2,4,8,31};
            case '3': return {30,1,1,14,1,1,30};
            case '4': return {2,6,10,18,31,2,2};
            case '5': return {31,16,16,30,1,1,30};
            case '6': return {14,16,16,30,17,17,14};
            case '7': return {31,1,2,4,8,8,8};
            case '8': return {14,17,17,14,17,17,14};
            case '9': return {14,17,17,15,1,1,14};

            case ':': return {0,4,4,0,4,4,0};
            case '.': return {0,0,0,0,0,6,6};
            case '-': return {0,0,0,31,0,0,0};
            case '/': return {1,2,2,4,8,8,16};
            case '%': return {17,2,4,8,16,17,0};

            default: return {0,0,0,0,0,0,0};
        }
    }

    static GLuint compile(
        GLenum type,
        const char* source
    )
    {
        GLuint shader = glCreateShader(type);

        glShaderSource(
            shader, 1, &source, nullptr
        );

        glCompileShader(shader);

        GLint success = 0;

        glGetShaderiv(
            shader, GL_COMPILE_STATUS, &success
        );

        if (!success)
        {
            char log[2048]{};

            glGetShaderInfoLog(
                shader, sizeof(log), nullptr, log
            );

            glDeleteShader(shader);

            throw std::runtime_error(
                std::string("HUD shader: ") + log
            );
        }

        return shader;
    }

    void rectangle(
        float x, float y,
        float width, float height,
        glm::vec4 color
    )
    {
        auto add = [&](float px, float py)
        {
            vertices.push_back({
                px, py,
                color.r, color.g,
                color.b, color.a
            });
        };

        add(x, y);
        add(x + width, y);
        add(x + width, y + height);

        add(x, y);
        add(x + width, y + height);
        add(x, y + height);
    }

    void text(
        float x, float y,
        const std::string& value,
        float scale,
        glm::vec4 color
    )
    {
        for (char c : value)
        {
            Glyph bitmap = glyph(c);

            for (int row = 0; row < 7; ++row)
            {
                for (int col = 0; col < 5; ++col)
                {
                    if (bitmap[row] & (1 << (4-col)))
                    {
                        rectangle(
                            x + col * scale,
                            y + row * scale,
                            scale,
                            scale,
                            color
                        );
                    }
                }
            }

            x += scale * 6.0f;
        }
    }

    void panel(
        float x, float y,
        float w, float h
    )
    {
        rectangle(
            x, y, w, h,
            {0.025f, 0.055f, 0.075f, 0.80f}
        );

        rectangle(
            x, y, w, 2.0f,
            {0.25f, 0.80f, 0.67f, 0.95f}
        );
    }

    static std::string decimal(float number)
    {
        return std::to_string(
            static_cast<int>(number * 10.0f) / 10
        ) + "." +
        std::to_string(
            std::abs(
                static_cast<int>(number * 10.0f) % 10
            )
        );
    }

public:

    FlightHUD()
    {
        const char* vert = R"GLSL(
            #version 330 core

            layout(location = 0) in vec2 aPosition;
            layout(location = 1) in vec4 aColor;

            uniform vec2 uScreen;

            out vec4 Color;

            void main()
            {
                vec2 p = aPosition / uScreen;

                gl_Position = vec4(
                    p.x * 2.0 - 1.0,
                    1.0 - p.y * 2.0,
                    0.0,
                    1.0
                );

                Color = aColor;
            }
        )GLSL";

        const char* frag = R"GLSL(
            #version 330 core

            in vec4 Color;

            out vec4 FragColor;

            void main()
            {
                FragColor = Color;
            }
        )GLSL";

        GLuint vs = compile(GL_VERTEX_SHADER, vert);
        GLuint fs = compile(GL_FRAGMENT_SHADER, frag);

        program = glCreateProgram();

        glAttachShader(program, vs);
        glAttachShader(program, fs);

        glLinkProgram(program);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint success = 0;

        glGetProgramiv(
            program, GL_LINK_STATUS, &success
        );

        if (!success)
        {
            glDeleteProgram(program);

            program = 0;

            throw std::runtime_error(
                "HUD program could not link"
            );
        }

        glGenVertexArrays(1, &vao);

        glGenBuffers(1, &vbo);

        glBindVertexArray(vao);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        glVertexAttribPointer(
            0, 2, GL_FLOAT, GL_FALSE,
            sizeof(Vertex), nullptr
        );

        glEnableVertexAttribArray(0);

        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(
                2 * sizeof(float)
            )
        );

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        vertices.reserve(30000);
    }

    ~FlightHUD()
    {
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
        glDeleteProgram(program);
    }

    FlightHUD(const FlightHUD&) = delete;

    FlightHUD& operator=(const FlightHUD&) = delete;

    void draw(
        int width,
        int height,
        bool engine,
        float rpm,
        float altitude,
        float speed,
        float heading,
        int burning,
        int burnt,
        float wind,
        bool fastSimulation,
        bool fireActive,
        const std::string& cameraMode
    )
    {
        if (width < 480 || height < 300)
            return;

        vertices.clear();

        float scale = std::clamp(
            width / 900.0f,
            1.0f, 2.0f
        );

        // Design coordinates remain independent
        // of actual screen resolution.

        float w = width / scale;
        float h = height / scale;

        glm::vec4 green(
            0.50f, 1.0f, 0.73f, 1.0f
        );

        glm::vec4 white(
            0.91f, 0.95f, 0.97f, 1.0f
        );

        glm::vec4 orange(
            1.0f, 0.59f, 0.28f, 1.0f
        );

        panel(12, 12, 162, 106);

        text(20, 20, "FLIGHT STATUS", 1, green);

        text(
            20, 35,
            engine ? "ENGINE: ON" : "ENGINE: OFF",
            1, engine ? green : white
        );

        text(
            20, 48,
            "RPM: " + std::to_string(int(rpm)),
            1, white
        );

        text(
            20, 61,
            "ALT: " + decimal(altitude),
            1, white
        );

        text(
            20, 74,
            "SPD: " + decimal(speed),
            1, white
        );

        text(
            20, 87,
            "HDG: " + std::to_string(int(
                std::fmod(
                    std::fmod(heading, 360.0f)
                    + 360.0f,
                    360.0f
                )
            )),
            1, white
        );

        // Rotor speed indicator.

        rectangle(
            20, 102, 146, 5,
            {0.15f, 0.22f, 0.25f, 1.0f}
        );

        rectangle(
            20, 102,
            146 * std::clamp(rpm / 320.0f, 0.0f, 1.0f),
            5,
            rpm >= 240.0f ? green : orange
        );

        float right = w - 174.0f;

        panel(right, 12, 162, 106);

        text(
            right + 8, 20,
            "WILDFIRE", 1, orange
        );

        text(
            right + 8, 35,
            "BURNING: " + std::to_string(burning),
            1, orange
        );

        text(
            right + 8, 48,
            "BURNT: " + std::to_string(burnt),
            1, white
        );

        text(
            right + 8, 61,
            "WIND: " + decimal(wind),
            1, white
        );

        text(
            right + 8, 74,
            fastSimulation ? "MODE: FAST" : "MODE: SLOW",
            1, white
        );

        text(
            right + 8, 87,
            fireActive ? "FIRE: ACTIVE" : "FIRE: PAUSED",
            1, orange
        );

        // Current camera.

        std::string mode = "VIEW: " + cameraMode;

        float panelWidth =
            float(mode.size()) * 6.0f + 16.0f;

        float px = (w - panelWidth) * 0.5f;

        panel(px, 12, panelWidth, 24);

        text(px + 8, 21, mode, 1, green);

        // Simple cockpit aiming reference.

        if (cameraMode == "COCKPIT")
        {
            float cx = w * 0.5f;
            float cy = h * 0.5f;

            rectangle(cx - 24, cy, 17, 1, green);
            rectangle(cx + 7, cy, 17, 1, green);

            rectangle(cx, cy - 13, 1, 7, green);
            rectangle(cx, cy + 7, 1, 7, green);
        }

        std::string hint =
            "H: MODE  C: VIEW  I: ENGINE  F11: HUD";

        float hintWidth =
            float(hint.size()) * 6.0f + 16.0f;

        float hx = (w - hintWidth) * 0.5f;

        panel(hx, h - 35, hintWidth, 23);

        text(hx + 8, h - 26, hint, 1, white);

        // Render HUD over the completed 3D scene.

        glDisable(GL_DEPTH_TEST);

        glDepthMask(GL_FALSE);

        glEnable(GL_BLEND);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );

        glUseProgram(program);

        glUniform2f(
            glGetUniformLocation(program, "uScreen"),
            w, h
        );

        glBindVertexArray(vao);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(Vertex),
            vertices.data(),
            GL_STREAM_DRAW
        );

        glDrawArrays(
            GL_TRIANGLES, 0,
            static_cast<GLsizei>(vertices.size())
        );

        glBindVertexArray(0);

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glDisable(GL_BLEND);

        glDepthMask(GL_TRUE);

        glEnable(GL_DEPTH_TEST);
    }
};