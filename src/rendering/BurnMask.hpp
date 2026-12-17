#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <vector>
#include <algorithm>
#include <cmath>

#include "simulation/WildfireSimulation.hpp"


class BurnMask
{
private:

    static constexpr int SIZE = 256;

    static constexpr float WORLD_SIZE = 160.0f;

    GLuint texture = 0;

    std::vector<unsigned char> pixels;


public:

    BurnMask()
        : pixels(SIZE * SIZE, 0)
    {
        glGenTextures(1, &texture);

        glActiveTexture(GL_TEXTURE2);

        glBindTexture(GL_TEXTURE_2D, texture);

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_R8,
            SIZE,
            SIZE,
            0,
            GL_RED,
            GL_UNSIGNED_BYTE,
            pixels.data()
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_EDGE
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_EDGE
        );

        glActiveTexture(GL_TEXTURE0);
    }


    ~BurnMask()
    {
        glDeleteTextures(1, &texture);
    }

    BurnMask(const BurnMask&) = delete;

    BurnMask& operator=(const BurnMask&) = delete;


    // ==========================================
    // GENERATE PERSISTENT BURNT GROUND
    // ==========================================

    void update(
        const WildfireSimulation& simulation)
    {
        std::fill(
            pixels.begin(),
            pixels.end(),
            0
        );

        constexpr float unitsPerPixel =
            WORLD_SIZE / SIZE;

        for (const auto& tree :
             simulation.getTrees())
        {
            // Preserve the scar even if
            // the tree is no longer burning.

            float severity = tree.burnScar;

            if (tree.state == TreeState::Burnt)
                severity = 1.0f;

            if (tree.state == TreeState::Burning)
            {
                severity = std::max(
                    severity,

                    0.45f +
                    (1.0f - tree.fuel) * 0.55f
                );
            }

            if (severity <= 0.001f)
                continue;

            severity = std::clamp(
                severity, 0.0f, 1.0f
            );

            float radius =
                2.4f + severity * 0.8f;

            float cx =
                (tree.position.x +
                 WORLD_SIZE * 0.5f) /
                unitsPerPixel;

            float cz =
                (tree.position.z +
                 WORLD_SIZE * 0.5f) /
                unitsPerPixel;

            int range =
                static_cast<int>(
                    radius * 1.25f /
                    unitsPerPixel
                ) + 2;

            for (
                int z = std::max(
                    0, int(cz) - range
                );

                z <= std::min(
                    SIZE - 1,
                    int(cz) + range
                );

                ++z
            )
            {
                for (
                    int x = std::max(
                        0, int(cx) - range
                    );

                    x <= std::min(
                        SIZE - 1,
                        int(cx) + range
                    );

                    ++x
                )
                {
                    float dx =
                        (x + 0.5f - cx) *
                        unitsPerPixel;

                    float dz =
                        (z + 0.5f - cz) *
                        unitsPerPixel;

                    float irregularity =
                        1.0f +
                        0.12f *
                        std::sin(
                            x * 1.7f +
                            z * 2.3f
                        );

                    float distance =
                        std::sqrt(
                            dx * dx + dz * dz
                        );

                    float amount =
                        std::clamp(
                            1.0f -
                            distance /
                            (radius * irregularity),

                            0.0f, 1.0f
                        );

                    amount = std::min(
                        1.0f, amount * 2.0f
                    );

                    unsigned char value =
                        static_cast<unsigned char>(
                            amount *
                            severity *
                            255.0f
                        );

                    int index = z * SIZE + x;

                    pixels[index] =
                        std::max(
                            pixels[index],
                            value
                        );
                }
            }
        }

        glActiveTexture(GL_TEXTURE2);

        glBindTexture(GL_TEXTURE_2D, texture);

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        glTexSubImage2D(
            GL_TEXTURE_2D,
            0,
            0,
            0,
            SIZE,
            SIZE,
            GL_RED,
            GL_UNSIGNED_BYTE,
            pixels.data()
        );

        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

        glActiveTexture(GL_TEXTURE0);
    }


    void bind() const
    {
        glActiveTexture(GL_TEXTURE2);

        glBindTexture(GL_TEXTURE_2D, texture);

        glActiveTexture(GL_TEXTURE0);
    }
};