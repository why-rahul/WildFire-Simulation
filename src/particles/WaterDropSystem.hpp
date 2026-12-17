#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>


class WaterDropSystem
{
public:

    // Information returned when water hits
    // terrain or vegetation.

    struct Impact
    {
        glm::vec3 position{0.0f};

        // -1 indicates terrain rather than a tree.
        int treeIndex = -1;
    };


private:

    static constexpr std::size_t MAX_DROPS = 1600;
    static constexpr std::size_t MAX_EFFECTS = 1800;

    static constexpr float GRAVITY = 9.81f;

    static constexpr float LITRES_PER_DROP = 1.5f;


    // ==========================================
    // PARTICLE TYPES
    // ==========================================

    enum ParticleType
    {
        Water = 0,
        Splash = 1,
        Steam = 2
    };


    struct Particle
    {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};

        float age = 0.0f;
        float life = 1.0f;

        float radius = 0.1f;

        float litres = 0.0f;

        float seed = 0.0f;

        ParticleType type = Water;
    };


    struct GPUInstance
    {
        glm::vec3 position;
        glm::vec3 velocity;

        // Radius, opacity, random seed, type.
        glm::vec4 parameters;
    };


    std::vector<Particle> drops;
    std::vector<Particle> effects;

    std::vector<GPUInstance> instances;

    std::mt19937 rng{2026};

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint program = 0;

    float releasedLitres = 0.0f;
    float impactedLitres = 0.0f;
    float escapedLitres = 0.0f;


    // ==========================================
    // RANDOM NUMBER GENERATION
    // ==========================================

    float random(float minimum, float maximum)
    {
        std::uniform_real_distribution<float>
            distribution(minimum, maximum);

        return distribution(rng);
    }


    // ==========================================
    // GLSL COMPILATION
    // ==========================================

    static GLuint compileShader(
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
            shader,
            GL_COMPILE_STATUS,
            &success
        );

        if (!success)
        {
            char log[4096]{};

            glGetShaderInfoLog(
                shader,
                sizeof(log),
                nullptr,
                log
            );

            glDeleteShader(shader);

            throw std::runtime_error(
                std::string(
                    "Water particle shader error: "
                ) + log
            );
        }

        return shader;
    }


    // ==========================================
    // CREATE WATER AND STEAM SHADERS
    // ==========================================

    void initializeShader()
    {
        const char* vertexSource = R"GLSL(

            #version 330 core

            layout(location = 0)
            in vec3 aPosition;

            layout(location = 1)
            in vec3 aVelocity;

            layout(location = 2)
            in vec4 aParameters;


            uniform mat4 uView;
            uniform mat4 uProjection;

            uniform vec3 uCameraRight;
            uniform vec3 uCameraUp;


            out vec2 TexCoord;
            out float Opacity;

            flat out float Seed;
            flat out float Kind;


            const vec2 corners[6] = vec2[6](
                vec2(-1.0, -1.0),
                vec2( 1.0, -1.0),
                vec2( 1.0,  1.0),

                vec2(-1.0, -1.0),
                vec2( 1.0,  1.0),
                vec2(-1.0,  1.0)
            );


            void main()
            {
                vec2 corner =
                    corners[gl_VertexID];

                float radius =
                    aParameters.x;

                Opacity = aParameters.y;

                Seed = aParameters.z;

                Kind = aParameters.w;


                vec2 offset = corner * radius;


                // Stretch falling water along
                // its direction of movement.

                if (Kind < 1.5)
                {
                    vec2 direction = vec2(
                        dot(
                            aVelocity,
                            uCameraRight
                        ),

                        dot(
                            aVelocity,
                            uCameraUp
                        )
                    );

                    float speed =
                        length(direction);

                    if (speed > 0.001)
                    {
                        direction /= speed;

                        vec2 side = vec2(
                            direction.y,
                            -direction.x
                        );

                        float stretch =
                            1.4 +
                            min(
                                speed * 0.12,
                                2.5
                            );

                        offset =
                            side *
                            corner.x *
                            radius +

                            direction *
                            corner.y *
                            radius *
                            stretch;
                    }
                }


                // Camera-facing billboard.

                vec3 worldPosition =
                    aPosition +

                    uCameraRight * offset.x +

                    uCameraUp * offset.y;


                gl_Position =
                    uProjection *
                    uView *
                    vec4(worldPosition, 1.0);


                TexCoord =
                    corner * 0.5 + 0.5;
            }

        )GLSL";


        const char* fragmentSource = R"GLSL(

            #version 330 core

            in vec2 TexCoord;

            in float Opacity;

            flat in float Seed;
            flat in float Kind;

            out vec4 FragColor;


            uniform float uTime;


            // Procedural noise for steam.

            float hash(vec2 p)
            {
                return fract(
                    sin(
                        dot(
                            p,
                            vec2(127.1, 311.7)
                        )
                    ) * 43758.5453
                );
            }


            float noise(vec2 p)
            {
                vec2 i = floor(p);
                vec2 f = fract(p);

                vec2 u =
                    f * f * (3.0 - 2.0 * f);

                return mix(
                    mix(
                        hash(i),

                        hash(
                            i + vec2(1.0, 0.0)
                        ),

                        u.x
                    ),

                    mix(
                        hash(
                            i + vec2(0.0, 1.0)
                        ),

                        hash(
                            i + vec2(1.0, 1.0)
                        ),

                        u.x
                    ),

                    u.y
                );
            }


            void main()
            {
                vec2 uv =
                    TexCoord * 2.0 - 1.0;

                float distanceFromCenter =
                    length(uv);

                if (distanceFromCenter > 1.0)
                    discard;


                // ==============================
                // WATER AND SPLASH PARTICLES
                // ==============================

                if (Kind < 1.5)
                {
                    float edge =
                        1.0 - smoothstep(
                            0.35,
                            1.0,
                            distanceFromCenter
                        );

                    float highlight =
                        pow(
                            max(
                                0.0,
                                1.0 -
                                length(
                                    uv -
                                    vec2(-0.2, 0.1)
                                )
                            ),

                            3.0
                        );

                    vec3 color = mix(
                        vec3(0.24, 0.60, 0.87),

                        vec3(0.88, 0.97, 1.0),

                        highlight
                    );

                    FragColor = vec4(
                        color,

                        edge * Opacity
                    );

                    return;
                }


                // ==============================
                // WHITE STEAM PARTICLES
                // ==============================

                vec2 samplePosition =
                    TexCoord * 5.0 +

                    vec2(
                        Seed,
                        -uTime * 0.35
                    );

                float n =
                    noise(samplePosition) * 0.65 +

                    noise(
                        samplePosition * 2.0
                    ) * 0.35;

                float softEdge =
                    1.0 - smoothstep(
                        0.15,

                        1.0,

                        distanceFromCenter
                    );

                float density =
                    softEdge *
                    smoothstep(
                        0.10,
                        0.85,
                        n
                    );

                vec3 color = mix(
                    vec3(0.72, 0.78, 0.82),

                    vec3(0.98, 0.99, 1.0),

                    n
                );

                FragColor = vec4(
                    color,

                    density * Opacity
                );
            }

        )GLSL";


        GLuint vs = compileShader(
            GL_VERTEX_SHADER,
            vertexSource
        );

        GLuint fs = 0;

        try
        {
            fs = compileShader(
                GL_FRAGMENT_SHADER,
                fragmentSource
            );
        }
        catch (...)
        {
            glDeleteShader(vs);

            throw;
        }


        program = glCreateProgram();

        glAttachShader(program, vs);
        glAttachShader(program, fs);

        glLinkProgram(program);

        glDeleteShader(vs);
        glDeleteShader(fs);


        GLint success = 0;

        glGetProgramiv(
            program,
            GL_LINK_STATUS,
            &success
        );

        if (!success)
        {
            char log[4096]{};

            glGetProgramInfoLog(
                program,
                sizeof(log),
                nullptr,
                log
            );

            glDeleteProgram(program);

            program = 0;

            throw std::runtime_error(
                std::string(
                    "Water shader linking failed: "
                ) + log
            );
        }
    }


    // ==========================================
    // GPU INSTANCE BUFFER
    // ==========================================

    void initializeBuffers()
    {
        glGenVertexArrays(1, &vao);

        glGenBuffers(1, &vbo);

        glBindVertexArray(vao);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            vbo
        );


        // Position.

        glVertexAttribPointer(
            0,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(GPUInstance),

            reinterpret_cast<void*>(
                offsetof(
                    GPUInstance,
                    position
                )
            )
        );

        glEnableVertexAttribArray(0);

        glVertexAttribDivisor(0, 1);


        // Velocity.

        glVertexAttribPointer(
            1,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(GPUInstance),

            reinterpret_cast<void*>(
                offsetof(
                    GPUInstance,
                    velocity
                )
            )
        );

        glEnableVertexAttribArray(1);

        glVertexAttribDivisor(1, 1);


        // Particle parameters.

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
    // GENERATE SPLASH PARTICLES
    // ==========================================

    void createSplash(
        glm::vec3 position)
    {
        if (effects.size() >= MAX_EFFECTS)
            return;

        int count = 2;

        for (int i = 0; i < count; ++i)
        {
            if (effects.size() >= MAX_EFFECTS)
                break;

            Particle p;

            p.position =
                position +
                glm::vec3(0.0f, 0.04f, 0.0f);

            p.velocity = glm::vec3(
                random(-2.5f, 2.5f),

                random(1.2f, 3.5f),

                random(-2.5f, 2.5f)
            );

            p.age = 0.0f;

            p.life =
                random(0.3f, 0.7f);

            p.radius =
                random(0.035f, 0.075f);

            p.seed =
                random(0.0f, 100.0f);

            p.type = Splash;

            effects.push_back(p);
        }
    }


    // ==========================================
    // GENERATE STEAM PARTICLES
    // ==========================================

    void createSteam(
        glm::vec3 position)
    {
        if (effects.size() >= MAX_EFFECTS)
            return;

        Particle p;

        p.position =
            position +

            glm::vec3(
                random(-0.20f, 0.20f),

                random(0.05f, 0.25f),

                random(-0.20f, 0.20f)
            );

        p.velocity = glm::vec3(
            random(-0.4f, 0.4f),

            random(1.0f, 2.4f),

            random(-0.4f, 0.4f)
        );

        p.age = 0.0f;

        p.life =
            random(1.8f, 3.8f);

        p.radius =
            random(0.25f, 0.55f);

        p.seed =
            random(0.0f, 100.0f);

        p.type = Steam;

        effects.push_back(p);
    }


    // ==========================================
    // UPDATE SPLASH AND STEAM
    // ==========================================

    void updateEffects(
        float dt,
        glm::vec3 wind)
    {
        for (auto& p : effects)
        {
            p.age += dt;

            if (p.type == Splash)
            {
                // Ballistic splash trajectory.

                p.velocity.y -=
                    GRAVITY * dt;

                p.velocity.x +=
                    wind.x * dt * 0.15f;

                p.velocity.z +=
                    wind.z * dt * 0.15f;
            }
            else if (p.type == Steam)
            {
                // Rising warm vapour.

                p.velocity.y +=
                    0.12f * dt;

                float response =
                    1.0f -
                    std::exp(-0.8f * dt);

                p.velocity.x = glm::mix(
                    p.velocity.x,
                    wind.x * 0.7f,
                    response
                );

                p.velocity.z = glm::mix(
                    p.velocity.z,
                    wind.z * 0.7f,
                    response
                );

                // Steam expands as it rises.

                p.radius +=
                    0.45f * dt;
            }

            p.position +=
                p.velocity * dt;
        }


        effects.erase(
            std::remove_if(
                effects.begin(),
                effects.end(),

                [](const Particle& p)
                {
                    return p.age >= p.life;
                }
            ),

            effects.end()
        );
    }


    // ==========================================
    // PREPARE INSTANCE DATA
    // ==========================================

    void addInstance(
        const Particle& p)
    {
        float progress = std::clamp(
            p.age / p.life,

            0.0f,
            1.0f
        );

        float opacity = 0.80f;

        if (p.type == Steam)
        {
            opacity =
                0.48f *
                (1.0f - progress);

            // Fade in newly emitted steam.

            opacity *= std::min(
                1.0f,
                p.age * 8.0f
            );
        }
        else if (p.type == Splash)
        {
            opacity =
                0.85f *
                (1.0f - progress);
        }

        GPUInstance instance;

        instance.position =
            p.position;

        instance.velocity =
            p.velocity;

        instance.parameters =
            glm::vec4(
                p.radius,

                opacity,

                p.seed,

                static_cast<float>(p.type)
            );

        instances.push_back(instance);
    }


public:

    // ==========================================
    // CONSTRUCTOR AND DESTRUCTOR
    // ==========================================

    WaterDropSystem()
    {
        drops.reserve(MAX_DROPS);

        effects.reserve(MAX_EFFECTS);

        instances.reserve(
            MAX_DROPS + MAX_EFFECTS
        );

        initializeShader();

        initializeBuffers();
    }


    ~WaterDropSystem()
    {
        glDeleteBuffers(1, &vbo);

        glDeleteVertexArrays(1, &vao);

        glDeleteProgram(program);
    }


    WaterDropSystem(
        const WaterDropSystem&) = delete;

    WaterDropSystem& operator=(
        const WaterDropSystem&) = delete;


    // ==========================================
    // RELEASE WATER FROM THE BUCKET
    // ==========================================

    float emit(
        float litres,

        glm::vec3 origin,

        glm::vec3 helicopterVelocity)
    {
        if (
            litres <= 0.0f ||

            drops.size() >= MAX_DROPS
        )
        {
            return 0.0f;
        }

        std::size_t available =
            MAX_DROPS - drops.size();

        float acceptedLitres =
            std::min(
                litres,

                float(available) *
                    LITRES_PER_DROP
            );

        int count = static_cast<int>(
            std::ceil(
                acceptedLitres /
                LITRES_PER_DROP
            )
        );

        if (count <= 0)
            return 0.0f;

        count = std::min(
            count,
            static_cast<int>(available)
        );

        float volumePerParticle =
            acceptedLitres / float(count);


        for (int i = 0; i < count; ++i)
        {
            Particle p;

            // Scatter water around the
            // bucket's bottom opening.

            p.position =
                origin +

                glm::vec3(
                    random(-0.24f, 0.24f),

                    random(-0.08f, 0.0f),

                    random(-0.24f, 0.24f)
                );

            p.velocity =
                helicopterVelocity * 0.8f +

                glm::vec3(
                    random(-1.5f, 1.5f),

                    random(-4.5f, -2.5f),

                    random(-1.5f, 1.5f)
                );

            p.radius =
                random(0.055f, 0.13f);

            p.age = 0.0f;

            p.life = 12.0f;

            p.litres =
                volumePerParticle;

            p.seed =
                random(0.0f, 100.0f);

            p.type = Water;

            drops.push_back(p);
        }

        releasedLitres +=
            acceptedLitres;

        return acceptedLitres;
    }


    // ==========================================
    // UPDATE WATER PARTICLE PHYSICS
    // ==========================================
    //
    // traceImpact:
    // Detects terrain and tree collisions.
    //
    // onImpact:
    // Applies water to the simulation and
    // returns true when the surface was hot.
    //
    // Steam is generated only on hot surfaces.
    // ==========================================

    template<
        typename TraceFunction,
        typename ImpactFunction
    >

    void update(
        float dt,

        glm::vec3 wind,

        TraceFunction traceImpact,

        ImpactFunction onImpact)
    {
        float remaining = std::clamp(
            dt,

            0.0f,
            0.1f
        );


        // Small simulation steps help reduce
        // particles passing through terrain.

        while (remaining > 0.00001f)
        {
            float step = std::min(
                remaining,

                0.025f
            );

            remaining -= step;


            updateEffects(
                step,
                wind
            );


            std::size_t writeIndex = 0;

            for (std::size_t i = 0;
                 i < drops.size(); ++i)
            {
                Particle p = drops[i];

                glm::vec3 previousPosition =
                    p.position;


                p.age += step;


                // Gravity.

                p.velocity.y -=
                    GRAVITY * step;


                // Horizontal wind influence.

                float drag =
                    1.0f -
                    std::exp(
                        -0.4f * step
                    );

                p.velocity.x = glm::mix(
                    p.velocity.x,

                    wind.x,

                    drag
                );

                p.velocity.z = glm::mix(
                    p.velocity.z,

                    wind.z,

                    drag
                );


                p.position +=
                    p.velocity * step;


                // Check whether water reached
                // a tree or the ground.

                Impact impact;

                impact.position =
                    p.position;


                if (
                    traceImpact(
                        previousPosition,

                        p.position,

                        impact
                    )
                )
                {
                    impactedLitres +=
                        p.litres;


                    // Apply the actual water
                    // quantity to the simulation.

                    bool hotSurface =
                        onImpact(
                            impact,

                            p.litres
                        );


                    // Water impact always
                    // creates some splashes.

                    createSplash(
                        impact.position
                    );


                    // Steam appears only if
                    // the impacted surface is hot.

                    if (
                        hotSurface &&

                        random(0.0f, 1.0f)
                            < 0.65f
                    )
                    {
                        createSteam(
                            impact.position
                        );
                    }


                    // Remove the impacted drop.

                    continue;
                }


                // Remove particles that leave
                // the simulation without impact.

                if (p.age >= p.life)
                {
                    escapedLitres +=
                        p.litres;

                    continue;
                }


                drops[writeIndex++] = p;
            }


            drops.resize(writeIndex);
        }
    }


    // ==========================================
    // DRAW WATER, SPLASH AND STEAM
    // ==========================================

    void draw(
        const glm::mat4& view,

        const glm::mat4& projection,

        glm::vec3 cameraRight,

        glm::vec3 cameraUp,

        float time)
    {
        instances.clear();

        for (const auto& p : drops)
        {
            addInstance(p);
        }

        for (const auto& p : effects)
        {
            addInstance(p);
        }


        if (instances.empty())
            return;


        // Draw transparent particles from
        // farthest to nearest.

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
                            a.position,
                            1.0f
                        )
                    ).z;

                float depthB =
                    (
                        view *
                        glm::vec4(
                            b.position,
                            1.0f
                        )
                    ).z;

                return depthA < depthB;
            }
        );


        // Save OpenGL state.

        GLboolean depthMask;

        glGetBooleanv(
            GL_DEPTH_WRITEMASK,
            &depthMask
        );

        bool blendEnabled =
            glIsEnabled(GL_BLEND);

        bool cullEnabled =
            glIsEnabled(GL_CULL_FACE);

        bool depthEnabled =
            glIsEnabled(GL_DEPTH_TEST);


        GLint previousProgram;
        GLint previousVAO;
        GLint previousBuffer;

        GLint sourceRGB;
        GLint destinationRGB;

        GLint sourceAlpha;
        GLint destinationAlpha;

        GLint equationRGB;
        GLint equationAlpha;


        glGetIntegerv(
            GL_CURRENT_PROGRAM,
            &previousProgram
        );

        glGetIntegerv(
            GL_VERTEX_ARRAY_BINDING,
            &previousVAO
        );

        glGetIntegerv(
            GL_ARRAY_BUFFER_BINDING,
            &previousBuffer
        );

        glGetIntegerv(
            GL_BLEND_SRC_RGB,
            &sourceRGB
        );

        glGetIntegerv(
            GL_BLEND_DST_RGB,
            &destinationRGB
        );

        glGetIntegerv(
            GL_BLEND_SRC_ALPHA,
            &sourceAlpha
        );

        glGetIntegerv(
            GL_BLEND_DST_ALPHA,
            &destinationAlpha
        );

        glGetIntegerv(
            GL_BLEND_EQUATION_RGB,
            &equationRGB
        );

        glGetIntegerv(
            GL_BLEND_EQUATION_ALPHA,
            &equationAlpha
        );


        // Transparent particle rendering.

        glEnable(GL_DEPTH_TEST);

        glDepthMask(GL_FALSE);

        glDisable(GL_CULL_FACE);

        glEnable(GL_BLEND);

        glBlendEquation(GL_FUNC_ADD);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );


        glUseProgram(program);


        glUniformMatrix4fv(
            glGetUniformLocation(
                program,
                "uView"
            ),

            1,
            GL_FALSE,

            glm::value_ptr(view)
        );


        glUniformMatrix4fv(
            glGetUniformLocation(
                program,
                "uProjection"
            ),

            1,
            GL_FALSE,

            glm::value_ptr(projection)
        );


        glUniform3fv(
            glGetUniformLocation(
                program,
                "uCameraRight"
            ),

            1,

            glm::value_ptr(cameraRight)
        );


        glUniform3fv(
            glGetUniformLocation(
                program,
                "uCameraUp"
            ),

            1,

            glm::value_ptr(cameraUp)
        );


        glUniform1f(
            glGetUniformLocation(
                program,
                "uTime"
            ),

            time
        );


        // Upload particle instances.

        glBindVertexArray(vao);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            vbo
        );

        glBufferData(
            GL_ARRAY_BUFFER,

            instances.size() *
                sizeof(GPUInstance),

            instances.data(),

            GL_STREAM_DRAW
        );


        // Render all water and steam particles
        // using one instanced draw call.

        glDrawArraysInstanced(
            GL_TRIANGLES,

            0,

            6,

            static_cast<GLsizei>(
                instances.size()
            )
        );


        // Restore previous OpenGL state.

        glBindVertexArray(
            static_cast<GLuint>(
                previousVAO
            )
        );

        glBindBuffer(
            GL_ARRAY_BUFFER,

            static_cast<GLuint>(
                previousBuffer
            )
        );

        glUseProgram(
            static_cast<GLuint>(
                previousProgram
            )
        );

        glDepthMask(depthMask);

        glBlendFuncSeparate(
            sourceRGB,

            destinationRGB,

            sourceAlpha,

            destinationAlpha
        );

        glBlendEquationSeparate(
            equationRGB,

            equationAlpha
        );

        if (!blendEnabled)
            glDisable(GL_BLEND);

        if (cullEnabled)
            glEnable(GL_CULL_FACE);

        if (!depthEnabled)
            glDisable(GL_DEPTH_TEST);
    }


    // ==========================================
    // PUBLIC STATISTICS
    // ==========================================

    std::size_t activeWaterParticles() const
    {
        return drops.size();
    }


    std::size_t activeSteamParticles() const
    {
        std::size_t count = 0;

        for (const auto& p : effects)
        {
            if (p.type == Steam)
                ++count;
        }

        return count;
    }


    float totalReleased() const
    {
        return releasedLitres;
    }


    float totalImpacted() const
    {
        return impactedLitres;
    }


    float totalEscaped() const
    {
        return escapedLitres;
    }


    float airborneLitres() const
    {
        float amount = 0.0f;

        for (const auto& p : drops)
        {
            amount += p.litres;
        }

        return amount;
    }


    // ==========================================
    // RESET ALL PARTICLES
    // ==========================================

    void clear()
    {
        drops.clear();

        effects.clear();

        instances.clear();

        releasedLitres = 0.0f;

        impactedLitres = 0.0f;

        escapedLitres = 0.0f;
    }
};