#version 330 core

in vec2 TexCoord;

in float ParticleAge;
in float ParticleSeed;
in float CameraDepth;

uniform float uTime;
uniform vec3 uSkyColor;

out vec4 FragColor;


// ================================================
// PROCEDURAL NOISE
// ================================================

float hash(vec2 p)
{
    vec3 p3 =
        fract(vec3(p.xyx) * 0.1031);

    p3 +=
        dot(p3, p3.yzx + 33.33);

    return fract(
        (p3.x + p3.y) * p3.z
    );
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);

    vec2 u =
        f * f * (3.0 - 2.0 * f);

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
        noise(p) * 0.57 +
        noise(p * 2.07) * 0.28 +
        noise(p * 4.13) * 0.15;
}


// ================================================
// MAIN SMOKE SHADER
// ================================================

void main()
{
    vec2 uv = TexCoord;

    vec2 p =
        uv * 2.0 - 1.0;

    float radius =
        length(p);

    // Discard pixels outside the smoke cloud.

    if (radius > 1.0)
        discard;

    vec2 drift = vec2(
        uTime * 0.11,
        -uTime * 0.14
    );

    float turbulence =
        fbm(
            uv * 4.5 +
            drift +
            vec2(ParticleSeed)
        );

    // Irregular cloud boundaries.

    float shape =
        1.0 -
        smoothstep(
            0.30,
            0.98,
            radius +
            (turbulence - 0.5) * 0.35
        );

    // Avoid sharp billboard boundaries.

    float edgeFade =
        1.0 -
        smoothstep(
            0.72,
            1.0,
            radius
        );

    // Fade in and gradually dissipate.

    float fadeIn =
        smoothstep(
            0.0,
            0.10,
            ParticleAge
        );

    float fadeOut =
        1.0 -
        smoothstep(
            0.35,
            1.0,
            ParticleAge
        );

    float density =
        smoothstep(
            0.15,
            0.75,
            turbulence
        );

    float alpha =
        shape *
        edgeFade *
        fadeIn *
        fadeOut *
        density *
        0.58;

    // Smoke starts dark and becomes lighter
    // as it rises and disperses.

    vec3 darkSmoke =
        vec3(0.09, 0.085, 0.08);

    vec3 lightSmoke =
        vec3(0.43, 0.44, 0.45);

    vec3 color =
        mix(
            darkSmoke,
            lightSmoke,
            ParticleAge
        );

    color *=
        0.75 +
        turbulence * 0.50;

    // Atmospheric fog at greater distances.

    float fog =
        smoothstep(
            65.0,
            180.0,
            CameraDepth
        );

    color = mix(
        color,
        uSkyColor,
        fog * 0.90
    );

    if (alpha < 0.01)
        discard;

    FragColor =
        vec4(color, alpha);
}