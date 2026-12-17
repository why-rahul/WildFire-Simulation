#version 330 core

layout (location = 0) in vec2 aQuadPosition;
layout (location = 1) in vec4 aPositionSize;
layout (location = 2) in vec4 aParameters;

uniform mat4 uView;
uniform mat4 uProjection;

uniform vec3 uCameraRight;
uniform vec3 uCameraUp;

out vec2 TexCoord;

out float ParticleAge;
out float ParticleSeed;
out float CameraDepth;

void main()
{
    vec3 center =
        aPositionSize.xyz;

    float size =
        aPositionSize.w;

    ParticleAge =
        aParameters.x;

    ParticleSeed =
        aParameters.y;

    float angle =
        aParameters.z;

    TexCoord =
        aQuadPosition + vec2(0.5);

    // Slowly rotate each smoke billboard.

    float c = cos(angle);
    float s = sin(angle);

    mat2 rotation = mat2(
         c, s,
        -s, c
    );

    vec2 rotated =
        rotation * aQuadPosition;

    vec3 worldPosition =
        center +

        uCameraRight *
        rotated.x *
        size +

        uCameraUp *
        rotated.y *
        size;

    vec4 viewPosition =
        uView *
        vec4(worldPosition, 1.0);

    CameraDepth =
        -viewPosition.z;

    gl_Position =
        uProjection *
        viewPosition;
}