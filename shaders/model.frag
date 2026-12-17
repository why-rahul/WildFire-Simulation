#version 330 core

in vec3 FragPosition;
in vec3 Normal;
in vec2 TexCoord;
in vec4 VertexColor;

out vec4 FragColor;

uniform sampler2D uTexture;
uniform sampler2D uShadowMap;

uniform bool uHasTexture;
uniform bool uAlphaMask;
uniform bool uShadowsEnabled;
uniform bool uSoftShadows;

uniform float uAlphaCutoff;

uniform vec4 uBaseColor;

uniform vec3 uTreeTint;

uniform vec3 uSunDirection;
uniform vec3 uSunColor;
uniform vec3 uCameraPosition;
uniform vec3 uSkyColor;

uniform mat4 uLightSpaceMatrix;

const int MAX_FIRE_LIGHTS = 8;

uniform int uFireCount;

uniform vec3 uFirePositions[MAX_FIRE_LIGHTS];

uniform float uFirePowers[MAX_FIRE_LIGHTS];


// ==============================================
// SHADOW CALCULATION
// ==============================================

float calculateShadow(vec3 normal)
{
    if (!uShadowsEnabled)
        return 0.0;

    vec4 lightPosition =
        uLightSpaceMatrix *
        vec4(FragPosition, 1.0);

    vec3 projected =
        lightPosition.xyz /
        lightPosition.w;

    projected =
        projected * 0.5 + 0.5;

    if (
        any(lessThan(projected, vec3(0.0))) ||
        any(greaterThan(projected, vec3(1.0)))
    )
    {
        return 0.0;
    }


    // Reduce self-shadowing artifacts.

    float lightAngle =
        max(
            dot(
                normal,
                normalize(uSunDirection)
            ),
            0.0
        );

    float bias =
        max(
            0.0015 * (1.0 - lightAngle),
            0.0005
        );

    float currentDepth =
        projected.z;


    // Fast shadow mode.

    if (!uSoftShadows)
    {
        float closestDepth =
            texture(
                uShadowMap,
                projected.xy
            ).r;

        return
            currentDepth - bias > closestDepth
                ? 1.0
                : 0.0;
    }


    // Soft shadows using PCF.

    vec2 texelSize =
        1.0 /
        vec2(textureSize(uShadowMap, 0));

    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth =
                texture(
                    uShadowMap,

                    projected.xy +
                    vec2(x, y) *
                    texelSize
                ).r;

            shadow +=
                currentDepth - bias >
                closestDepth
                    ? 1.0
                    : 0.0;
        }
    }

    return shadow / 9.0;
}


// ==============================================
// AUTOMATIC FIRE LIGHTING
// ==============================================

vec3 calculateFireLight(
    vec3 normal,
    vec3 baseColor)
{
    vec3 total =
        vec3(0.0);

    vec3 fireColor =
        vec3(1.0, 0.34, 0.055);

    int count =
        clamp(
            uFireCount,
            0,
            MAX_FIRE_LIGHTS
        );

    for (int i = 0; i < count; ++i)
    {
        vec3 difference =
            uFirePositions[i] -
            FragPosition;

        float distanceSquared =
            dot(
                difference,
                difference
            );


        // Ignore distant fire lights.

        if (distanceSquared > 144.0)
            continue;

        vec3 direction =
            difference /
            sqrt(
                max(
                    distanceSquared,
                    0.0001
                )
            );

        float diffuse =
            max(
                dot(normal, direction),
                0.0
            );


        // Fire light decreases with distance.

        float attenuation =
            1.0 /
            (
                1.0 +
                0.22 * distanceSquared
            );

        float rangeFade =
            1.0 -
            smoothstep(
                64.0,
                144.0,
                distanceSquared
            );

        total +=
            baseColor *
            fireColor *
            uFirePowers[i] *
            attenuation *
            rangeFade *
            (0.12 + diffuse);
    }

    return total;
}


// ==============================================
// MAIN FRAGMENT SHADER
// ==============================================

void main()
{
    // Original GLTF material colour.

    vec4 baseColor =
        uBaseColor *
        VertexColor;


    // Apply original model texture.

    if (uHasTexture)
    {
        baseColor *=
            texture(
                uTexture,
                TexCoord
            );
    }


    // Alpha cutout for leaves and vegetation.

    if (
        uAlphaMask &&
        baseColor.a < uAlphaCutoff
    )
    {
        discard;
    }


    // ==========================================
    // TREE BURNING STATE
    // ==========================================

    baseColor.rgb *= uTreeTint;


    // Surface normal.

    vec3 normal =
        normalize(Normal);

    if (!gl_FrontFacing)
    {
        normal = -normal;
    }


    // Ambient lighting.

    vec3 ambient =
        baseColor.rgb * 0.22;


    // Directional sunlight.

    vec3 lightDirection =
        normalize(
            uSunDirection
        );

    float diffuseStrength =
        max(
            dot(
                normal,
                lightDirection
            ),
            0.0
        );

    vec3 diffuse =
        baseColor.rgb *
        diffuseStrength *
        uSunColor *
        0.80;


    // Real-time shadow calculation.

    float shadow = 0.0;

    if (diffuseStrength > 0.001)
    {
        shadow =
            calculateShadow(normal);
    }


    // Automatic local fire lighting.

    vec3 fireLight =
        calculateFireLight(
            normal,
            baseColor.rgb
        );


    // Combine all lighting contributions.

    vec3 result =
        ambient +

        (1.0 - shadow) * diffuse +

        fireLight;


    // Display gamma correction.

    result =
        pow(
            max(
                result,
                vec3(0.0)
            ),

            vec3(1.0 / 2.2)
        );


    // Atmospheric fog.

    float cameraDistance =
        length(
            uCameraPosition -
            FragPosition
        );

    float fogAmount =
        smoothstep(
            65.0,
            180.0,
            cameraDistance
        );

    result =
        mix(
            result,
            uSkyColor,
            fogAmount * 0.90
        );


    // Final model colour.

    FragColor =
        vec4(
            result,
            1.0
        );
}