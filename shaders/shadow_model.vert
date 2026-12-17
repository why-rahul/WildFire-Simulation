#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec4 aColor;

layout (location = 4) in mat4 aInstanceModel;

uniform mat4 uLightSpaceMatrix;

out vec2 TexCoord;
out vec4 VertexColor;

void main()
{
    TexCoord = aTexCoord;

    VertexColor = aColor;

    gl_Position =
        uLightSpaceMatrix *
        aInstanceModel *
        vec4(aPosition, 1.0);
}