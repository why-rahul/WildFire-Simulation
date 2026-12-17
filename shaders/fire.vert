#version 330 core

layout (location = 0) in vec2 aQuadPosition;

layout (location = 1) in vec4 aPositionSize;

layout (location = 2) in vec4 aParameters;

uniform mat4 uView;
uniform mat4 uProjection;

uniform vec3 uCameraRight;
uniform vec3 uCameraUp;

uniform float uTime;

out vec2 TexCoord;

out float ParticleAge;
out float ParticleType;
out float ParticleSeed;

void main()
{
    vec3 center = aPositionSize.xyz;

    float size = aPositionSize.w;

    ParticleAge = aParameters.x;

    ParticleType = aParameters.y;

    ParticleSeed = aParameters.z;

    TexCoord = aQuadPosition + vec2(0.5);

    float verticalStretch =
        ParticleType > 0.5
            ? 1.0
            : 1.85;

    float sway =
        sin(
            uTime * 4.0 +
            ParticleSeed
        ) * 0.10;

    vec2 position = aQuadPosition;

    if (ParticleType < 0.5)
    {
        position.x +=
            sway * TexCoord.y;
    }

    vec3 worldPosition =
        center +

        uCameraRight *
        position.x *
        size +

        uCameraUp *
        position.y *
        size *
        verticalStretch;

    gl_Position =
        uProjection *
        uView *
        vec4(worldPosition, 1.0);
}