#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>

#include <string>
#include <vector>

#include "core/Shader.hpp"

class Model
{
public:

    Model() = default;

    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    bool load(const std::string& path);

    bool isLoaded() const
    {
        return !meshes.empty();
    }

    glm::mat4 fitHeight(float targetHeight) const;

    glm::mat4 fitWidth(float targetWidth) const;

    void setInstances(
        const std::vector<glm::mat4>& matrices
    );

    void draw(const Shader& shader) const;

    std::size_t triangleCount() const;

private:

    struct GPUVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 texCoord;
        glm::vec4 color;
    };

    struct GPUPrimitive
    {
        GLuint VAO = 0;
        GLuint VBO = 0;

        GLsizei vertexCount = 0;

        GLuint texture = 0;

        glm::vec4 baseColor{1.0f};

        float alphaCutoff = 0.5f;

        bool alphaMask = false;
    };

    std::vector<GPUPrimitive> meshes;

    std::vector<GLuint> textures;

    GLuint instanceVBO = 0;

    GLsizei instanceCount = 0;

    glm::vec3 minimum{0.0f};
    glm::vec3 maximum{0.0f};

    glm::mat4 fit(float scale) const;

    void clear();
};