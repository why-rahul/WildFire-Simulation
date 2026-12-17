#pragma once

#include "Mesh.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Environment
{

constexpr float WORLD_SIZE = 160.0f;
constexpr float WATER_LEVEL = 0.20f;

constexpr float LAKE_X = 30.0f;
constexpr float LAKE_Z = 16.0f;

constexpr float LAKE_RADIUS_X = 18.0f;
constexpr float LAKE_RADIUS_Z = 13.0f;

constexpr float BASE_X = -34.0f;
constexpr float BASE_Z = 27.0f;
constexpr float BASE_HEIGHT = 1.5f;

constexpr float HELIPAD_X = -39.0f;
constexpr float HELIPAD_Z = 27.0f;

constexpr float PI = 3.14159265359f;


// ==================================================
// SMOOTH INTERPOLATION
// ==================================================

inline float smoothStep(float a, float b, float x)
{
    float t = std::clamp(
        (x - a) / (b - a),
        0.0f,
        1.0f
    );

    return t * t * (3.0f - 2.0f * t);
}


// ==================================================
// MOUNTAIN GENERATION
// ==================================================

inline float mountain(
    float x,
    float z,
    float centerX,
    float centerZ,
    float height,
    float width)
{
    float dx = x - centerX;
    float dz = z - centerZ;

    return height * std::exp(
        -(dx * dx + dz * dz) /
        (2.0f * width * width)
    );
}


// ==================================================
// LAKE BOUNDARY
// ==================================================

inline float lakeDistance(float x, float z)
{
    float dx = (x - LAKE_X) / LAKE_RADIUS_X;

    float dz = (z - LAKE_Z) / LAKE_RADIUS_Z;

    return std::sqrt(dx * dx + dz * dz);
}


// ==================================================
// TERRAIN HEIGHT FUNCTION
// ==================================================

inline float heightAt(float x, float z)
{
    // Small hills and ground variations.

    float height = 2.0f;

    height += std::sin(x * 0.075f) *
              std::cos(z * 0.08f) * 1.2f;

    height += std::sin(x * 0.16f + z * 0.11f)
              * 0.45f;

    // Mountains around the forest.

    height += mountain(
        x, z, -48.0f, -55.0f, 25.0f, 14.0f
    );

    height += mountain(
        x, z, -8.0f, -67.0f, 32.0f, 15.0f
    );

    height += mountain(
        x, z, 42.0f, -57.0f, 28.0f, 13.0f
    );

    height += mountain(
        x, z, -68.0f, -15.0f, 17.0f, 12.0f
    );

    height += mountain(
        x, z, 68.0f, -10.0f, 16.0f, 12.0f
    );


    // Create the lake basin.

    float r = lakeDistance(x, z);

    if (r < 1.35f)
    {
        float basinHeight =
            -1.8f + 2.0f * r * r;

        float blend =
            smoothStep(0.98f, 1.35f, r);

        height = glm::mix(
            basinHeight,
            height,
            blend
        );
    }


    // Flatten the emergency base area.

    float dx = x - BASE_X;
    float dz = z - BASE_Z;

    float baseDistance =
        std::sqrt(dx * dx + dz * dz);

    float baseBlend = smoothStep(
        12.0f,
        18.0f,
        baseDistance
    );

    height = glm::mix(
        BASE_HEIGHT,
        height,
        baseBlend
    );

    return height;
}


// ==================================================
// TERRAIN NORMAL CALCULATION
// ==================================================

inline glm::vec3 normalAt(float x, float z)
{
    constexpr float offset = 0.15f;

    float left = heightAt(x - offset, z);
    float right = heightAt(x + offset, z);

    float down = heightAt(x, z - offset);
    float up = heightAt(x, z + offset);

    return glm::normalize(
        glm::vec3(
            left - right,
            2.0f * offset,
            down - up
        )
    );
}


// ==================================================
// CREATE A TERRAIN VERTEX
// ==================================================

inline Vertex terrainVertex(float x, float z)
{
    return
    {
        glm::vec3(x, heightAt(x, z), z),
        normalAt(x, z)
    };
}


// ==================================================
// GENERATE THE COMPLETE TERRAIN MESH
// ==================================================

inline std::vector<Vertex> createTerrain()
{
    std::vector<Vertex> vertices;

    constexpr int RESOLUTION = 240;

    float step = WORLD_SIZE / RESOLUTION;

    float halfSize = WORLD_SIZE / 2.0f;

    vertices.reserve(
        RESOLUTION * RESOLUTION * 6
    );

    for (int row = 0; row < RESOLUTION; ++row)
    {
        for (int col = 0; col < RESOLUTION; ++col)
        {
            float x = -halfSize + col * step;
            float z = -halfSize + row * step;

            Vertex a = terrainVertex(x, z);

            Vertex b = terrainVertex(
                x, z + step
            );

            Vertex c = terrainVertex(
                x + step, z + step
            );

            Vertex d = terrainVertex(
                x + step, z
            );

            vertices.push_back(a);
            vertices.push_back(b);
            vertices.push_back(c);

            vertices.push_back(a);
            vertices.push_back(c);
            vertices.push_back(d);
        }
    }

    return vertices;
}


// ==================================================
// CREATE A FLAT CIRCULAR MESH
// ==================================================

inline std::vector<Vertex> createDisk(
    int segments = 128)
{
    std::vector<Vertex> vertices;

    glm::vec3 normal(0.0f, 1.0f, 0.0f);

    for (int i = 0; i < segments; ++i)
    {
        float a = 2.0f * PI * i / segments;

        float b = 2.0f * PI *
                  (i + 1) / segments;

        vertices.push_back({
            {0.0f, 0.0f, 0.0f}, normal
        });

        vertices.push_back({
            {std::cos(b), 0.0f, std::sin(b)},
            normal
        });

        vertices.push_back({
            {std::cos(a), 0.0f, std::sin(a)},
            normal
        });
    }

    return vertices;
}


// ==================================================
// WINDING ROAD POSITION
// ==================================================

inline float roadX(float z)
{
    float t = smoothStep(4.0f, 26.0f, z);

    return -30.0f * t;
}


inline bool isNearRoad(float x, float z)
{
    if (z < -28.0f || z > 27.0f)
        return false;

    return std::abs(x - roadX(z)) < 4.0f;
}


// ==================================================
// GENERATE ROAD MESH
// ==================================================

inline std::vector<Vertex> createRoad()
{
    std::vector<Vertex> vertices;

    constexpr int SEGMENTS = 160;
    constexpr int WIDTH_SEGMENTS = 8;

    constexpr float START_Z = -28.0f;
    constexpr float END_Z = 26.0f;

    constexpr float HALF_WIDTH = 2.0f;

    auto roadVertex = [](float x, float z)
    {
        return Vertex
        {
            glm::vec3(
                x,
                heightAt(x, z) + 0.12f,
                z
            ),

            normalAt(x, z)
        };
    };

    for (int i = 0; i < SEGMENTS; ++i)
    {
        float z0 = START_Z +
            (END_Z - START_Z) * i / SEGMENTS;

        float z1 = START_Z +
            (END_Z - START_Z) *
            (i + 1) / SEGMENTS;

        for (int j = 0; j < WIDTH_SEGMENTS; ++j)
        {
            float offset0 = -HALF_WIDTH +
                2.0f * HALF_WIDTH *
                j / WIDTH_SEGMENTS;

            float offset1 = -HALF_WIDTH +
                2.0f * HALF_WIDTH *
                (j + 1) / WIDTH_SEGMENTS;

            Vertex a = roadVertex(
                roadX(z0) + offset0, z0
            );

            Vertex b = roadVertex(
                roadX(z1) + offset0, z1
            );

            Vertex c = roadVertex(
                roadX(z1) + offset1, z1
            );

            Vertex d = roadVertex(
                roadX(z0) + offset1, z0
            );

            vertices.push_back(a);
            vertices.push_back(b);
            vertices.push_back(c);

            vertices.push_back(a);
            vertices.push_back(c);
            vertices.push_back(d);
        }
    }

    return vertices;
}


// ==================================================
// CREATE A CUBE MESH
// ==================================================

inline std::vector<Vertex> createCube()
{
    std::vector<Vertex> vertices;

    auto face = [&vertices](
        glm::vec3 a,
        glm::vec3 b,
        glm::vec3 c,
        glm::vec3 d)
    {
        glm::vec3 normal = glm::normalize(
            glm::cross(b - a, c - a)
        );

        vertices.push_back({a, normal});
        vertices.push_back({b, normal});
        vertices.push_back({c, normal});

        vertices.push_back({a, normal});
        vertices.push_back({c, normal});
        vertices.push_back({d, normal});
    };

    constexpr float s = 0.5f;

    // Front
    face(
        {-s,-s, s}, { s,-s, s},
        { s, s, s}, {-s, s, s}
    );

    // Back
    face(
        { s,-s,-s}, {-s,-s,-s},
        {-s, s,-s}, { s, s,-s}
    );

    // Left
    face(
        {-s,-s,-s}, {-s,-s, s},
        {-s, s, s}, {-s, s,-s}
    );

    // Right
    face(
        { s,-s, s}, { s,-s,-s},
        { s, s,-s}, { s, s, s}
    );

    // Top
    face(
        {-s, s, s}, { s, s, s},
        { s, s,-s}, {-s, s,-s}
    );

    // Bottom
    face(
        {-s,-s,-s}, { s,-s,-s},
        { s,-s, s}, {-s,-s, s}
    );

    return vertices;
}

}