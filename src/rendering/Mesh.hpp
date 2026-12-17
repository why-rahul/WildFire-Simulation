#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>

#include <vector>
#include <cstddef>
#include <cmath>

struct Vertex
{
    glm::vec3 position;
    glm::vec3 normal;
};

class Mesh
{
private:

    GLuint VAO = 0;
    GLuint VBO = 0;

    GLsizei vertexCount = 0;

public:

    explicit Mesh(const std::vector<Vertex>& vertices)
    {
        vertexCount =
            static_cast<GLsizei>(vertices.size());

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(Vertex),
            vertices.data(),
            GL_STATIC_DRAW
        );

        // Vertex position
        glVertexAttribPointer(
            0,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(
                offsetof(Vertex, position)
            )
        );

        glEnableVertexAttribArray(0);

        // Vertex normal
        glVertexAttribPointer(
            1,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(
                offsetof(Vertex, normal)
            )
        );

        glEnableVertexAttribArray(1);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    ~Mesh()
    {
        glDeleteBuffers(1, &VBO);
        glDeleteVertexArrays(1, &VAO);
    }

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void draw() const
    {
        glBindVertexArray(VAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            vertexCount
        );

        glBindVertexArray(0);
    }
};


// --------------------------------------------------
// Ground plane
// --------------------------------------------------

inline std::vector<Vertex> createGround(float size)
{
    float s = size / 2.0f;

    glm::vec3 normal(0.0f, 1.0f, 0.0f);

    return
    {
        {{-s, 0.0f, -s}, normal},
        {{-s, 0.0f,  s}, normal},
        {{ s, 0.0f,  s}, normal},

        {{-s, 0.0f, -s}, normal},
        {{ s, 0.0f,  s}, normal},
        {{ s, 0.0f, -s}, normal}
    };
}


// --------------------------------------------------
// Cylinder and cone geometry
// --------------------------------------------------

inline std::vector<Vertex> createFrustum(
    float bottomRadius,
    float topRadius,
    float height,
    int segments)
{
    std::vector<Vertex> vertices;

    constexpr float PI = 3.14159265359f;

    glm::vec3 bottomNormal(0.0f, -1.0f, 0.0f);
    glm::vec3 topNormal(0.0f, 1.0f, 0.0f);

    float slope =
        (bottomRadius - topRadius) / height;

    for (int i = 0; i < segments; ++i)
    {
        float a0 =
            2.0f * PI * i / segments;

        float a1 =
            2.0f * PI * (i + 1) / segments;

        float c0 = std::cos(a0);
        float s0 = std::sin(a0);

        float c1 = std::cos(a1);
        float s1 = std::sin(a1);

        glm::vec3 b0(
            bottomRadius * c0,
            0.0f,
            bottomRadius * s0
        );

        glm::vec3 b1(
            bottomRadius * c1,
            0.0f,
            bottomRadius * s1
        );

        glm::vec3 t0(
            topRadius * c0,
            height,
            topRadius * s0
        );

        glm::vec3 t1(
            topRadius * c1,
            height,
            topRadius * s1
        );

        glm::vec3 n0 = glm::normalize(
            glm::vec3(c0, slope, s0)
        );

        glm::vec3 n1 = glm::normalize(
            glm::vec3(c1, slope, s1)
        );

        // Side surface

        if (topRadius > 0.0f)
        {
            vertices.push_back({b0, n0});
            vertices.push_back({t1, n1});
            vertices.push_back({b1, n1});

            vertices.push_back({b0, n0});
            vertices.push_back({t0, n0});
            vertices.push_back({t1, n1});
        }
        else
        {
            glm::vec3 tipNormal =
                glm::normalize(n0 + n1);

            vertices.push_back({b0, n0});
            vertices.push_back({t1, tipNormal});
            vertices.push_back({b1, n1});
        }

        // Bottom surface

        vertices.push_back({
            glm::vec3(0.0f), bottomNormal
        });

        vertices.push_back({b0, bottomNormal});
        vertices.push_back({b1, bottomNormal});

        // Top surface

        if (topRadius > 0.0f)
        {
            vertices.push_back({
                glm::vec3(0.0f, height, 0.0f),
                topNormal
            });

            vertices.push_back({t1, topNormal});
            vertices.push_back({t0, topNormal});
        }
    }

    return vertices;
}


inline std::vector<Vertex> createCylinder(
    float radius,
    float height,
    int segments = 24)
{
    return createFrustum(
        radius,
        radius,
        height,
        segments
    );
}


inline std::vector<Vertex> createCone(
    float radius,
    float height,
    int segments = 24)
{
    return createFrustum(
        radius,
        0.0f,
        height,
        segments
    );
}