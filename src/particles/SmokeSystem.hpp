#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>

#include <vector>
#include <random>
#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/Shader.hpp"
#include "particles/FireSystem.hpp"


class SmokeSystem
{
private:

    struct Particle
    {
        glm::vec3 position;

        glm::vec3 velocity;

        float age;
        float lifetime;
        float size;
        float seed;
    };


    struct GPUInstance
    {
        glm::vec4 positionSize;

        glm::vec4 parameters;
    };


    static constexpr int MAX_PARTICLES = 600;

    GLuint VAO = 0;

    GLuint quadVBO = 0;

    GLuint instanceVBO = 0;

    std::vector<Particle> particles;

    std::vector<GPUInstance> instances;

    std::vector<float> emissionCarry;

    std::mt19937 rng{932};


    // ==========================================
    // RANDOM NUMBER GENERATOR
    // ==========================================

    float randomFloat(float minimum, float maximum)
    {
        std::uniform_real_distribution<float>
            distribution(minimum, maximum);

        return distribution(rng);
    }


    // ==========================================
    // CREATE SMOKE PARTICLE
    // ==========================================

    void spawn(
        const FireSystem::FireSource& source,
        float intensity)
    {
        if (particles.size() >= MAX_PARTICLES)
            return;

        Particle p{};

        float angle =
            randomFloat(0.0f, 6.2831853f);

        float radius =
            randomFloat(0.0f, 0.85f);

        p.position =
            source.position +
            glm::vec3(
                std::cos(angle) * radius,
                randomFloat(1.8f, 3.2f),
                std::sin(angle) * radius
            );

        p.velocity = glm::vec3(
            randomFloat(-0.25f, 0.25f),
            randomFloat(1.6f, 2.6f),
            randomFloat(-0.25f, 0.25f)
        );

        p.age = 0.0f;

        p.lifetime =
            randomFloat(5.0f, 8.0f);

        p.size =
            randomFloat(1.3f, 2.0f) *
            std::sqrt(intensity);

        p.seed =
            randomFloat(0.0f, 100.0f);

        particles.push_back(p);
    }


public:

    // ==========================================
    // CONSTRUCTOR
    // ==========================================

    SmokeSystem()
    {
        particles.reserve(MAX_PARTICLES);

        instances.reserve(MAX_PARTICLES);

        const float quadVertices[] =
        {
            -0.5f, -0.5f,
             0.5f, -0.5f,
             0.5f,  0.5f,

            -0.5f, -0.5f,
             0.5f,  0.5f,
            -0.5f,  0.5f
        };

        glGenVertexArrays(1, &VAO);

        glGenBuffers(1, &quadVBO);

        glGenBuffers(1, &instanceVBO);

        glBindVertexArray(VAO);


        // Upload shared quad geometry.

        glBindBuffer(
            GL_ARRAY_BUFFER,
            quadVBO
        );

        glBufferData(
            GL_ARRAY_BUFFER,
            sizeof(quadVertices),
            quadVertices,
            GL_STATIC_DRAW
        );

        glVertexAttribPointer(
            0,
            2,
            GL_FLOAT,
            GL_FALSE,
            2 * sizeof(float),
            nullptr
        );

        glEnableVertexAttribArray(0);


        // Allocate instance buffer.

        glBindBuffer(
            GL_ARRAY_BUFFER,
            instanceVBO
        );

        glBufferData(
            GL_ARRAY_BUFFER,
            MAX_PARTICLES * sizeof(GPUInstance),
            nullptr,
            GL_STREAM_DRAW
        );


        // Attribute 1: Position and size.

        glVertexAttribPointer(
            1,
            4,
            GL_FLOAT,
            GL_FALSE,
            sizeof(GPUInstance),

            reinterpret_cast<void*>(
                offsetof(
                    GPUInstance,
                    positionSize
                )
            )
        );

        glEnableVertexAttribArray(1);

        glVertexAttribDivisor(1, 1);


        // Attribute 2: Particle parameters.

        glVertexAttribPointer(
            2,
            4,
            GL_FLOAT,
            GL_FALSE,
            sizeof(GPUInstance),

            reinterpret_cast<void*>(
                offsetof(
                    GPUInstance,
                    parameters
                )
            )
        );

        glEnableVertexAttribArray(2);

        glVertexAttribDivisor(2, 1);

        glBindVertexArray(0);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            0
        );
    }


    // ==========================================
    // DESTRUCTOR
    // ==========================================

    ~SmokeSystem()
    {
        glDeleteBuffers(1, &quadVBO);

        glDeleteBuffers(1, &instanceVBO);

        glDeleteVertexArrays(1, &VAO);
    }

    SmokeSystem(const SmokeSystem&) = delete;

    SmokeSystem& operator=(
        const SmokeSystem&
    ) = delete;


    // ==========================================
    // GET PARTICLE COUNT
    // ==========================================

    std::size_t particleCount() const
    {
        return particles.size();
    }


    // ==========================================
    // CLEAR ALL SMOKE
    // ==========================================

    void clear()
    {
        particles.clear();

        std::fill(
            emissionCarry.begin(),
            emissionCarry.end(),
            0.0f
        );
    }


    // ==========================================
    // UPDATE SMOKE SIMULATION
    // ==========================================

    void update(
        float deltaTime,
        float time,

        const glm::vec3& wind,

        const std::vector<
            FireSystem::FireSource
        >& sources,

        float globalIntensity,

        float emissionScale = 1.0f)
    {
        emissionScale =
            std::clamp(
                emissionScale,
                0.0f,
                1.0f
            );

        if (emissionCarry.size() != sources.size())
        {
            emissionCarry.assign(
                sources.size(),
                0.0f
            );
        }


        // Update existing smoke particles.

        for (auto& p : particles)
        {
            p.age += deltaTime;


            // Small turbulent motion.

            glm::vec3 turbulence(
                std::sin(
                    time * 1.7f + p.seed
                ),

                0.0f,

                std::cos(
                    time * 1.3f + p.seed
                )
            );

            turbulence *= 0.45f;


            // Smoke gradually follows wind.

            glm::vec3 targetVelocity =
                wind * 1.5f +
                turbulence;

            float response =
                1.0f -
                std::exp(
                    -0.9f * deltaTime
                );

            p.velocity.x =
                glm::mix(
                    p.velocity.x,
                    targetVelocity.x,
                    response
                );

            p.velocity.z =
                glm::mix(
                    p.velocity.z,
                    targetVelocity.z,
                    response
                );


            // Smoke rises and gradually slows.

            p.velocity.y =
                glm::mix(
                    p.velocity.y,
                    0.7f,

                    std::clamp(
                        deltaTime * 0.25f,
                        0.0f,
                        1.0f
                    )
                );

            p.position +=
                p.velocity * deltaTime;
        }


        // Remove expired particles.

        particles.erase(
            std::remove_if(
                particles.begin(),
                particles.end(),

                [](const Particle& p)
                {
                    return p.age >= p.lifetime;
                }
            ),

            particles.end()
        );


        // Generate smoke from active fires.

        for (std::size_t i = 0;
             i < sources.size(); ++i)
        {
            float intensity =
                std::clamp(
                    globalIntensity *
                    sources[i].intensity,
                    0.0f,
                    2.0f
                );


            // Burnt or inactive trees
            // stop producing new smoke.

            if (intensity <= 0.0f)
            {
                emissionCarry[i] = 0.0f;

                continue;
            }


            // Limit total smoke emission.

            emissionCarry[i] +=
                13.0f *
                intensity *
                emissionScale *
                deltaTime;

            while (emissionCarry[i] >= 1.0f)
            {
                spawn(
                    sources[i],
                    intensity
                );

                emissionCarry[i] -= 1.0f;
            }
        }
    }


    // ==========================================
    // RENDER SMOKE
    // ==========================================

    void draw(
        const Shader& shader,

        const glm::mat4& view,
        const glm::mat4& projection,

        const glm::vec3& cameraRight,
        const glm::vec3& cameraUp,
        const glm::vec3& skyColor,

        float time)
    {
        if (particles.empty())
            return;

        instances.clear();


        // Prepare GPU instance data.

        for (const auto& p : particles)
        {
            float life =
                p.age / p.lifetime;

            float expandedSize =
                p.size *
                (1.0f + life * 2.0f);

            GPUInstance instance{};

            instance.positionSize =
                glm::vec4(
                    p.position,
                    expandedSize
                );

            instance.parameters =
                glm::vec4(
                    life,

                    p.seed,

                    p.seed +
                    p.age * 0.15f,

                    0.0f
                );

            instances.push_back(instance);
        }


        // Sort particles farthest to nearest.

        std::sort(
            instances.begin(),
            instances.end(),

            [&](const GPUInstance& a,
                const GPUInstance& b)
            {
                float depthA =
                    (
                        view *
                        glm::vec4(
                            glm::vec3(a.positionSize),
                            1.0f
                        )
                    ).z;

                float depthB =
                    (
                        view *
                        glm::vec4(
                            glm::vec3(b.positionSize),
                            1.0f
                        )
                    ).z;

                return depthA < depthB;
            }
        );


        // Configure smoke shader.

        shader.use();

        shader.setMat4(
            "uView",
            view
        );

        shader.setMat4(
            "uProjection",
            projection
        );

        shader.setVec3(
            "uCameraRight",
            cameraRight
        );

        shader.setVec3(
            "uCameraUp",
            cameraUp
        );

        shader.setVec3(
            "uSkyColor",
            skyColor
        );

        shader.setFloat(
            "uTime",
            time
        );


        // Enable transparent rendering.

        glEnable(GL_BLEND);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );

        glDepthMask(GL_FALSE);


        // Upload particle instance data.

        glBindBuffer(
            GL_ARRAY_BUFFER,
            instanceVBO
        );

        glBufferSubData(
            GL_ARRAY_BUFFER,
            0,

            instances.size() *
                sizeof(GPUInstance),

            instances.data()
        );


        // Draw all smoke particles.

        glBindVertexArray(VAO);

        glDrawArraysInstanced(
            GL_TRIANGLES,
            0,
            6,

            static_cast<GLsizei>(
                instances.size()
            )
        );


        // Restore OpenGL rendering state.

        glBindVertexArray(0);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            0
        );

        glDepthMask(GL_TRUE);

        glDisable(GL_BLEND);
    }
};