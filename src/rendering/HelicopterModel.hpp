#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <tiny_gltf.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <cstdint>

#include "core/Shader.hpp"

class HelicopterModel
{
private:

    struct Primitive
    {
        GLuint vao = 0;
        GLuint texture = 0;

        GLsizei count = 0;
        GLenum indexType = GL_UNSIGNED_SHORT;

        std::size_t indexOffset = 0;

        glm::vec4 color{1.0f};
        glm::vec3 emission{0.0f};
        glm::vec3 center{0.0f};

        bool glass = false;
    };

    struct Node
    {
        std::string name;

        glm::mat4 local{1.0f};

        std::vector<int> children;
        std::vector<std::size_t> primitives;
    };

    struct DrawItem
    {
        const Primitive* primitive;
        glm::mat4 matrix;
        float depth;
    };

    std::vector<Node> nodes;
    std::vector<int> roots;

    std::vector<Primitive> primitives;

    std::vector<GLuint> buffers;
    std::vector<GLuint> textures;

    bool loaded = false;
    bool engineRunning = false;

    float rotorRPM = 0.0f;
    float mainAngle = 0.0f;
    float tailAngle = 0.0f;

    static constexpr float MAX_RPM = 320.0f;


    // ==========================================
    // GLTF NODE TRANSFORMATION
    // ==========================================

    static glm::mat4 nodeTransform(
        const tinygltf::Node& node)
    {
        if (node.matrix.size() == 16)
        {
            glm::mat4 result(1.0f);

            for (int c = 0; c < 4; ++c)
            {
                for (int r = 0; r < 4; ++r)
                {
                    result[c][r] =
                        float(node.matrix[c * 4 + r]);
                }
            }

            return result;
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


    // ==========================================
    // RELEASE OPENGL RESOURCES
    // ==========================================

    void clear()
    {
        for (auto& primitive : primitives)
        {
            if (primitive.vao)
                glDeleteVertexArrays(1, &primitive.vao);
        }

        for (GLuint buffer : buffers)
        {
            if (buffer)
                glDeleteBuffers(1, &buffer);
        }

        for (GLuint texture : textures)
        {
            if (texture)
                glDeleteTextures(1, &texture);
        }

        primitives.clear();
        buffers.clear();
        textures.clear();
        nodes.clear();
        roots.clear();

        loaded = false;

        engineRunning = false;
        rotorRPM = 0.0f;
        mainAngle = 0.0f;
        tailAngle = 0.0f;
    }


    // ==========================================
    // COLLECT HIERARCHICAL DRAW ITEMS
    // ==========================================

    void collect(
        int nodeIndex,
        const glm::mat4& parent,
        const glm::mat4& view,
        std::vector<DrawItem>& opaque,
        std::vector<DrawItem>& glass) const
    {
        const Node& node = nodes.at(nodeIndex);

        glm::mat4 local = node.local;

        if (node.name == "main_rotor")
        {
            local = glm::rotate(
                local,
                mainAngle,
                glm::vec3(0.0f, 1.0f, 0.0f)
            );
        }

        if (node.name == "tail_rotor")
        {
            local = glm::rotate(
                local,
                tailAngle,
                glm::vec3(1.0f, 0.0f, 0.0f)
            );
        }

        glm::mat4 world = parent * local;

        for (std::size_t index : node.primitives)
        {
            const auto& primitive = primitives[index];

            float depth =
                (view * world *
                 glm::vec4(primitive.center, 1.0f)).z;

            DrawItem item{
                &primitive,
                world,
                depth
            };

            if (primitive.glass)
                glass.push_back(item);
            else
                opaque.push_back(item);
        }

        for (int child : node.children)
        {
            collect(
                child,
                world,
                view,
                opaque,
                glass
            );
        }
    }


    // ==========================================
    // DRAW ONE MODEL COMPONENT
    // ==========================================

    void drawItem(
        const Shader& shader,
        const DrawItem& item) const
    {
        const Primitive& p = *item.primitive;

        shader.setBool(
            "uHasTexture",
            p.texture != 0
        );

        shader.setBool("uGlass", p.glass);

        shader.setVec3("uEmission", p.emission);

        glUniform4fv(
            glGetUniformLocation(
                shader.ID,
                "uBaseColor"
            ),
            1,
            glm::value_ptr(p.color)
        );

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(
            GL_TEXTURE_2D,
            p.texture
        );

        glBindVertexArray(p.vao);

        // Reuse model.vert's matrix attribute.
        // A single helicopter does not need an
        // instance buffer for every component.

        for (int c = 0; c < 4; ++c)
        {
            glVertexAttrib4fv(
                4 + c,
                glm::value_ptr(item.matrix[c])
            );
        }

        // The helicopter asset does not use
        // per-vertex COLOR_0 attributes.

        glVertexAttrib4f(
            3,
            1.0f, 1.0f, 1.0f, 1.0f
        );

        glVertexAttrib2f(2, 0.0f, 0.0f);

        glDrawElements(
            GL_TRIANGLES,
            p.count,
            p.indexType,
            reinterpret_cast<const void*>(
                p.indexOffset
            )
        );
    }


public:

    HelicopterModel() = default;

    ~HelicopterModel()
    {
        clear();
    }

    HelicopterModel(const HelicopterModel&) = delete;

    HelicopterModel& operator=(
        const HelicopterModel&) = delete;


    // ==========================================
    // LOAD HELICOPTER GLB
    // ==========================================

    bool load(const std::string& path)
    {
        clear();

        tinygltf::TinyGLTF loader;
        tinygltf::Model model;

        std::string error;
        std::string warning;

        if (!loader.LoadBinaryFromFile(
            &model, &error, &warning, path))
        {
            std::cerr
                << "Helicopter load failed:\n"
                << error << '\n';

            return false;
        }

        if (!warning.empty())
            std::cout << warning << '\n';

        try
        {
            if (!model.extensionsRequired.empty())
            {
                throw std::runtime_error(
                    "Model still has required extensions"
                );
            }

            buffers.resize(
                model.bufferViews.size(), 0
            );

            textures.resize(
                model.textures.size(), 0
            );

            nodes.resize(model.nodes.size());


            // ----------------------------------
            // UPLOAD GLTF BUFFER VIEWS
            // ----------------------------------

            auto getBuffer = [&](int index) -> GLuint
            {
                GLuint& id = buffers.at(index);

                if (id)
                    return id;

                const auto& view =
                    model.bufferViews.at(index);

                const auto& data =
                    model.buffers.at(view.buffer).data;

                if (view.byteOffset > data.size() ||
                    view.byteLength >
                        data.size() - view.byteOffset)
                {
                    throw std::runtime_error(
                        "Invalid buffer view"
                    );
                }

                glGenBuffers(1, &id);

                glBindBuffer(GL_ARRAY_BUFFER, id);

                glBufferData(
                    GL_ARRAY_BUFFER,
                    view.byteLength,
                    data.data() + view.byteOffset,
                    GL_STATIC_DRAW
                );

                return id;
            };


            // ----------------------------------
            // LOAD BASE COLOR TEXTURES
            // ----------------------------------

            auto getTexture = [&](int index) -> GLuint
            {
                if (index < 0)
                    return 0;

                GLuint& id = textures.at(index);

                if (id)
                    return id;

                const auto& texture =
                    model.textures.at(index);

                const auto& image =
                    model.images.at(texture.source);

                if (image.image.empty() ||
                    image.width <= 0 ||
                    image.height <= 0 ||
                    image.bits != 8 ||
                    image.component < 1 ||
                    image.component > 4)
                {
                    throw std::runtime_error(
                        "Unsupported helicopter texture"
                    );
                }

                std::size_t count =
                    std::size_t(image.width) *
                    std::size_t(image.height);

                if (image.image.size() <
                    count * image.component)
                {
                    throw std::runtime_error(
                        "Invalid texture data"
                    );
                }

                std::vector<unsigned char> rgba(
                    count * 4
                );

                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto* source =
                        image.image.data() +
                        i * image.component;

                    auto* dest = rgba.data() + i * 4;

                    if (image.component <= 2)
                    {
                        dest[0] = source[0];
                        dest[1] = source[0];
                        dest[2] = source[0];

                        dest[3] =
                            image.component == 2
                                ? source[1]
                                : 255;
                    }
                    else
                    {
                        dest[0] = source[0];
                        dest[1] = source[1];
                        dest[2] = source[2];

                        dest[3] =
                            image.component == 4
                                ? source[3]
                                : 255;
                    }
                }

                glGenTextures(1, &id);

                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, id);

                glPixelStorei(
                    GL_UNPACK_ALIGNMENT, 1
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

                glTexParameteri(
                    GL_TEXTURE_2D,
                    GL_TEXTURE_WRAP_S,
                    GL_REPEAT
                );

                glTexParameteri(
                    GL_TEXTURE_2D,
                    GL_TEXTURE_WRAP_T,
                    GL_REPEAT
                );

                glTexParameteri(
                    GL_TEXTURE_2D,
                    GL_TEXTURE_MIN_FILTER,
                    GL_LINEAR_MIPMAP_LINEAR
                );

                glTexParameteri(
                    GL_TEXTURE_2D,
                    GL_TEXTURE_MAG_FILTER,
                    GL_LINEAR
                );

                glGenerateMipmap(GL_TEXTURE_2D);

                glPixelStorei(
                    GL_UNPACK_ALIGNMENT, 4
                );

                return id;
            };


            // ----------------------------------
            // PRESERVE EVERY GLTF NODE
            // ----------------------------------

            for (std::size_t n = 0;
                 n < model.nodes.size(); ++n)
            {
                const auto& source = model.nodes[n];

                Node& node = nodes[n];

                node.name = source.name;

                node.local = nodeTransform(source);

                node.children = source.children;

                if (source.mesh < 0)
                    continue;

                const auto& mesh =
                    model.meshes.at(source.mesh);

                for (const auto& src : mesh.primitives)
                {
                    if (src.mode != TINYGLTF_MODE_TRIANGLES &&
                        src.mode != -1)
                    {
                        continue;
                    }

                    if (src.indices < 0)
                    {
                        throw std::runtime_error(
                            "Expected indexed geometry"
                        );
                    }

                    primitives.emplace_back();

                    std::size_t primitiveIndex =
                        primitives.size() - 1;

                    Primitive& p = primitives.back();

                    node.primitives.push_back(
                        primitiveIndex
                    );


                    // Material properties.

                    if (src.material >= 0)
                    {
                        const auto& material =
                            model.materials.at(src.material);

                        const auto& base =
                            material.pbrMetallicRoughness;

                        if (base.baseColorFactor.size() == 4)
                        {
                            p.color = glm::vec4(
                                base.baseColorFactor[0],
                                base.baseColorFactor[1],
                                base.baseColorFactor[2],
                                base.baseColorFactor[3]
                            );
                        }

                        p.texture = getTexture(
                            base.baseColorTexture.index
                        );

                        p.glass =
                            material.name == "glass" ||
                            material.alphaMode == "BLEND" ||
                            material.extensions.count(
                                "KHR_materials_transmission"
                            ) > 0;

                        if (material.emissiveFactor.size() == 3)
                        {
                            p.emission = glm::vec3(
                                material.emissiveFactor[0],
                                material.emissiveFactor[1],
                                material.emissiveFactor[2]
                            );
                        }

                        auto extension =
                            material.extensions.find(
                                "KHR_materials_emissive_strength"
                            );

                        if (
                            extension !=
                                material.extensions.end() &&
                            extension->second.Has(
                                "emissiveStrength"
                            )
                        )
                        {
                            p.emission *= float(
                                extension->second.Get(
                                    "emissiveStrength"
                                ).GetNumberAsDouble()
                            );
                        }
                    }


                    // Create vertex array object.

                    glGenVertexArrays(1, &p.vao);

                    glBindVertexArray(p.vao);


                    // Connect GLTF accessor to
                    // an OpenGL vertex attribute.

                    auto attachAttribute = [&](
                        const std::string& name,
                        GLuint location)
                    {
                        auto found =
                            src.attributes.find(name);

                        if (found == src.attributes.end())
                            return;

                        const auto& accessor =
                            model.accessors.at(found->second);

                        const auto& view =
                            model.bufferViews.at(
                                accessor.bufferView
                            );

                        int components =
                            tinygltf::GetNumComponentsInType(
                                accessor.type
                            );

                        int stride =
                            accessor.ByteStride(view);

                        if (accessor.sparse.isSparse ||
                            components < 1 ||
                            components > 4 ||
                            stride <= 0)
                        {
                            throw std::runtime_error(
                                "Unsupported vertex accessor"
                            );
                        }

                        GLuint buffer = getBuffer(
                            accessor.bufferView
                        );

                        glBindBuffer(
                            GL_ARRAY_BUFFER,
                            buffer
                        );

                        glVertexAttribPointer(
                            location,
                            components,
                            accessor.componentType,
                            accessor.normalized
                                ? GL_TRUE : GL_FALSE,
                            stride,
                            reinterpret_cast<const void*>(
                                accessor.byteOffset
                            )
                        );

                        glEnableVertexAttribArray(location);
                    };

                    attachAttribute("POSITION", 0);
                    attachAttribute("NORMAL", 1);
                    attachAttribute("TEXCOORD_0", 2);


                    // Calculate local mesh center.

                    const auto& position =
                        model.accessors.at(
                            src.attributes.at("POSITION")
                        );

                    if (position.minValues.size() == 3 &&
                        position.maxValues.size() == 3)
                    {
                        for (int c = 0; c < 3; ++c)
                        {
                            p.center[c] = float(
                                (
                                    position.minValues[c] +
                                    position.maxValues[c]
                                ) * 0.5
                            );
                        }
                    }


                    // Connect the index buffer.

                    const auto& indices =
                        model.accessors.at(src.indices);

                    if (
                        indices.componentType !=
                            GL_UNSIGNED_BYTE &&
                        indices.componentType !=
                            GL_UNSIGNED_SHORT &&
                        indices.componentType !=
                            GL_UNSIGNED_INT
                    )
                    {
                        throw std::runtime_error(
                            "Unsupported index format"
                        );
                    }

                    GLuint indexBuffer =
                        getBuffer(indices.bufferView);

                    glBindBuffer(
                        GL_ELEMENT_ARRAY_BUFFER,
                        indexBuffer
                    );

                    p.count = GLsizei(indices.count);

                    p.indexType = indices.componentType;

                    p.indexOffset = indices.byteOffset;

                    glBindVertexArray(0);
                }
            }


            // ----------------------------------
            // SELECT DEFAULT GLTF SCENE
            // ----------------------------------

            int sceneIndex =
                model.defaultScene >= 0
                    ? model.defaultScene : 0;

            roots =
                model.scenes.at(sceneIndex).nodes;

            if (primitives.empty())
            {
                throw std::runtime_error(
                    "No helicopter geometry loaded"
                );
            }

            glBindVertexArray(0);

            glBindBuffer(GL_ARRAY_BUFFER, 0);

            glBindTexture(GL_TEXTURE_2D, 0);

            loaded = true;

            std::size_t triangles = 0;
            int glassCount = 0;

            for (const auto& p : primitives)
            {
                triangles += p.count / 3;

                if (p.glass)
                    ++glassCount;
            }

            std::cout
                << "[HELICOPTER OK]\n"
                << "Nodes: " << nodes.size() << '\n'
                << "Primitives: " << primitives.size() << '\n'
                << "Triangles: " << triangles << '\n'
                << "Glass components: " << glassCount << '\n';

            for (const auto& node : nodes)
            {
                if (node.name == "main_rotor" ||
                    node.name == "tail_rotor")
                {
                    std::cout
                        << "[ROTOR FOUND] "
                        << node.name << '\n';
                }
            }

            return true;
        }
        catch (const std::exception& e)
        {
            std::cerr
                << "Helicopter error: "
                << e.what() << '\n';

            glBindVertexArray(0);

            clear();

            return false;
        }
    }


    // ==========================================
    // ENGINE AND ROTOR ANIMATION
    // ==========================================

    void toggleEngine()
    {
        engineRunning = !engineRunning;
    }

    bool isEngineRunning() const
    {
        return engineRunning;
    }

    float getRPM() const
    {
        return rotorRPM;
    }

    void update(float deltaTime)
    {
        float target =
            engineRunning ? MAX_RPM : 0.0f;

        float acceleration =
            engineRunning ? 80.0f : 55.0f;

        float difference =
            target - rotorRPM;

        float maximumChange =
            acceleration * deltaTime;

        rotorRPM += std::clamp(
            difference,
            -maximumChange,
            maximumChange
        );

        float radiansPerSecond =
            rotorRPM * 6.2831853f / 60.0f;

        mainAngle = std::fmod(
            mainAngle +
                radiansPerSecond * deltaTime,
            6.2831853f
        );

        tailAngle = std::fmod(
            tailAngle +
                radiansPerSecond * 4.0f * deltaTime,
            6.2831853f
        );
    }


    // ==========================================
    // RENDER COMPLETE HELICOPTER
    // ==========================================

    void draw(
        const Shader& shader,
        const glm::mat4& root,
        const glm::mat4& view,
        bool showGlass = true) const
    {
        if (!loaded)
            return;

        std::vector<DrawItem> opaque;
        std::vector<DrawItem> glass;

        for (int node : roots)
        {
            collect(
                node,
                root,
                view,
                opaque,
                glass
            );
        }

        shader.use();

        glEnable(GL_DEPTH_TEST);

        glDepthMask(GL_TRUE);

        glDisable(GL_BLEND);

        glDisable(GL_CULL_FACE);

        // First render all solid components.

        for (const auto& item : opaque)
            drawItem(shader, item);


        // Render transparent components last.

        if (showGlass)
        {
            std::sort(
                glass.begin(),
                glass.end(),

                [](const DrawItem& a,
                   const DrawItem& b)
                {
                    return a.depth < b.depth;
                }
            );

            glEnable(GL_BLEND);

            glBlendFunc(
                GL_SRC_ALPHA,
                GL_ONE_MINUS_SRC_ALPHA
            );

            glDepthMask(GL_FALSE);

            for (const auto& item : glass)
                drawItem(shader, item);

            glDepthMask(GL_TRUE);

            glDisable(GL_BLEND);
        }

        glBindVertexArray(0);

        glBindTexture(GL_TEXTURE_2D, 0);
    }
};