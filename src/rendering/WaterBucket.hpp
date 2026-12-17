#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>

#include <vector>
#include <array>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <sstream>
#include <iomanip>

#include "core/Shader.hpp"


class WaterBucket
{
private:

    static constexpr float PI = 3.14159265f;
    static constexpr float CAPACITY = 1000.0f;

    static constexpr float MIN_CABLE = 1.5f;
    static constexpr float MAX_CABLE = 9.0f;

    static constexpr float BUCKET_HEIGHT = 0.90f;
    static constexpr float BRIDLE_HEIGHT = 0.50f;

    static constexpr float FILL_RATE = 350.0f;
    static constexpr float DROP_RATE = 400.0f;


    // ==========================================
    // GEOMETRY
    // ==========================================

    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
    };

    struct Geometry
    {
        GLuint vao = 0;
        GLuint vbo = 0;

        GLsizei count = 0;

        Geometry() = default;

        Geometry(const Geometry&) = delete;

        Geometry& operator=(const Geometry&) = delete;

        ~Geometry()
        {
            glDeleteBuffers(1, &vbo);
            glDeleteVertexArrays(1, &vao);
        }

        void upload(
            const std::vector<Vertex>& vertices)
        {
            count = GLsizei(vertices.size());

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
                sizeof(Vertex),
                reinterpret_cast<void*>(
                    offsetof(Vertex, position)
                )
            );

            glEnableVertexAttribArray(0);

            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE,
                sizeof(Vertex),
                reinterpret_cast<void*>(
                    offsetof(Vertex, normal)
                )
            );

            glEnableVertexAttribArray(1);

            glBindVertexArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }

        void draw() const
        {
            glBindVertexArray(vao);

            glDrawArrays(
                GL_TRIANGLES, 0, count
            );
        }
    };

    Geometry shell;
    Geometry rod;
    Geometry disk;
    Geometry rim;
    Geometry ripple;


    // ==========================================
    // BUCKET STATE
    // ==========================================

    bool deployed = false;
    bool submerged = false;
    bool filling = false;
    bool dropping = false;
    bool cableLimited = false;

    bool previousVelocityValid = false;

    float water = 0.0f;

    float requestedLength = 2.0f;
    float actualLength = 2.0f;

    float waterGap = 0.0f;

    glm::vec3 anchor{0.0f};
    glm::vec3 joint{0.0f};
    glm::vec3 bucketTop{0.0f};

    glm::vec3 previousVelocity{0.0f};

    glm::vec2 swing{0.0f};
    glm::vec2 swingVelocity{0.0f};

    std::string notice;

    float noticeTime = 0.0f;


    // ==========================================
    // HUD RESOURCES
    // ==========================================

    struct HUDVertex
    {
        glm::vec2 position;
        glm::vec4 color;
    };

    GLuint hudVAO = 0;
    GLuint hudVBO = 0;
    GLuint hudProgram = 0;

    std::vector<HUDVertex> hudVertices;


    // ==========================================
    // CYLINDER AND FRUSTUM GENERATION
    // ==========================================

    static void addWall(
        std::vector<Vertex>& vertices,
        float bottomRadius,
        float topRadius,
        bool inside)
    {
        constexpr int segments = 40;

        for (int i = 0; i < segments; ++i)
        {
            float a =
                2.0f * PI * i / segments;

            float b =
                2.0f * PI * (i + 1) / segments;

            glm::vec3 n0 = glm::normalize(
                glm::vec3(
                    std::cos(a),
                    bottomRadius - topRadius,
                    std::sin(a)
                )
            );

            glm::vec3 n1 = glm::normalize(
                glm::vec3(
                    std::cos(b),
                    bottomRadius - topRadius,
                    std::sin(b)
                )
            );

            if (inside)
            {
                n0 = -n0;
                n1 = -n1;
            }

            Vertex p0{
                {
                    bottomRadius * std::cos(a),
                    0.0f,
                    bottomRadius * std::sin(a)
                },
                n0
            };

            Vertex p1{
                {
                    bottomRadius * std::cos(b),
                    0.0f,
                    bottomRadius * std::sin(b)
                },
                n1
            };

            Vertex p2{
                {
                    topRadius * std::cos(b),
                    1.0f,
                    topRadius * std::sin(b)
                },
                n1
            };

            Vertex p3{
                {
                    topRadius * std::cos(a),
                    1.0f,
                    topRadius * std::sin(a)
                },
                n0
            };

            if (inside)
            {
                vertices.insert(
                    vertices.end(),
                    {p0, p1, p2, p0, p2, p3}
                );
            }
            else
            {
                vertices.insert(
                    vertices.end(),
                    {p0, p2, p1, p0, p3, p2}
                );
            }
        }
    }


    // ==========================================
    // RING AND DISK GENERATION
    // ==========================================

    static std::vector<Vertex> makeRing(
        float innerRadius,
        float outerRadius)
    {
        constexpr int segments = 64;

        std::vector<Vertex> vertices;

        glm::vec3 normal(0.0f, 1.0f, 0.0f);

        for (int i = 0; i < segments; ++i)
        {
            float a =
                2.0f * PI * i / segments;

            float b =
                2.0f * PI * (i + 1) / segments;

            auto point = [&](float r, float angle)
            {
                return Vertex{
                    {
                        r * std::cos(angle),
                        0.0f,
                        r * std::sin(angle)
                    },
                    normal
                };
            };

            Vertex p0 = point(innerRadius, a);
            Vertex p1 = point(outerRadius, a);
            Vertex p2 = point(outerRadius, b);
            Vertex p3 = point(innerRadius, b);

            vertices.insert(
                vertices.end(),
                {p0, p2, p1, p0, p3, p2}
            );
        }

        return vertices;
    }


    static glm::mat4 transform(
        glm::vec3 position,
        glm::vec3 scale)
    {
        return glm::scale(
            glm::translate(
                glm::mat4(1.0f),
                position
            ),
            scale
        );
    }


    static void drawShape(
        const Geometry& shape,
        const Shader& shader,
        const glm::mat4& matrix,
        glm::vec3 color)
    {
        shader.setMat4("uModel", matrix);
        shader.setVec3("uColor", color);
        shader.setFloat("uMaterial", 0.0f);

        shape.draw();
    }


    // ==========================================
    // DRAW CABLE BETWEEN TWO POINTS
    // ==========================================

    void drawCable(
        const Shader& shader,
        glm::vec3 start,
        glm::vec3 end,
        float radius,
        glm::vec3 color) const
    {
        glm::vec3 difference = end - start;

        float length =
            glm::length(difference);

        if (length < 0.001f)
            return;

        glm::quat rotation = glm::rotation(
            glm::vec3(0.0f, 1.0f, 0.0f),
            difference / length
        );

        glm::mat4 matrix = glm::translate(
            glm::mat4(1.0f),
            start
        );

        matrix *= glm::mat4_cast(rotation);

        matrix = glm::scale(
            matrix,
            glm::vec3(radius, length, radius)
        );

        drawShape(
            rod, shader, matrix, color
        );
    }


    // ==========================================
    // HUD SHADERS
    // ==========================================

    static GLuint compile(
        GLenum type,
        const char* source)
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
                std::string("Bucket HUD shader: ") +
                log
            );
        }

        return shader;
    }


    void initializeHUD()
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
                    0.0, 1.0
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

        GLuint vs = compile(
            GL_VERTEX_SHADER, vert
        );

        GLuint fs = compile(
            GL_FRAGMENT_SHADER, frag
        );

        hudProgram = glCreateProgram();

        glAttachShader(hudProgram, vs);
        glAttachShader(hudProgram, fs);

        glLinkProgram(hudProgram);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint success = 0;

        glGetProgramiv(
            hudProgram, GL_LINK_STATUS, &success
        );

        if (!success)
        {
            glDeleteProgram(hudProgram);
            hudProgram = 0;

            throw std::runtime_error(
                "Bucket HUD linking failed"
            );
        }

        glGenVertexArrays(1, &hudVAO);
        glGenBuffers(1, &hudVBO);

        glBindVertexArray(hudVAO);

        glBindBuffer(GL_ARRAY_BUFFER, hudVBO);

        glVertexAttribPointer(
            0, 2, GL_FLOAT, GL_FALSE,
            sizeof(HUDVertex),
            reinterpret_cast<void*>(
                offsetof(HUDVertex, position)
            )
        );

        glEnableVertexAttribArray(0);

        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE,
            sizeof(HUDVertex),
            reinterpret_cast<void*>(
                offsetof(HUDVertex, color)
            )
        );

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        hudVertices.reserve(20000);
    }


    // ==========================================
    // BITMAP FONT
    // ==========================================

    using Glyph = std::array<unsigned char, 7>;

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


    void hudRect(
        float x, float y,
        float w, float h,
        glm::vec4 color)
    {
        auto add = [&](float px, float py)
        {
            hudVertices.push_back({
                {px, py}, color
            });
        };

        add(x, y);
        add(x + w, y);
        add(x + w, y + h);

        add(x, y);
        add(x + w, y + h);
        add(x, y + h);
    }


    void hudText(
        float x,
        float y,
        const std::string& value,
        glm::vec4 color,
        float scale = 1.0f)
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
                        hudRect(
                            x + col * scale,
                            y + row * scale,
                            scale, scale,
                            color
                        );
                    }
                }
            }

            x += 6.0f * scale;
        }
    }


    static std::string decimal(float value)
    {
        std::ostringstream stream;

        stream << std::fixed
               << std::setprecision(1)
               << value;

        return stream.str();
    }


    void setNotice(
        const std::string& message)
    {
        notice = message;
        noticeTime = 3.0f;
    }


public:

    // ==========================================
    // CONSTRUCTOR
    // ==========================================

    WaterBucket()
    {
        std::vector<Vertex> bucketVertices;

        addWall(
            bucketVertices,
            0.48f, 0.68f, false
        );

        addWall(
            bucketVertices,
            0.45f, 0.64f, true
        );

        shell.upload(bucketVertices);

        std::vector<Vertex> rodVertices;

        addWall(
            rodVertices,
            1.0f, 1.0f, false
        );

        rod.upload(rodVertices);

        disk.upload(
            makeRing(0.0f, 1.0f)
        );

        rim.upload(
            makeRing(0.62f, 0.72f)
        );

        ripple.upload(
            makeRing(0.97f, 1.0f)
        );

        initializeHUD();
    }


    ~WaterBucket()
    {
        glDeleteBuffers(1, &hudVBO);
        glDeleteVertexArrays(1, &hudVAO);
        glDeleteProgram(hudProgram);
    }

    WaterBucket(const WaterBucket&) = delete;

    WaterBucket& operator=(const WaterBucket&) = delete;


    // ==========================================
    // PUBLIC STATE
    // ==========================================

    bool isDeployed() const
    {
        return deployed;
    }

    bool isFilling() const
    {
        return filling;
    }

    bool isSubmerged() const
    {
        return submerged;
    }

    bool isDropping() const
    {
        return dropping;
    }

    float waterAmount() const
    {
        return water;
    }

    float waterPercent() const
    {
        return water / CAPACITY;
    }

    float cableLength() const
    {
        return actualLength;
    }

    glm::vec3 getBucketPosition() const
    {
        return bucketTop -
            glm::vec3(
                0.0f,
                BUCKET_HEIGHT * 0.5f,
                0.0f
            );
    }

    glm::vec3 getOutletPosition() const
    {
        return bucketTop -
            glm::vec3(
                0.0f,
                BUCKET_HEIGHT + 0.08f,
                0.0f
            );
    }


    // ==========================================
    // WATER RELEASE
    // ==========================================

    float requestedDischarge(float dt) const
    {
        if (!deployed || submerged ||
            water <= 0.0f)
        {
            return 0.0f;
        }

        return std::min(
            water,
            DROP_RATE *
                std::clamp(dt, 0.0f, 0.1f)
        );
    }

    void consumeWater(float litres)
    {
        float used = std::clamp(
            litres, 0.0f, water
        );

        water -= used;

        dropping = used > 0.0f;

        if (dropping)
        {
            filling = false;
            noticeTime = 0.0f;
        }
    }

    void stopDropping()
    {
        dropping = false;
    }


    // ==========================================
    // DEPLOY OR STOW
    // ==========================================

    void toggle(
        bool engineReady,
        float helicopterAltitude)
    {
        if (deployed)
        {
            if (water > 0.01f)
            {
                setNotice("EMPTY BUCKET TO STOW");
                return;
            }

            deployed = false;
            submerged = false;
            filling = false;
            dropping = false;
            cableLimited = false;

            swing = glm::vec2(0.0f);
            swingVelocity = glm::vec2(0.0f);

            setNotice("BUCKET STOWED");

            return;
        }

        if (!engineReady)
        {
            setNotice("START ENGINE FIRST");
            return;
        }

        if (helicopterAltitude < 3.0f)
        {
            setNotice("ASCEND ABOVE ALT 3");
            return;
        }

        deployed = true;

        requestedLength = 2.0f;
        actualLength = 2.0f;

        swing = glm::vec2(0.0f);
        swingVelocity = glm::vec2(0.0f);

        setNotice("BUCKET DEPLOYED");
    }


    // ==========================================
    // BUCKET PHYSICS AND LAKE COLLECTION
    // ==========================================

    template<typename SurfaceFunction,
             typename LakeFunction>

    void update(
        float dt,
        const glm::mat4& helicopterRoot,
        glm::vec3 helicopterVelocity,
        glm::vec3 wind,

        bool lowerCable,
        bool raiseCable,
        bool collectWater,

        float waterLevel,

        SurfaceFunction surfaceHeight,
        LakeFunction lakeDistance)
    {
        dt = std::clamp(dt, 0.0f, 0.1f);

        noticeTime = std::max(
            0.0f, noticeTime - dt
        );

        glm::vec3 acceleration(0.0f);

        if (previousVelocityValid &&
            dt > 0.0001f)
        {
            acceleration =
                (helicopterVelocity -
                 previousVelocity) / dt;
        }

        previousVelocity = helicopterVelocity;

        previousVelocityValid = true;

        anchor = glm::vec3(
            helicopterRoot *
            glm::vec4(
                0.0f, 0.42f, -0.15f, 1.0f
            )
        );

        if (!deployed)
        {
            submerged = false;
            filling = false;
            dropping = false;
            return;
        }


        // Cable movement.

        float winchInput =
            float(lowerCable) - float(raiseCable);

        requestedLength = std::clamp(
            requestedLength +
                winchInput * 1.8f * dt,

            MIN_CABLE,
            MAX_CABLE
        );


        // Damped bucket swinging.

        glm::vec2 targetSwing(
            -acceleration.x * 0.035f +
                wind.x * 0.025f,

            -acceleration.z * 0.035f +
                wind.z * 0.025f
        );

        float magnitude =
            glm::length(targetSwing);

        if (magnitude > 0.38f)
        {
            targetSwing *=
                0.38f / magnitude;
        }

        float remaining = dt;

        while (remaining > 0.00001f)
        {
            float step =
                std::min(remaining, 0.02f);

            float stiffness =
                10.0f /
                std::max(requestedLength, 1.5f);

            swingVelocity +=
                (
                    (targetSwing - swing) *
                        stiffness -
                    swingVelocity * 2.0f
                ) * step;

            swing += swingVelocity * step;

            float length = glm::length(swing);

            if (length > 0.40f)
            {
                swing *= 0.40f / length;

                swingVelocity *= 0.3f;
            }

            remaining -= step;
        }

        glm::vec3 cableDirection(
            swing.x,

            -std::sqrt(
                std::max(
                    0.0f,
                    1.0f - glm::dot(swing, swing)
                )
            ),

            swing.y
        );


        // Terrain and lake clearance.

        actualLength = requestedLength;

        for (int i = 0; i < 4; ++i)
        {
            glm::vec3 candidate =
                anchor +
                cableDirection * actualLength;

            bool insideLake =
                lakeDistance(
                    candidate.x,
                    candidate.z
                ) < 0.92f;

            float minimumBottom =
                insideLake

                    ? waterLevel - 1.20f

                    : surfaceHeight(
                        candidate.x,
                        candidate.z
                    ) + 0.12f;

            float maxLength =
                (
                    anchor.y -
                    minimumBottom -
                    BRIDLE_HEIGHT -
                    BUCKET_HEIGHT
                ) /
                std::max(
                    -cableDirection.y,
                    0.1f
                );

            actualLength = std::min(
                actualLength,

                std::max(
                    0.25f,
                    maxLength
                )
            );
        }

        cableLimited =
            actualLength <
            requestedLength - 0.05f;

        joint =
            anchor +
            cableDirection * actualLength;

        bucketTop =
            joint -
            glm::vec3(
                0.0f, BRIDLE_HEIGHT, 0.0f
            );


        // Water collection.

        bool bucketOverLake =
            lakeDistance(
                bucketTop.x,
                bucketTop.z
            ) < 0.92f;

        waterGap =
            bucketTop.y - waterLevel;

        submerged =
            bucketOverLake &&
            waterGap <= 0.08f &&
            bucketTop.y - BUCKET_HEIGHT
                < waterLevel - 0.45f;

        bool stableHover =
            glm::length(helicopterVelocity) <
            2.0f;

        filling =
            collectWater &&
            submerged &&
            stableHover &&
            water < CAPACITY;

        if (filling)
        {
            water = std::min(
                CAPACITY,
                water + FILL_RATE * dt
            );

            noticeTime = 0.0f;
        }
    }


    // ==========================================
    // DRAW BUCKET
    // ==========================================

    void draw(
        const Shader& shader,
        bool shadowPass = false) const
    {
        if (!deployed)
            return;

        shader.use();

        glm::vec3 orange(
            0.96f, 0.30f, 0.035f
        );

        glm::vec3 cableColor(
            0.17f, 0.18f, 0.19f
        );

        glm::vec3 metal(
            0.30f, 0.32f, 0.33f
        );

        glm::vec3 stripe(
            0.92f, 0.81f, 0.57f
        );


        // Suspension cable.

        drawCable(
            shader,
            anchor,
            joint,
            0.025f,
            cableColor
        );


        // Three supporting bridle cables.

        for (int i = 0; i < 3; ++i)
        {
            float angle =
                2.0f * PI * i / 3.0f;

            glm::vec3 attachment =
                bucketTop +
                glm::vec3(
                    std::cos(angle) * 0.64f,
                    0.0f,
                    std::sin(angle) * 0.64f
                );

            drawCable(
                shader,
                joint,
                attachment,
                0.016f,
                cableColor
            );
        }

        glm::vec3 bottom =
            bucketTop -
            glm::vec3(
                0.0f, BUCKET_HEIGHT, 0.0f
            );


        // Bucket walls.

        drawShape(
            shell,
            shader,

            transform(
                bottom,
                {1.0f, BUCKET_HEIGHT, 1.0f}
            ),

            orange
        );


        // Bucket bottom.

        drawShape(
            disk,
            shader,

            transform(
                bottom +
                    glm::vec3(0.0f, 0.005f, 0.0f),

                {0.48f, 1.0f, 0.48f}
            ),

            orange * 0.75f
        );


        // Upper rim.

        drawShape(
            rim,
            shader,

            transform(
                bucketTop,
                glm::vec3(1.0f)
            ),

            metal
        );


        // Reflective stripe.

        drawShape(
            rod,
            shader,

            transform(
                bottom +
                    glm::vec3(0.0f, 0.45f, 0.0f),

                {0.602f, 0.055f, 0.602f}
            ),

            stripe
        );


        // Bottom discharge valve.

        drawShape(
            rod,
            shader,

            transform(
                bottom -
                    glm::vec3(0.0f, 0.10f, 0.0f),

                {0.20f, 0.10f, 0.20f}
            ),

            dropping
                ? glm::vec3(0.12f, 0.35f, 0.48f)
                : metal
        );


        // Water surface inside the bucket.

        if (!shadowPass && water > 0.1f)
        {
            float fraction =
                waterPercent();

            float waterHeight =
                0.04f + fraction * 0.80f;

            float radius =
                0.45f + fraction * 0.18f;

            drawShape(
                disk,
                shader,

                transform(
                    bottom +
                        glm::vec3(
                            0.0f,
                            waterHeight,
                            0.0f
                        ),

                    {radius, 1.0f, radius}
                ),

                {0.12f, 0.48f, 0.67f}
            );
        }

        glBindVertexArray(0);
    }


    // ==========================================
    // LAKE RIPPLES AND SPLASHES
    // ==========================================

    template<typename LakeFunction>

    void drawLakeEffects(
        const Shader& shader,
        float time,

        glm::vec3 helicopterPosition,
        float rpm,
        float waterLevel,

        LakeFunction lakeDistance) const
    {
        shader.use();

        auto drawRipples = [&](
            glm::vec3 center,
            float maximumRadius)
        {
            for (int i = 0; i < 4; ++i)
            {
                float phase =
                    std::fmod(
                        time * 0.65f +
                        i * 0.25f,
                        1.0f
                    );

                float radius =
                    0.30f +
                    phase * maximumRadius;

                bool inside =
                    lakeDistance(
                        center.x + radius,
                        center.z
                    ) < 0.98f &&

                    lakeDistance(
                        center.x - radius,
                        center.z
                    ) < 0.98f &&

                    lakeDistance(
                        center.x,
                        center.z + radius
                    ) < 0.98f &&

                    lakeDistance(
                        center.x,
                        center.z - radius
                    ) < 0.98f;

                if (!inside)
                    continue;

                float brightness =
                    1.0f - phase * 0.55f;

                drawShape(
                    ripple,
                    shader,

                    transform(
                        {
                            center.x,

                            waterLevel +
                                0.035f +
                                i * 0.002f,

                            center.z
                        },

                        {radius, 1.0f, radius}
                    ),

                    glm::vec3(
                        0.35f, 0.68f, 0.76f
                    ) * brightness
                );
            }
        };


        // Rotor downwash.

        if (
            rpm >= 240.0f &&

            helicopterPosition.y -
                waterLevel < 8.0f &&

            lakeDistance(
                helicopterPosition.x,
                helicopterPosition.z
            ) < 0.90f
        )
        {
            drawRipples(
                helicopterPosition,
                3.5f
            );
        }


        // Submerged bucket interaction.

        if (deployed && submerged)
        {
            drawRipples(bucketTop, 2.0f);

            for (int i = 0; i < 16; ++i)
            {
                float phase =
                    std::fmod(
                        time * 1.7f +
                        i * 0.113f,
                        1.0f
                    );

                float angle =
                    i * 2.399963f;

                float radius =
                    0.62f + phase * 0.65f;

                float height =
                    0.75f *
                    4.0f *
                    phase *
                    (1.0f - phase);

                glm::vec3 position(
                    bucketTop.x +
                        std::cos(angle) * radius,

                    waterLevel + 0.04f + height,

                    bucketTop.z +
                        std::sin(angle) * radius
                );

                if (
                    lakeDistance(
                        position.x,
                        position.z
                    ) >= 0.98f
                )
                {
                    continue;
                }

                float size =
                    0.025f +
                    (1.0f - phase) * 0.025f;

                drawShape(
                    rod,
                    shader,

                    transform(
                        position,
                        {size, size * 2.5f, size}
                    ),

                    {0.45f, 0.76f, 0.92f}
                );
            }
        }

        glBindVertexArray(0);
    }


    // ==========================================
    // BUCKET STATUS
    // ==========================================

    std::string status(bool overLake) const
    {
        if (dropping)
            return "RELEASING WATER";

        if (filling)
            return "FILLING";

        if (noticeTime > 0.0f)
            return notice;

        if (!deployed)
            return "STOWED";

        if (water >= CAPACITY)
            return "FULL - HOLD G TO DROP";

        if (submerged)
            return "HOLD F TO FILL";

        if (overLake && waterGap > 0.08f)
            return "LOWER BUCKET OR DESCEND";

        if (water > 0.0f)
            return "HOLD G TO DROP";

        if (cableLimited)
            return "CABLE CLEARANCE LIMIT";

        return "EMPTY - FLY TO LAKE";
    }


    // ==========================================
    // UPDATED FIREFIGHTING HUD
    // ==========================================

    void drawHUD(
        int width,
        int height,
        bool overLake,
        bool collisionBlocked,

        int extinguished = 0,
        int wetTrees = 0,

        float deliveredWater = 0.0f,

        std::size_t steamCount = 0)
    {
        if (width < 480 || height < 340)
            return;

        hudVertices.clear();

        float scale = std::clamp(
            width / 900.0f,
            1.0f, 2.0f
        );

        float w = width / scale;
        float h = height / scale;

        float panelWidth = 296.0f;

        float x = (w - panelWidth) * 0.5f;
        float y = h - 172.0f;

        glm::vec4 white(
            0.92f, 0.96f, 0.98f, 1.0f
        );

        glm::vec4 blue(
            0.37f, 0.82f, 1.0f, 1.0f
        );

        glm::vec4 green(
            0.45f, 1.0f, 0.72f, 1.0f
        );

        glm::vec4 orange(
            1.0f, 0.60f, 0.25f, 1.0f
        );

        hudRect(
            x, y,
            panelWidth, 129.0f,

            {0.025f, 0.055f, 0.075f, 0.88f}
        );

        hudRect(
            x, y, panelWidth, 2.0f, blue
        );

        hudText(
            x + 8, y + 8,
            "FIREFIGHTING SYSTEM",
            blue
        );

        hudText(
            x + 8, y + 21,

            "WATER: " +
            std::to_string(int(water)) +
            "/1000 L",

            white
        );

        hudText(
            x + 215, y + 21,

            std::to_string(
                int(waterPercent() * 100.0f)
            ) + "%",

            blue
        );

        hudRect(
            x + 8, y + 32,
            panelWidth - 16, 6,

            {0.16f, 0.24f, 0.29f, 1.0f}
        );

        hudRect(
            x + 8, y + 32,

            (panelWidth - 16) *
                waterPercent(),

            6, blue
        );

        hudText(
            x + 8, y + 44,

            "CABLE: " +
            decimal(
                deployed ? actualLength : 0.0f
            ) +

            (cableLimited ? " LIMIT" : " UNITS"),

            white
        );

        std::string gap =
            "WATER GAP: --";

        if (overLake && deployed)
        {
            gap = submerged

                ? "BUCKET SUBMERGED"

                : "WATER GAP: " +
                    decimal(
                        std::max(0.0f, waterGap)
                    );
        }

        hudText(
            x + 8, y + 57,
            gap, blue
        );

        hudText(
            x + 8, y + 70,

            "EXTINGUISHED: " +
            std::to_string(extinguished) +

            "  WET: " +
            std::to_string(wetTrees),

            green
        );

        hudText(
            x + 8, y + 83,

            "APPLIED: " +
            std::to_string(int(deliveredWater)) +

            " L  STEAM: " +
            std::to_string(steamCount),

            white
        );

        std::string message =
            collisionBlocked

                ? "OBSTACLE - ASCEND"

                : status(overLake);

        hudText(
            x + 8, y + 96,
            message,

            collisionBlocked
                ? orange : green
        );

        hudText(
            x + 8, y + 112,
            "B: BUCKET N/M: CABLE F: FILL G: DROP",
            white
        );


        // Render HUD.

        glDisable(GL_DEPTH_TEST);

        glDepthMask(GL_FALSE);

        glEnable(GL_BLEND);

        glBlendEquation(GL_FUNC_ADD);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );

        glUseProgram(hudProgram);

        glUniform2f(
            glGetUniformLocation(
                hudProgram,
                "uScreen"
            ),
            w, h
        );

        glBindVertexArray(hudVAO);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            hudVBO
        );

        glBufferData(
            GL_ARRAY_BUFFER,

            hudVertices.size() *
                sizeof(HUDVertex),

            hudVertices.data(),

            GL_STREAM_DRAW
        );

        glDrawArrays(
            GL_TRIANGLES,
            0,
            GLsizei(hudVertices.size())
        );

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glDisable(GL_BLEND);

        glDepthMask(GL_TRUE);

        glEnable(GL_DEPTH_TEST);
    }
};