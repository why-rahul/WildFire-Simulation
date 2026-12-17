#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;

out vec3 FragPosition;
out vec3 Normal;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

void main()
{
    vec4 worldPosition =
        uModel * vec4(aPosition, 1.0);

    FragPosition = worldPosition.xyz;

    Normal = mat3(
        transpose(inverse(uModel))
    ) * aNormal;

    gl_Position =
        uProjection *
        uView *
        worldPosition;
}