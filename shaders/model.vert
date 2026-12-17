#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec4 aColor;

layout (location = 4) in mat4 aInstanceModel;

out vec3 FragPosition;
out vec3 Normal;
out vec2 TexCoord;
out vec4 VertexColor;

uniform mat4 uView;
uniform mat4 uProjection;

void main()
{
    vec4 worldPosition =
        aInstanceModel *
        vec4(aPosition, 1.0);

    FragPosition =
        worldPosition.xyz;

    Normal =
        mat3(
            transpose(
                inverse(aInstanceModel)
            )
        ) * aNormal;

    TexCoord = aTexCoord;

    VertexColor = aColor;

    gl_Position =
        uProjection *
        uView *
        worldPosition;
}