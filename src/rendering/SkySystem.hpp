#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <string>
#include <stdexcept>


class SkySystem
{
private:

    GLuint vao = 0;
    GLuint program = 0;


    // ==========================================
    // SHADER COMPILATION
    // ==========================================

    static GLuint compileShader(
        GLenum type,
        const char* source)
    {
        GLuint shader = glCreateShader(type);

        glShaderSource(shader, 1, &source, nullptr);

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
                std::string("Sky shader error: ") + log
            );
        }

        return shader;
    }


    // ==========================================
    // PROCEDURAL SKY SHADERS
    // ==========================================

    void initialize()
    {
        const char* vertexSource = R"GLSL(

            #version 330 core

            out vec2 ScreenPosition;

            void main()
            {
                // One triangle covers the screen.

                vec2 p = vec2(
                    float((gl_VertexID << 1) & 2),
                    float(gl_VertexID & 2)
                );

                ScreenPosition = p * 2.0 - 1.0;

                gl_Position = vec4(
                    ScreenPosition,
                    0.0,
                    1.0
                );
            }

        )GLSL";


        const char* fragmentSource = R"GLSL(

            #version 330 core

            in vec2 ScreenPosition;

            out vec4 FragColor;


            uniform mat4 uInverseProjection;
            uniform mat3 uCameraRotation;

            uniform vec3 uCameraPosition;
            uniform vec3 uLightDirection;
            uniform vec3 uHorizonColor;
            uniform vec3 uWind;

            uniform float uTime;

            uniform int uPreset;


            // ==================================
            // PROCEDURAL RANDOM VALUES
            // ==================================

            float hash(vec2 p)
            {
                vec3 p3 = fract(
                    vec3(p.xyx) * 0.1031
                );

                p3 += dot(
                    p3,
                    p3.yzx + 33.33
                );

                return fract(
                    (p3.x + p3.y) * p3.z
                );
            }


            // ==================================
            // SMOOTH VALUE NOISE
            // ==================================

            float noise(vec2 p)
            {
                vec2 i = floor(p);
                vec2 f = fract(p);

                vec2 u =
                    f * f * (3.0 - 2.0 * f);

                return mix(
                    mix(
                        hash(i),
                        hash(i + vec2(1.0, 0.0)),
                        u.x
                    ),

                    mix(
                        hash(i + vec2(0.0, 1.0)),
                        hash(i + vec2(1.0, 1.0)),
                        u.x
                    ),

                    u.y
                );
            }


            // ==================================
            // FRACTAL NOISE FOR CLOUDS
            // ==================================

            float fbm(vec2 p)
            {
                float value = 0.0;

                float amplitude = 0.55;

                mat2 rotation = mat2(
                    0.80, -0.60,
                    0.60,  0.80
                );

                // Three octaves to limit GPU cost.

                for (int i = 0; i < 3; ++i)
                {
                    value +=
                        noise(p) * amplitude;

                    p = rotation * p * 2.03 + 17.0;

                    amplitude *= 0.5;
                }

                return value;
            }


            // ==================================
            // PROCEDURAL STARS
            // ==================================

            float stars(vec3 direction)
            {
                const float PI = 3.14159265;

                float longitude =
                    atan(direction.z, direction.x);

                float latitude =
                    asin(
                        clamp(direction.y, -1.0, 1.0)
                    );

                vec2 uv = vec2(
                    longitude / (2.0 * PI) + 0.5,

                    latitude / PI + 0.5
                );

                vec2 grid =
                    uv * vec2(720.0, 360.0);

                vec2 cell = floor(grid);

                float randomValue = hash(cell);

                vec2 center = vec2(
                    0.25 + hash(cell + 7.3) * 0.5,

                    0.25 + hash(cell + 19.1) * 0.5
                );

                float distanceToStar =
                    length(fract(grid) - center);

                float visible =
                    step(0.986, randomValue);

                float radius =
                    0.045 +
                    hash(cell + 23.0) * 0.065;

                float star =
                    1.0 - smoothstep(
                        radius * 0.25,
                        radius,
                        distanceToStar
                    );

                float twinkle =
                    0.85 +
                    0.15 *
                    sin(
                        uTime * 1.4 +
                        randomValue * 120.0
                    );

                return star *
                    visible *
                    twinkle *
                    smoothstep(
                        0.02, 0.22, direction.y
                    );
            }


            // ==================================
            // MAIN SKY RENDERING
            // ==================================

            void main()
            {
                // Reconstruct the camera ray.

                vec4 viewRay =
                    uInverseProjection *
                    vec4(
                        ScreenPosition,
                        1.0,
                        1.0
                    );

                vec3 direction = normalize(
                    uCameraRotation *
                    viewRay.xyz
                );


                float elevation =
                    max(direction.y, 0.0);


                bool night = (uPreset == 3);


                // ==================================
                // SKY COLORS
                // ==================================

                vec3 zenith;

                vec3 lightColor;

                vec3 cloudBright;
                vec3 cloudDark;

                if (uPreset == 0)
                {
                    // MORNING

                    zenith =
                        vec3(0.19, 0.43, 0.70);

                    lightColor =
                        vec3(1.0, 0.82, 0.52);

                    cloudBright =
                        vec3(1.0, 0.90, 0.75);

                    cloudDark =
                        vec3(0.53, 0.58, 0.69);
                }
                else if (uPreset == 2)
                {
                    // EVENING

                    zenith =
                        vec3(0.16, 0.23, 0.48);

                    lightColor =
                        vec3(1.0, 0.46, 0.13);

                    cloudBright =
                        vec3(1.0, 0.61, 0.35);

                    cloudDark =
                        vec3(0.30, 0.23, 0.38);
                }
                else if (night)
                {
                    // NIGHT

                    zenith =
                        vec3(0.008, 0.016, 0.050);

                    lightColor =
                        vec3(0.75, 0.85, 1.0);

                    cloudBright =
                        vec3(0.17, 0.21, 0.30);

                    cloudDark =
                        vec3(0.035, 0.045, 0.075);
                }
                else
                {
                    // MIDDAY

                    zenith =
                        vec3(0.08, 0.34, 0.70);

                    lightColor =
                        vec3(1.0, 0.96, 0.82);

                    cloudBright =
                        vec3(0.98, 0.99, 1.0);

                    cloudDark =
                        vec3(0.56, 0.65, 0.75);
                }


                // ==================================
                // ATMOSPHERIC GRADIENT
                // ==================================

                float gradient =
                    pow(elevation, 0.55);

                vec3 color = mix(
                    uHorizonColor,
                    zenith,
                    gradient
                );


                // ==================================
                // SUN AND MOON
                // ==================================

                vec3 lightDirection =
                    normalize(uLightDirection);

                float alignment =
                    clamp(
                        dot(
                            direction,
                            lightDirection
                        ),
                        0.0,
                        1.0
                    );

                float halo = pow(
                    alignment,
                    night ? 32.0 : 14.0
                );

                float innerGlow =
                    pow(alignment, 180.0);

                color +=
                    lightColor *
                    halo *
                    (night ? 0.035 : 0.19);

                color +=
                    lightColor *
                    innerGlow *
                    (night ? 0.08 : 0.22);


                // Apparent angular radius
                // of the sun or moon.

                float angularRadius =
                    night ? 0.025 : 0.032;

                float disk = smoothstep(
                    cos(angularRadius * 1.18),

                    cos(angularRadius * 0.85),

                    alignment
                );

                vec3 diskColor = night

                    ? vec3(0.86, 0.90, 0.98)

                    : vec3(1.0, 0.96, 0.78);

                color = mix(
                    color,
                    diskColor,
                    disk
                );


                // ==================================
                // NIGHT STARS
                // ==================================

                if (night)
                {
                    float starMask =
                        1.0 -
                        pow(alignment, 16.0);

                    color +=
                        vec3(0.85, 0.90, 1.0) *
                        stars(direction) *
                        starMask;
                }


                // ==================================
                // MOVING CLOUD LAYER
                // ==================================

                if (direction.y > 0.035)
                {
                    // Intersect the viewing ray
                    // with a horizontal cloud layer.

                    const float CLOUD_HEIGHT = 180.0;

                    float distanceToCloud =
                        max(
                            CLOUD_HEIGHT -
                            uCameraPosition.y,
                            1.0
                        ) / direction.y;

                    vec2 worldPoint =
                        uCameraPosition.xz +

                        direction.xz *
                        distanceToCloud;


                    // Move clouds with the wind.

                    vec2 movement =
                        uWind.xz * uTime * 0.8 +

                        vec2(0.65, 0.25) * uTime;

                    vec2 cloudUV =
                        (worldPoint - movement) *
                        0.012;


                    // Generate soft, irregular clouds.

                    float density =
                        fbm(cloudUV);

                    float coverage =
                        smoothstep(
                            0.48,
                            0.68,
                            density
                        );

                    float detail =
                        smoothstep(
                            0.47,
                            0.78,
                            density
                        );


                    // Fade clouds near the horizon.

                    float horizonFade =
                        smoothstep(
                            0.035,
                            0.18,
                            direction.y
                        );

                    float cloudAlpha =
                        coverage *
                        horizonFade *
                        (night ? 0.65 : 0.92);


                    // Approximate cloud illumination.

                    vec3 cloudColor = mix(
                        cloudDark,
                        cloudBright,
                        detail
                    );

                    if (!night)
                    {
                        cloudColor +=
                            lightColor *
                            pow(alignment, 6.0) *
                            0.10;
                    }

                    // Clouds obscure the sun,
                    // moon and stars behind them.

                    color = mix(
                        color,
                        cloudColor,
                        cloudAlpha
                    );
                }


                // ==================================
                // BELOW THE HORIZON
                // ==================================

                if (direction.y < 0.0)
                {
                    color = mix(
                        uHorizonColor,
                        uHorizonColor * 0.72,
                        smoothstep(
                            0.0,
                            0.6,
                            -direction.y
                        )
                    );
                }


                FragColor = vec4(
                    clamp(color, 0.0, 1.0),
                    1.0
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
                std::string("Sky linking failed: ") +
                log
            );
        }

        // OpenGL core profile requires a VAO,
        // even without a vertex buffer.

        glGenVertexArrays(1, &vao);
    }


public:

    // ==========================================
    // CONSTRUCTOR
    // ==========================================

    SkySystem()
    {
        initialize();
    }


    ~SkySystem()
    {
        glDeleteVertexArrays(1, &vao);

        glDeleteProgram(program);
    }


    SkySystem(const SkySystem&) = delete;

    SkySystem& operator=(const SkySystem&) = delete;


    // ==========================================
    // DRAW THE SKY
    // ==========================================

    void draw(
        const glm::mat4& view,

        const glm::mat4& projection,

        const glm::vec3& cameraPosition,

        const glm::vec3& lightDirection,

        const glm::vec3& horizonColor,

        const glm::vec3& wind,

        float time,

        int preset) const
    {
        // Save existing OpenGL state.

        GLint previousProgram = 0;
        GLint previousVAO = 0;

        GLboolean depthWrite = GL_TRUE;

        glGetIntegerv(
            GL_CURRENT_PROGRAM,
            &previousProgram
        );

        glGetIntegerv(
            GL_VERTEX_ARRAY_BINDING,
            &previousVAO
        );

        glGetBooleanv(
            GL_DEPTH_WRITEMASK,
            &depthWrite
        );

        GLboolean depthEnabled =
            glIsEnabled(GL_DEPTH_TEST);

        GLboolean blendEnabled =
            glIsEnabled(GL_BLEND);

        GLboolean cullEnabled =
            glIsEnabled(GL_CULL_FACE);


        // Sky is drawn before opaque geometry.

        glDisable(GL_DEPTH_TEST);

        glDepthMask(GL_FALSE);

        glDisable(GL_BLEND);

        glDisable(GL_CULL_FACE);


        glUseProgram(program);


        glm::mat4 inverseProjection =
            glm::inverse(projection);

        // Remove camera translation.

        glm::mat3 cameraRotation =
            glm::transpose(glm::mat3(view));


        glUniformMatrix4fv(
            glGetUniformLocation(
                program,
                "uInverseProjection"
            ),

            1,
            GL_FALSE,

            glm::value_ptr(inverseProjection)
        );

        glUniformMatrix3fv(
            glGetUniformLocation(
                program,
                "uCameraRotation"
            ),

            1,
            GL_FALSE,

            glm::value_ptr(cameraRotation)
        );


        glUniform3fv(
            glGetUniformLocation(
                program,
                "uCameraPosition"
            ),

            1,

            glm::value_ptr(cameraPosition)
        );

        glUniform3fv(
            glGetUniformLocation(
                program,
                "uLightDirection"
            ),

            1,

            glm::value_ptr(lightDirection)
        );

        glUniform3fv(
            glGetUniformLocation(
                program,
                "uHorizonColor"
            ),

            1,

            glm::value_ptr(horizonColor)
        );

        glUniform3fv(
            glGetUniformLocation(
                program,
                "uWind"
            ),

            1,

            glm::value_ptr(wind)
        );

        glUniform1f(
            glGetUniformLocation(
                program,
                "uTime"
            ),

            time
        );

        glUniform1i(
            glGetUniformLocation(
                program,
                "uPreset"
            ),

            preset
        );


        // Render a full-screen triangle.

        glBindVertexArray(vao);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            3
        );


        // Restore previous OpenGL state.

        glBindVertexArray(
            static_cast<GLuint>(
                previousVAO
            )
        );

        glUseProgram(
            static_cast<GLuint>(
                previousProgram
            )
        );

        glDepthMask(depthWrite);

        if (depthEnabled)
            glEnable(GL_DEPTH_TEST);

        if (blendEnabled)
            glEnable(GL_BLEND);

        if (cullEnabled)
            glEnable(GL_CULL_FACE);
    }
};