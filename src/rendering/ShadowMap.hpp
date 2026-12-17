#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <iostream>

class ShadowMap
{
private:

    GLuint framebuffer = 0;
    GLuint depthTexture = 0;

    int resolution = 2048;

    bool ready = false;

public:

    explicit ShadowMap(int requestedResolution = 2048)
    {
        GLint maxTextureSize = 0;

        glGetIntegerv(
            GL_MAX_TEXTURE_SIZE,
            &maxTextureSize
        );

        resolution = std::min(
            requestedResolution,
            static_cast<int>(maxTextureSize)
        );

        glGenFramebuffers(
            1,
            &framebuffer
        );

        glGenTextures(
            1,
            &depthTexture
        );

        glBindTexture(
            GL_TEXTURE_2D,
            depthTexture
        );

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_DEPTH_COMPONENT24,

            resolution,
            resolution,

            0,
            GL_DEPTH_COMPONENT,
            GL_FLOAT,
            nullptr
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_BORDER
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_BORDER
        );

        float borderColor[] =
        {
            1.0f, 1.0f, 1.0f, 1.0f
        };

        glTexParameterfv(
            GL_TEXTURE_2D,
            GL_TEXTURE_BORDER_COLOR,
            borderColor
        );

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            framebuffer
        );

        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_2D,
            depthTexture,
            0
        );

        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        ready =
            glCheckFramebufferStatus(
                GL_FRAMEBUFFER
            ) == GL_FRAMEBUFFER_COMPLETE;

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            0
        );

        glBindTexture(
            GL_TEXTURE_2D,
            0
        );

        if (ready)
        {
            std::cout
                << "Shadow map created: "
                << resolution
                << " x "
                << resolution
                << '\n';
        }
        else
        {
            std::cerr
                << "Shadow framebuffer incomplete.\n"
                << "Continuing without shadows.\n";
        }
    }


    ~ShadowMap()
    {
        glDeleteFramebuffers(
            1,
            &framebuffer
        );

        glDeleteTextures(
            1,
            &depthTexture
        );
    }


    ShadowMap(const ShadowMap&) = delete;

    ShadowMap& operator=(const ShadowMap&) = delete;


    bool isReady() const
    {
        return ready;
    }


    void begin() const
    {
        glViewport(
            0,
            0,
            resolution,
            resolution
        );

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            framebuffer
        );

        glClear(
            GL_DEPTH_BUFFER_BIT
        );
    }


    void end() const
    {
        glBindFramebuffer(
            GL_FRAMEBUFFER,
            0
        );
    }


    void bind(unsigned int unit = 1) const
    {
        glActiveTexture(
            GL_TEXTURE0 + unit
        );

        glBindTexture(
            GL_TEXTURE_2D,
            depthTexture
        );

        glActiveTexture(
            GL_TEXTURE0
        );
    }


    glm::mat4 getLightSpaceMatrix(
        const glm::vec3& sunDirection
    ) const
    {
        glm::vec3 direction =
            glm::normalize(sunDirection);

        glm::vec3 target(
            0.0f,
            8.0f,
            0.0f
        );

        glm::vec3 lightPosition =
            target +
            direction * 160.0f;

        glm::mat4 lightProjection =
            glm::ortho(
                -125.0f,
                 125.0f,

                -125.0f,
                 125.0f,

                10.0f,
                300.0f
            );

        glm::mat4 lightView =
            glm::lookAt(
                lightPosition,
                target,
                glm::vec3(0.0f, 1.0f, 0.0f)
            );

        return lightProjection * lightView;
    }
};