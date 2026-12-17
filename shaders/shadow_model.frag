#version 330 core

in vec2 TexCoord;
in vec4 VertexColor;

uniform sampler2D uTexture;

uniform bool uHasTexture;
uniform bool uAlphaMask;

uniform float uAlphaCutoff;

uniform vec4 uBaseColor;

void main()
{
    vec4 color =
        uBaseColor * VertexColor;

    if (uHasTexture)
    {
        color *= texture(
            uTexture,
            TexCoord
        );
    }

    if (uAlphaMask &&
        color.a < uAlphaCutoff)
    {
        discard;
    }
}