#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

class Shader
{
public:

    GLuint ID = 0;

    Shader(
        const std::string& vertexPath,
        const std::string& fragmentPath)
    {
        std::string vertexCode = readFile(vertexPath);
        std::string fragmentCode = readFile(fragmentPath);

        GLuint vertex = compile(
            GL_VERTEX_SHADER,
            vertexCode,
            vertexPath
        );

        GLuint fragment = 0;

        try
        {
            fragment = compile(
                GL_FRAGMENT_SHADER,
                fragmentCode,
                fragmentPath
            );
        }
        catch (...)
        {
            glDeleteShader(vertex);
            throw;
        }

        ID = glCreateProgram();

        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);

        glLinkProgram(ID);

        glDeleteShader(vertex);
        glDeleteShader(fragment);

        GLint success;

        glGetProgramiv(ID, GL_LINK_STATUS, &success);

        if (!success)
        {
            char infoLog[2048]{};

            glGetProgramInfoLog(
                ID, sizeof(infoLog), nullptr, infoLog
            );

            glDeleteProgram(ID);
            ID = 0;

            throw std::runtime_error(
                std::string("Shader linking failed:\n") +
                infoLog
            );
        }
    }

    ~Shader()
    {
        if (ID != 0)
            glDeleteProgram(ID);
    }

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const
    {
        glUseProgram(ID);
    }

    void setBool(
        const std::string& name,
        bool value) const
    {
        glUniform1i(
            glGetUniformLocation(ID, name.c_str()),
            static_cast<int>(value)
        );
    }

    void setFloat(
        const std::string& name,
        float value) const
    {
        glUniform1f(
            glGetUniformLocation(ID, name.c_str()),
            value
        );
    }

    void setVec3(
        const std::string& name,
        const glm::vec3& value) const
    {
        glUniform3fv(
            glGetUniformLocation(ID, name.c_str()),
            1,
            glm::value_ptr(value)
        );
    }

    void setMat4(
        const std::string& name,
        const glm::mat4& value) const
    {
        glUniformMatrix4fv(
            glGetUniformLocation(ID, name.c_str()),
            1,
            GL_FALSE,
            glm::value_ptr(value)
        );
    }

private:

    static std::string readFile(
        const std::string& path)
    {
        std::ifstream file(path);

        if (!file.is_open())
        {
            throw std::runtime_error(
                "Could not open shader: " + path
            );
        }

        std::stringstream stream;

        stream << file.rdbuf();

        return stream.str();
    }

    static GLuint compile(
        GLenum type,
        const std::string& code,
        const std::string& path)
    {
        GLuint shader = glCreateShader(type);

        const char* source = code.c_str();

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint success;

        glGetShaderiv(
            shader,
            GL_COMPILE_STATUS,
            &success
        );

        if (!success)
        {
            char infoLog[2048]{};

            glGetShaderInfoLog(
                shader,
                sizeof(infoLog),
                nullptr,
                infoLog
            );

            glDeleteShader(shader);

            throw std::runtime_error(
                "Shader compilation failed: " +
                path + "\n" + infoLog
            );
        }

        return shader;
    }
};