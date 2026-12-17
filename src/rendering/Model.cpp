#include "Model.hpp"

#include <tiny_gltf.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <unordered_map>


namespace
{

// ==================================================
// READ GLTF ACCESSOR DATA
// ==================================================

template<typename T>
T readValue(const unsigned char* data)
{
    T value{};

    std::memcpy(
        &value,
        data,
        sizeof(T)
    );

    return value;
}


double readComponent(
    const tinygltf::Model& model,
    const tinygltf::Accessor& accessor,
    std::size_t index,
    int component)
{
    if (accessor.bufferView < 0 ||
        accessor.sparse.isSparse)
    {
        throw std::runtime_error(
            "Unsupported accessor layout"
        );
    }

    if (index >= accessor.count)
    {
        throw std::runtime_error(
            "Accessor index out of range"
        );
    }

    const auto& view =
        model.bufferViews.at(
            accessor.bufferView
        );

    const auto& buffer =
        model.buffers.at(view.buffer);

    int componentSize =
        tinygltf::GetComponentSizeInBytes(
            accessor.componentType
        );

    int componentCount =
        tinygltf::GetNumComponentsInType(
            accessor.type
        );

    int stride = accessor.ByteStride(view);

    if (stride <= 0 ||
        componentSize <= 0 ||
        component < 0 ||
        component >= componentCount)
    {
        throw std::runtime_error(
            "Invalid accessor format"
        );
    }

    std::size_t offset =
        view.byteOffset +
        accessor.byteOffset +
        index * stride +
        component * componentSize;

    if (offset > buffer.data.size() ||
        static_cast<std::size_t>(componentSize) >
            buffer.data.size() - offset)
    {
        throw std::runtime_error(
            "Invalid GLTF buffer offset"
        );
    }

    const unsigned char* data =
        buffer.data.data() + offset;

    switch (accessor.componentType)
    {
        case TINYGLTF_COMPONENT_TYPE_FLOAT:

            return readValue<float>(data);


        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
        {
            auto v = readValue<std::uint8_t>(data);

            return accessor.normalized
                ? v / 255.0
                : static_cast<double>(v);
        }


        case TINYGLTF_COMPONENT_TYPE_BYTE:
        {
            auto v = readValue<std::int8_t>(data);

            return accessor.normalized
                ? std::max(v / 127.0, -1.0)
                : static_cast<double>(v);
        }


        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
        {
            auto v = readValue<std::uint16_t>(data);

            return accessor.normalized
                ? v / 65535.0
                : static_cast<double>(v);
        }


        case TINYGLTF_COMPONENT_TYPE_SHORT:
        {
            auto v = readValue<std::int16_t>(data);

            return accessor.normalized
                ? std::max(v / 32767.0, -1.0)
                : static_cast<double>(v);
        }


        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:

            return readValue<std::uint32_t>(data);


        default:

            throw std::runtime_error(
                "Unsupported accessor component type"
            );
    }
}


// ==================================================
// READ VECTORS
// ==================================================

glm::vec3 readVec3(
    const tinygltf::Model& model,
    const tinygltf::Accessor& accessor,
    std::size_t index)
{
    return glm::vec3(
        readComponent(model, accessor, index, 0),
        readComponent(model, accessor, index, 1),
        readComponent(model, accessor, index, 2)
    );
}


glm::vec2 readVec2(
    const tinygltf::Model& model,
    const tinygltf::Accessor& accessor,
    std::size_t index)
{
    return glm::vec2(
        readComponent(model, accessor, index, 0),
        readComponent(model, accessor, index, 1)
    );
}


// ==================================================
// NODE TRANSFORMATION
// ==================================================

glm::mat4 getNodeTransform(
    const tinygltf::Node& node)
{
    if (node.matrix.size() == 16)
    {
        glm::mat4 matrix(1.0f);

        for (int col = 0; col < 4; ++col)
        {
            for (int row = 0; row < 4; ++row)
            {
                matrix[col][row] =
                    static_cast<float>(
                        node.matrix[col * 4 + row]
                    );
            }
        }

        return matrix;
    }

    glm::vec3 translation(0.0f);

    glm::vec3 scale(1.0f);

    glm::quat rotation(
        1.0f, 0.0f, 0.0f, 0.0f
    );

    if (node.translation.size() == 3)
    {
        translation = glm::vec3(
            node.translation[0],
            node.translation[1],
            node.translation[2]
        );
    }

    if (node.scale.size() == 3)
    {
        scale = glm::vec3(
            node.scale[0],
            node.scale[1],
            node.scale[2]
        );
    }

    if (node.rotation.size() == 4)
    {
        // GLTF stores quaternion as x, y, z, w.
        // GLM expects w, x, y, z.

        rotation = glm::quat(
            node.rotation[3],
            node.rotation[0],
            node.rotation[1],
            node.rotation[2]
        );
    }

    return
        glm::translate(
            glm::mat4(1.0f),
            translation
        ) *

        glm::mat4_cast(rotation) *

        glm::scale(
            glm::mat4(1.0f),
            scale
        );
}

}


// ==================================================
// DESTRUCTOR
// ==================================================

Model::~Model()
{
    clear();
}


// ==================================================
// RELEASE GPU RESOURCES
// ==================================================

void Model::clear()
{
    for (auto& mesh : meshes)
    {
        glDeleteVertexArrays(
            1,
            &mesh.VAO
        );

        glDeleteBuffers(
            1,
            &mesh.VBO
        );
    }

    for (GLuint texture : textures)
    {
        glDeleteTextures(
            1,
            &texture
        );
    }

    if (instanceVBO != 0)
    {
        glDeleteBuffers(
            1,
            &instanceVBO
        );
    }

    meshes.clear();
    textures.clear();

    instanceVBO = 0;
    instanceCount = 0;
}


// ==================================================
// LOAD MODEL
// ==================================================

bool Model::load(const std::string& path)
{
    clear();

    tinygltf::Model gltf;

    tinygltf::TinyGLTF loader;

    std::string error;
    std::string warning;

    bool loaded = false;

    std::string extension =
        std::filesystem::path(path)
            .extension()
            .string();

    if (extension == ".glb")
    {
        loaded = loader.LoadBinaryFromFile(
            &gltf,
            &error,
            &warning,
            path
        );
    }
    else
    {
        loaded = loader.LoadASCIIFromFile(
            &gltf,
            &error,
            &warning,
            path
        );
    }

    if (!warning.empty())
    {
        std::cerr
            << "GLTF warning: "
            << warning << '\n';
    }

    if (!loaded)
    {
        std::cerr
            << "Model loading failed: "
            << path << '\n'
            << error << '\n';

        return false;
    }

    minimum = glm::vec3(
        std::numeric_limits<float>::max()
    );

    maximum = glm::vec3(
        std::numeric_limits<float>::lowest()
    );

    std::unordered_map<int, GLuint> textureCache;

    try
    {
        glGenBuffers(
            1,
            &instanceVBO
        );

        // ==========================================
        // TEXTURE LOADING
        // ==========================================

        auto loadTexture = [&](int index) -> GLuint
        {
            if (index < 0)
                return 0;

            auto found =
                textureCache.find(index);

            if (found != textureCache.end())
                return found->second;

            const auto& texture =
                gltf.textures.at(index);

            if (texture.source < 0)
                return 0;

            const auto& image =
                gltf.images.at(texture.source);

            if (image.image.empty() ||
                image.width <= 0 ||
                image.height <= 0 ||
                image.bits != 8 ||
                image.component < 1 ||
                image.component > 4)
            {
                std::cerr
                    << "Unsupported image in: "
                    << path << '\n';

                return 0;
            }

            std::size_t pixelCount =
                static_cast<std::size_t>(
                    image.width
                ) * image.height;

            if (image.image.size() <
                pixelCount * image.component)
            {
                throw std::runtime_error(
                    "Invalid image data"
                );
            }

            // Convert image to RGBA.

            std::vector<unsigned char> rgba(
                pixelCount * 4
            );

            for (std::size_t i = 0;
                 i < pixelCount; ++i)
            {
                const unsigned char* source =
                    image.image.data() +
                    i * image.component;

                unsigned char* destination =
                    rgba.data() + i * 4;

                if (image.component == 1)
                {
                    destination[0] = source[0];
                    destination[1] = source[0];
                    destination[2] = source[0];
                    destination[3] = 255;
                }
                else if (image.component == 2)
                {
                    destination[0] = source[0];
                    destination[1] = source[0];
                    destination[2] = source[0];
                    destination[3] = source[1];
                }
                else if (image.component == 3)
                {
                    destination[0] = source[0];
                    destination[1] = source[1];
                    destination[2] = source[2];
                    destination[3] = 255;
                }
                else
                {
                    std::memcpy(
                        destination,
                        source,
                        4
                    );
                }
            }

            GLuint textureID = 0;

            glGenTextures(
                1,
                &textureID
            );

            textures.push_back(textureID);

            glBindTexture(
                GL_TEXTURE_2D,
                textureID
            );

            glPixelStorei(
                GL_UNPACK_ALIGNMENT,
                1
            );

            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_SRGB8_ALPHA8,
                image.width,
                image.height,
                0,
                GL_RGBA,
                GL_UNSIGNED_BYTE,
                rgba.data()
            );

            GLint wrapS = GL_REPEAT;
            GLint wrapT = GL_REPEAT;

            GLint minFilter =
                GL_LINEAR_MIPMAP_LINEAR;

            GLint magFilter =
                GL_LINEAR;

            if (texture.sampler >= 0)
            {
                const auto& sampler =
                    gltf.samplers.at(
                        texture.sampler
                    );

                wrapS = sampler.wrapS;
                wrapT = sampler.wrapT;

                if (sampler.minFilter > 0)
                    minFilter = sampler.minFilter;

                if (sampler.magFilter > 0)
                    magFilter = sampler.magFilter;
            }

            glTexParameteri(
                GL_TEXTURE_2D,
                GL_TEXTURE_WRAP_S,
                wrapS
            );

            glTexParameteri(
                GL_TEXTURE_2D,
                GL_TEXTURE_WRAP_T,
                wrapT
            );

            glTexParameteri(
                GL_TEXTURE_2D,
                GL_TEXTURE_MIN_FILTER,
                minFilter
            );

            glTexParameteri(
                GL_TEXTURE_2D,
                GL_TEXTURE_MAG_FILTER,
                magFilter
            );

            glGenerateMipmap(
                GL_TEXTURE_2D
            );

            glPixelStorei(
                GL_UNPACK_ALIGNMENT,
                4
            );

            glBindTexture(
                GL_TEXTURE_2D,
                0
            );

            textureCache[index] = textureID;

            return textureID;
        };


        // ==========================================
        // PROCESS MESH PRIMITIVE
        // ==========================================

        auto processPrimitive = [&](
            const tinygltf::Primitive& primitive,
            const glm::mat4& transform)
        {
            // Only triangle primitives are supported.

            if (primitive.mode != -1 &&
                primitive.mode !=
                    TINYGLTF_MODE_TRIANGLES)
            {
                return;
            }

            auto positionAttribute =
                primitive.attributes.find(
                    "POSITION"
                );

            if (positionAttribute ==
                primitive.attributes.end())
            {
                return;
            }

            const auto& positions =
                gltf.accessors.at(
                    positionAttribute->second
                );

            auto getAttribute = [&](
                const std::string& name
            ) -> const tinygltf::Accessor*
            {
                auto it =
                    primitive.attributes.find(name);

                if (it ==
                    primitive.attributes.end())
                {
                    return nullptr;
                }

                return &gltf.accessors.at(
                    it->second
                );
            };

            const auto* normals =
                getAttribute("NORMAL");

            const auto* texCoords =
                getAttribute("TEXCOORD_0");

            const auto* colors =
                getAttribute("COLOR_0");

            glm::mat3 normalMatrix =
                glm::transpose(
                    glm::inverse(
                        glm::mat3(transform)
                    )
                );

            std::vector<GPUVertex> sourceVertices;

            sourceVertices.reserve(
                positions.count
            );

            for (std::size_t i = 0;
                 i < positions.count; ++i)
            {
                GPUVertex vertex{};

                glm::vec3 position =
                    readVec3(
                        gltf,
                        positions,
                        i
                    );

                vertex.position =
                    glm::vec3(
                        transform *
                        glm::vec4(
                            position,
                            1.0f
                        )
                    );

                vertex.normal =
                    glm::vec3(0.0f, 1.0f, 0.0f);

                if (normals)
                {
                    glm::vec3 normal =
                        normalMatrix *
                        readVec3(
                            gltf,
                            *normals,
                            i
                        );

                    if (glm::length(normal) > 0.00001f)
                    {
                        vertex.normal =
                            glm::normalize(normal);
                    }
                }

                vertex.texCoord =
                    glm::vec2(0.0f);

                if (texCoords)
                {
                    vertex.texCoord =
                        readVec2(
                            gltf,
                            *texCoords,
                            i
                        );
                }

                vertex.color =
                    glm::vec4(1.0f);

                if (colors)
                {
                    int components =
                        tinygltf::GetNumComponentsInType(
                            colors->type
                        );

                    for (int c = 0;
                         c < std::min(components, 4);
                         ++c)
                    {
                        vertex.color[c] =
                            static_cast<float>(
                                readComponent(
                                    gltf,
                                    *colors,
                                    i,
                                    c
                                )
                            );
                    }
                }

                sourceVertices.push_back(vertex);
            }


            // --------------------------------------
            // Read triangle indices
            // --------------------------------------

            std::vector<std::uint32_t> indices;

            if (primitive.indices >= 0)
            {
                const auto& accessor =
                    gltf.accessors.at(
                        primitive.indices
                    );

                indices.reserve(accessor.count);

                for (std::size_t i = 0;
                     i < accessor.count; ++i)
                {
                    indices.push_back(
                        static_cast<std::uint32_t>(
                            readComponent(
                                gltf,
                                accessor,
                                i,
                                0
                            )
                        )
                    );
                }
            }
            else
            {
                for (std::size_t i = 0;
                     i < positions.count; ++i)
                {
                    indices.push_back(
                        static_cast<std::uint32_t>(i)
                    );
                }
            }


            // --------------------------------------
            // Expand indexed geometry into triangles
            // --------------------------------------

            std::vector<GPUVertex> vertices;

            vertices.reserve(indices.size());

            for (std::size_t i = 0;
                 i + 2 < indices.size();
                 i += 3)
            {
                GPUVertex a =
                    sourceVertices.at(indices[i]);

                GPUVertex b =
                    sourceVertices.at(indices[i + 1]);

                GPUVertex c =
                    sourceVertices.at(indices[i + 2]);

                // Generate face normals if missing.

                if (!normals)
                {
                    glm::vec3 normal =
                        glm::cross(
                            b.position - a.position,
                            c.position - a.position
                        );

                    if (glm::length(normal) > 0.00001f)
                    {
                        normal =
                            glm::normalize(normal);

                        a.normal = normal;
                        b.normal = normal;
                        c.normal = normal;
                    }
                }

                vertices.push_back(a);
                vertices.push_back(b);
                vertices.push_back(c);
            }

            if (vertices.empty())
                return;


            // --------------------------------------
            // Calculate model bounds
            // --------------------------------------

            for (const auto& vertex : vertices)
            {
                minimum = glm::min(
                    minimum,
                    vertex.position
                );

                maximum = glm::max(
                    maximum,
                    vertex.position
                );
            }


            // --------------------------------------
            // Material information
            // --------------------------------------

            GPUPrimitive gpu;

            if (primitive.material >= 0)
            {
                const auto& material =
                    gltf.materials.at(
                        primitive.material
                    );

                const auto& pbr =
                    material.pbrMetallicRoughness;

                if (pbr.baseColorFactor.size() == 4)
                {
                    gpu.baseColor = glm::vec4(
                        pbr.baseColorFactor[0],
                        pbr.baseColorFactor[1],
                        pbr.baseColorFactor[2],
                        pbr.baseColorFactor[3]
                    );
                }

                if (pbr.baseColorTexture.index >= 0 &&
                    pbr.baseColorTexture.texCoord == 0)
                {
                    gpu.texture = loadTexture(
                        pbr.baseColorTexture.index
                    );
                }

                gpu.alphaMask =
                    material.alphaMode == "MASK" ||
                    material.alphaMode == "BLEND";

                gpu.alphaCutoff =
                    material.alphaMode == "BLEND"
                        ? 0.35f
                        : static_cast<float>(
                            material.alphaCutoff
                        );
            }

            gpu.vertexCount =
                static_cast<GLsizei>(
                    vertices.size()
                );


            // --------------------------------------
            // Upload geometry to GPU
            // --------------------------------------

            glGenVertexArrays(
                1,
                &gpu.VAO
            );

            glGenBuffers(
                1,
                &gpu.VBO
            );

            glBindVertexArray(gpu.VAO);

            glBindBuffer(
                GL_ARRAY_BUFFER,
                gpu.VBO
            );

            glBufferData(
                GL_ARRAY_BUFFER,
                vertices.size() *
                    sizeof(GPUVertex),
                vertices.data(),
                GL_STATIC_DRAW
            );


            // Location 0: Position

            glVertexAttribPointer(
                0, 3, GL_FLOAT, GL_FALSE,
                sizeof(GPUVertex),
                reinterpret_cast<void*>(
                    offsetof(GPUVertex, position)
                )
            );

            glEnableVertexAttribArray(0);


            // Location 1: Normal

            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE,
                sizeof(GPUVertex),
                reinterpret_cast<void*>(
                    offsetof(GPUVertex, normal)
                )
            );

            glEnableVertexAttribArray(1);


            // Location 2: Texture coordinates

            glVertexAttribPointer(
                2, 2, GL_FLOAT, GL_FALSE,
                sizeof(GPUVertex),
                reinterpret_cast<void*>(
                    offsetof(GPUVertex, texCoord)
                )
            );

            glEnableVertexAttribArray(2);


            // Location 3: Vertex colour

            glVertexAttribPointer(
                3, 4, GL_FLOAT, GL_FALSE,
                sizeof(GPUVertex),
                reinterpret_cast<void*>(
                    offsetof(GPUVertex, color)
                )
            );

            glEnableVertexAttribArray(3);


            // --------------------------------------
            // Instance transformation matrix
            // Locations 4, 5, 6 and 7
            // --------------------------------------

            glBindBuffer(
                GL_ARRAY_BUFFER,
                instanceVBO
            );

            for (int i = 0; i < 4; ++i)
            {
                glVertexAttribPointer(
                    4 + i,
                    4,
                    GL_FLOAT,
                    GL_FALSE,
                    sizeof(glm::mat4),

                    reinterpret_cast<void*>(
                        i * sizeof(glm::vec4)
                    )
                );

                glEnableVertexAttribArray(
                    4 + i
                );

                glVertexAttribDivisor(
                    4 + i,
                    1
                );
            }

            glBindVertexArray(0);

            glBindBuffer(
                GL_ARRAY_BUFFER,
                0
            );

            meshes.push_back(gpu);
        };


        // ==========================================
        // TRAVERSE GLTF NODE HIERARCHY
        // ==========================================

        std::function<void(int, glm::mat4)>
            visitNode;

        visitNode = [&](
            int nodeIndex,
            glm::mat4 parentTransform)
        {
            const auto& node =
                gltf.nodes.at(nodeIndex);

            glm::mat4 transform =
                parentTransform *
                getNodeTransform(node);

            if (node.mesh >= 0)
            {
                const auto& mesh =
                    gltf.meshes.at(node.mesh);

                for (const auto& primitive :
                     mesh.primitives)
                {
                    processPrimitive(
                        primitive,
                        transform
                    );
                }
            }

            for (int child : node.children)
            {
                visitNode(
                    child,
                    transform
                );
            }
        };


        // Use the default GLTF scene.

        if (!gltf.scenes.empty())
        {
            int sceneIndex =
                gltf.defaultScene >= 0
                    ? gltf.defaultScene
                    : 0;

            const auto& scene =
                gltf.scenes.at(sceneIndex);

            for (int node : scene.nodes)
            {
                visitNode(
                    node,
                    glm::mat4(1.0f)
                );
            }
        }
        else
        {
            // Find root nodes if no scene exists.

            std::vector<bool> isChild(
                gltf.nodes.size(),
                false
            );

            for (const auto& node : gltf.nodes)
            {
                for (int child : node.children)
                {
                    isChild.at(child) = true;
                }
            }

            for (std::size_t i = 0;
                 i < gltf.nodes.size(); ++i)
            {
                if (!isChild[i])
                {
                    visitNode(
                        static_cast<int>(i),
                        glm::mat4(1.0f)
                    );
                }
            }
        }

        if (meshes.empty())
        {
            throw std::runtime_error(
                "No supported triangle meshes found"
            );
        }

        std::cout
            << "[MODEL OK] "
            << std::filesystem::path(path)
                   .filename().string()

            << " | Primitives: "
            << meshes.size()

            << " | Triangles: "
            << triangleCount()

            << '\n';

        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr
            << "[MODEL ERROR] "
            << path << '\n'
            << e.what() << '\n';

        clear();

        return false;
    }
}


// ==================================================
// MODEL NORMALIZATION
// ==================================================

glm::mat4 Model::fit(float scale) const
{
    glm::vec3 center =
        (minimum + maximum) * 0.5f;

    glm::vec3 groundCenter(
        center.x,
        minimum.y,
        center.z
    );

    return
        glm::scale(
            glm::mat4(1.0f),
            glm::vec3(scale)
        ) *

        glm::translate(
            glm::mat4(1.0f),
            -groundCenter
        );
}


glm::mat4 Model::fitHeight(
    float targetHeight) const
{
    if (!isLoaded())
        return glm::mat4(1.0f);

    float height = std::max(
        maximum.y - minimum.y,
        0.0001f
    );

    return fit(
        targetHeight / height
    );
}


glm::mat4 Model::fitWidth(
    float targetWidth) const
{
    if (!isLoaded())
        return glm::mat4(1.0f);

    glm::vec3 size =
        maximum - minimum;

    float width = std::max(
        std::max(size.x, size.z),
        0.0001f
    );

    return fit(
        targetWidth / width
    );
}


// ==================================================
// UPLOAD INSTANCE MATRICES
// ==================================================

void Model::setInstances(
    const std::vector<glm::mat4>& matrices)
{
    if (!isLoaded())
        return;

    instanceCount =
        static_cast<GLsizei>(
            matrices.size()
        );

    glBindBuffer(
        GL_ARRAY_BUFFER,
        instanceVBO
    );

    glBufferData(
        GL_ARRAY_BUFFER,
        matrices.size() *
            sizeof(glm::mat4),

        matrices.data(),

        GL_STATIC_DRAW
    );

    glBindBuffer(
        GL_ARRAY_BUFFER,
        0
    );
}


// ==================================================
// DRAW MODEL INSTANCES
// ==================================================

void Model::draw(const Shader& shader) const
{
    if (!isLoaded() ||
        instanceCount == 0)
    {
        return;
    }

    for (const auto& mesh : meshes)
    {
        shader.setBool(
            "uHasTexture",
            mesh.texture != 0
        );

        shader.setBool(
            "uAlphaMask",
            mesh.alphaMask
        );

        shader.setFloat(
            "uAlphaCutoff",
            mesh.alphaCutoff
        );

        glUniform4fv(
            glGetUniformLocation(
                shader.ID,
                "uBaseColor"
            ),
            1,
            glm::value_ptr(mesh.baseColor)
        );

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(
            GL_TEXTURE_2D,
            mesh.texture
        );

        glBindVertexArray(mesh.VAO);

        glDrawArraysInstanced(
            GL_TRIANGLES,
            0,
            mesh.vertexCount,
            instanceCount
        );
    }

    glBindVertexArray(0);

    glBindTexture(
        GL_TEXTURE_2D,
        0
    );
}


// ==================================================
// TRIANGLE COUNT
// ==================================================

std::size_t Model::triangleCount() const
{
    std::size_t total = 0;

    for (const auto& mesh : meshes)
    {
        total += mesh.vertexCount / 3;
    }

    return total;
}