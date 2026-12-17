#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>

#include <vector>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstddef>

#include "core/Shader.hpp"


class FireSystem
{
public:

    struct FireSource
    {
        glm::vec3 position{0.0f};

        float intensity = 1.0f;
    };


private:

    struct Particle
    {
        glm::vec3 position;
        glm::vec3 velocity;

        float age;
        float lifetime;
        float size;
        float seed;

        bool ember;
    };

    struct GPUInstance
    {
        glm::vec4 positionSize;
        glm::vec4 parameters;
    };

    static constexpr int MAX_PARTICLES = 2400;

    GLuint VAO = 0;
    GLuint quadVBO = 0;
    GLuint instanceVBO = 0;

    std::vector<Particle> particles;

    std::vector<FireSource> sources;

    std::vector<float> flameCarry;
    std::vector<float> emberCarry;

    std::vector<GPUInstance> flames;
    std::vector<GPUInstance> embers;

    std::mt19937 rng{728};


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
    // CREATE FIRE OR EMBER PARTICLE
    // ==========================================

    void spawn(
        const FireSource& source,
        bool ember,
        float intensity)
    {
        if (particles.size() >= MAX_PARTICLES)
            return;

        Particle p{};

        float angle =
            randomFloat(0.0f, 6.2831853f);

        float radius =
            std::sqrt(randomFloat(0.0f, 1.0f)) *
            0.85f;

        p.position =
            source.position +
            glm::vec3(
                std::cos(angle) * radius,
                randomFloat(0.05f, 0.85f),
                std::sin(angle) * radius
            );

        p.age = 0.0f;

        p.seed =
            randomFloat(0.0f, 100.0f);

        p.ember = ember;


        // Glowing embers.

        if (ember)
        {
            p.velocity = glm::vec3(
                randomFloat(-0.8f, 0.8f),
                randomFloat(2.2f, 4.5f),
                randomFloat(-0.8f, 0.8f)
            );

            p.lifetime =
                randomFloat(1.5f, 3.5f);

            p.size =
                randomFloat(0.05f, 0.14f);
        }

        // Flame particles.

        else
        {
            p.velocity = glm::vec3(
                randomFloat(-0.25f, 0.25f),
                randomFloat(1.4f, 2.7f),
                randomFloat(-0.25f, 0.25f)
            );

            p.lifetime =
                randomFloat(0.75f, 1.65f);

            p.size =
                randomFloat(0.9f, 1.8f) *
                std::sqrt(intensity);
        }

        particles.push_back(p);
    }


    // ==========================================
    // INSTANCED PARTICLE DRAWING
    // ==========================================

    void drawBatch(
        const std::vector<GPUInstance>& batch,
        bool additive)
    {
        if (batch.empty())
            return;

        if (additive)
        {
            glBlendFunc(
                GL_SRC_ALPHA,
                GL_ONE
            );
        }
        else
        {
            glBlendFunc(
                GL_SRC_ALPHA,
                GL_ONE_MINUS_SRC_ALPHA
            );
        }

        glBindBuffer(
            GL_ARRAY_BUFFER,
            instanceVBO
        );

        glBufferSubData(
            GL_ARRAY_BUFFER,
            0,
            batch.size() * sizeof(GPUInstance),
            batch.data()
        );

        glBindVertexArray(VAO);

        glDrawArraysInstanced(
            GL_TRIANGLES,
            0,
            6,
            static_cast<GLsizei>(batch.size())
        );
    }


public:

    // ==========================================
    // CONSTRUCTOR
    // ==========================================

    FireSystem()
    {
        particles.reserve(MAX_PARTICLES);

        flames.reserve(MAX_PARTICLES);

        embers.reserve(MAX_PARTICLES);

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

        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }


    // ==========================================
    // DESTRUCTOR
    // ==========================================

    ~FireSystem()
    {
        glDeleteBuffers(1, &quadVBO);

        glDeleteBuffers(1, &instanceVBO);

        glDeleteVertexArrays(1, &VAO);
    }

    FireSystem(const FireSystem&) = delete;

    FireSystem& operator=(
        const FireSystem&
    ) = delete;


    // ==========================================
    // INITIALIZE FIRE SOURCES
    // ==========================================

    void setSources(
        const std::vector<FireSource>& newSources)
    {
        sources = newSources;

        flameCarry.assign(
            sources.size(),
            0.0f
        );

        emberCarry.assign(
            sources.size(),
            0.0f
        );

        particles.clear();
    }


    // ==========================================
    // UPDATE INDIVIDUAL FIRE SOURCE
    // ==========================================

    void setSourceIntensity(
        std::size_t index,
        float intensity)
    {
        if (index < sources.size())
        {
            sources[index].intensity =
                std::clamp(
                    intensity,
                    0.0f,
                    2.0f
                );
        }
    }


    // ==========================================
    // GET FIRE SOURCES
    // ==========================================

    const std::vector<FireSource>& getSources() const
    {
        return sources;
    }


    // ==========================================
    // CLEAR PARTICLES
    // ==========================================

    void clear()
    {
        particles.clear();

        std::fill(
            flameCarry.begin(),
            flameCarry.end(),
            0.0f
        );

        std::fill(
            emberCarry.begin(),
            emberCarry.end(),
            0.0f
        );
    }


    std::size_t particleCount() const
    {
        return particles.size();
    }


    // ==========================================
    // UPDATE PARTICLE SIMULATION
    // ==========================================

    void update(
        float deltaTime,
        glm::vec3 wind,
        float globalIntensity,
        float emissionScale = 1.0f)
    {
        emissionScale =
            std::clamp(
                emissionScale,
                0.0f,
                1.0f
            );


        // Update existing particles.

        for (auto& p : particles)
        {
            p.age += deltaTime;

            float windInfluence =
                p.ember ? 0.65f : 0.40f;

            p.velocity +=
                wind *
                windInfluence *
                deltaTime;

            // Simulated upward buoyancy.

            p.velocity.y +=
                (p.ember ? 0.12f : 0.35f) *
                deltaTime;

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


        // Generate particles from active fires.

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

            // Inactive trees cannot emit particles.

            if (intensity <= 0.0f)
            {
                flameCarry[i] = 0.0f;

                emberCarry[i] = 0.0f;

                continue;
            }


            // Shared particle emission budget.

            flameCarry[i] +=
                42.0f *
                intensity *
                emissionScale *
                deltaTime;

            emberCarry[i] +=
                18.0f *
                intensity *
                emissionScale *
                deltaTime;


            // Spawn flames.

            while (flameCarry[i] >= 1.0f)
            {
                spawn(
                    sources[i],
                    false,
                    intensity
                );

                flameCarry[i] -= 1.0f;
            }


            // Spawn glowing embers.

            while (emberCarry[i] >= 1.0f)
            {
                spawn(
                    sources[i],
                    true,
                    intensity
                );

                emberCarry[i] -= 1.0f;
            }
        }
    }


    // ==========================================
    // RENDER FIRE PARTICLES
    // ==========================================

    void draw(
        const Shader& shader,

        const glm::mat4& view,
        const glm::mat4& projection,

        const glm::vec3& cameraPosition,
        const glm::vec3& cameraRight,
        const glm::vec3& cameraUp,

        float time)
    {
        if (particles.empty())
            return;

        flames.clear();

        embers.clear();


        // Prepare GPU instance data.

        for (const auto& p : particles)
        {
            float age =
                p.age / p.lifetime;

            float size = p.size;

            if (!p.ember)
            {
                size *=
                    0.70f + age * 0.50f;
            }

            GPUInstance instance{};

            instance.positionSize =
                glm::vec4(
                    p.position,
                    size
                );

            instance.parameters =
                glm::vec4(
                    age,
                    p.ember ? 1.0f : 0.0f,
                    p.seed,
                    0.0f
                );

            if (p.ember)
            {
                embers.push_back(instance);
            }
            else
            {
                flames.push_back(instance);
            }
        }


        // Sort transparent flames back to front.

        std::sort(
            flames.begin(),
            flames.end(),

            [&](const GPUInstance& a,
                const GPUInstance& b)
            {
                glm::vec3 da =
                    glm::vec3(a.positionSize) -
                    cameraPosition;

                glm::vec3 db =
                    glm::vec3(b.positionSize) -
                    cameraPosition;

                return
                    glm::dot(da, da) >
                    glm::dot(db, db);
            }
        );


        // Configure shader.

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

        shader.setFloat(
            "uTime",
            time
        );


        // Enable transparent rendering.

        glEnable(GL_BLEND);

        glDepthMask(GL_FALSE);


        // Standard blending for flames.

        drawBatch(flames, false);


        // Additive blending for glowing embers.

        drawBatch(embers, true);


        // Restore OpenGL rendering state.

        glDepthMask(GL_TRUE);

        glDisable(GL_BLEND);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );

        glBindVertexArray(0);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            0
        );
    }
};