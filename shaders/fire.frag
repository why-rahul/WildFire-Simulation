#version 330 core

in vec2 TexCoord;

in float ParticleAge;
in float ParticleType;
in float ParticleSeed;

uniform float uTime;

out vec4 FragColor;


// ================================================
// PROCEDURAL NOISE
// ================================================

float hash(vec2 p)
{
    return fract(
        sin(dot(p, vec2(127.1, 311.7)))
        * 43758.5453
    );
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);

    vec2 u = f * f * (3.0 - 2.0 * f);

    return mix(
        mix(
            hash(i),
            hash(i + vec2(1.0, 0.0)),
            u.x
        ),
        mix(
            hash(i + vec2(0.0, 1.0)),
            hash(i + vec2(1.0, 1.0)),
            u.x
        ),
        u.y
    );
}

float fbm(vec2 p)
{
    return
        noise(p) * 0.55 +
        noise(p * 2.03) * 0.30 +
        noise(p * 4.07) * 0.15;
}


// ================================================
// GLOWING EMBERS
// ================================================

vec4 ember()
{
    vec2 p = TexCoord * 2.0 - 1.0;

    float distanceFromCenter = length(p);

    float glow =
        1.0 -
        smoothstep(
            0.0,
            1.0,
            distanceFromCenter
        );

    float life = 1.0 - ParticleAge;

    float flicker =
        0.75 +
        0.25 *
        sin(
            uTime * 12.0 +
            ParticleSeed
        );

    vec3 color =
        mix(
            vec3(1.0, 0.19, 0.015),
            vec3(1.0, 0.86, 0.35),
            glow
        );

    return vec4(
        color,
        glow * glow * life * flicker
    );
}


// ================================================
// ANIMATED FIRE
// ================================================

vec4 flame()
{
    vec2 uv = TexCoord;

    float t = uTime * 1.8;

    float n =
        fbm(
            vec2(
                uv.x * 5.5 + ParticleSeed,
                uv.y * 6.5 - t
            )
        );

    float turbulence =
        fbm(
            vec2(
                uv.x * 3.5 +
                ParticleSeed * 0.31,

                uv.y * 4.0 -
                t * 1.4
            )
        );

    float horizontal =
        (uv.x - 0.5) * 2.0;

    horizontal +=
        (n - 0.5) * 0.50 * uv.y;

    float width =
        mix(
            0.76,
            0.07,
            pow(uv.y, 0.85)
        );

    float shape =
        1.0 -
        smoothstep(
            width * 0.55,
            width + 0.12,
            abs(horizontal)
        );

    float baseFade =
        smoothstep(
            0.0,
            0.12,
            uv.y
        );

    float topFade =
        1.0 -
        smoothstep(
            0.76,
            1.0,
            uv.y
        );

    float detail =
        smoothstep(
            0.12,
            0.65,
            turbulence
        );

    float lifeFade =
        smoothstep(
            0.0,
            0.12,
            ParticleAge
        ) *
        (
            1.0 -
            smoothstep(
                0.48,
                1.0,
                ParticleAge
            )
        );

    float alpha =
        shape *
        baseFade *
        topFade *
        detail *
        lifeFade;

    float heat =
        clamp(
            shape * 0.70 +
            n * 0.45 -
            uv.y * 0.42 -
            ParticleAge * 0.20,
            0.0,
            1.0
        );

    vec3 darkRed =
        vec3(0.65, 0.025, 0.005);

    vec3 orange =
        vec3(1.0, 0.27, 0.015);

    vec3 yellow =
        vec3(1.0, 0.75, 0.09);

    vec3 hotCore =
        vec3(1.0, 0.97, 0.68);

    vec3 color =
        mix(
            darkRed,
            orange,
            smoothstep(0.0, 0.40, heat)
        );

    color =
        mix(
            color,
            yellow,
            smoothstep(0.38, 0.76, heat)
        );

    color =
        mix(
            color,
            hotCore,
            smoothstep(0.72, 1.0, heat)
        );

    return vec4(
        color,
        alpha * 0.90
    );
}


// ================================================
// MAIN
// ================================================

void main()
{
    vec4 color;

    if (ParticleType > 0.5)
    {
        color = ember();
    }
    else
    {
        color = flame();
    }

    if (color.a < 0.015)
    {
        discard;
    }

    FragColor = color;
}