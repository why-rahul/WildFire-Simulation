
#version 330 core

in vec3 FragPosition;
in vec3 Normal;

out vec4 FragColor;

uniform vec3 uColor;
uniform vec3 uSunDirection;
uniform vec3 uSunColor;
uniform vec3 uCameraPosition;
uniform vec3 uSkyColor;

uniform float uTime;
uniform float uMaterial;

uniform sampler2D uShadowMap;
uniform sampler2D uBurnMap;

uniform mat4 uLightSpaceMatrix;

uniform bool uShadowsEnabled;
uniform bool uSoftShadows;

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
        uLightSpaceMatrix * vec4(FragPosition, 1.0);

    vec3 projected =
        lightPosition.xyz / lightPosition.w;

    projected = projected * 0.5 + 0.5;

    if (
        any(lessThan(projected, vec3(0.0))) ||
        any(greaterThan(projected, vec3(1.0)))
    )
        return 0.0;

    float lightAngle =
        max(
            dot(normal, normalize(uSunDirection)),
            0.0
        );

    float bias =
        max(0.0015 * (1.0 - lightAngle), 0.0005);

    float currentDepth = projected.z;

    if (!uSoftShadows)
    {
        float closestDepth =
            texture(uShadowMap, projected.xy).r;

        return currentDepth - bias > closestDepth
            ? 1.0 : 0.0;
    }

    vec2 texelSize =
        1.0 / vec2(textureSize(uShadowMap, 0));

    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth =
                texture(
                    uShadowMap,
                    projected.xy + vec2(x, y) * texelSize
                ).r;

            shadow +=
                currentDepth - bias > closestDepth
                ? 1.0 : 0.0;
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
    vec3 total = vec3(0.0);

    vec3 fireColor =
        vec3(1.0, 0.34, 0.055);

    int count =
        clamp(uFireCount, 0, MAX_FIRE_LIGHTS);

    for (int i = 0; i < count; ++i)
    {
        vec3 difference =
            uFirePositions[i] - FragPosition;

        float distanceSquared =
            dot(difference, difference);

        if (distanceSquared > 144.0)
            continue;

        vec3 lightDirection =
            difference /
            sqrt(max(distanceSquared, 0.0001));

        float diffuse =
            max(dot(normal, lightDirection), 0.0);

        float attenuation =
            1.0 / (1.0 + 0.22 * distanceSquared);

        float rangeFade =
            1.0 - smoothstep(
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
// PROCEDURAL NOISE
// ==============================================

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
    float value = 0.0;
    float amplitude = 0.5;

    for (int i = 0; i < 4; ++i)
    {
        value += amplitude * noise(p);

        p *= 2.03;
        amplitude *= 0.5;
    }

    return value;
}


// ==============================================
// TERRAIN MATERIAL
// ==============================================

vec3 terrainColor(vec3 normal)
{
    float height = FragPosition.y;

    // Large-scale natural terrain variation.

    float variation =
        fbm(FragPosition.xz * 0.45);

    vec3 darkGrass =
        vec3(0.13, 0.26, 0.08);

    vec3 lightGrass =
        vec3(0.38, 0.49, 0.19);

    vec3 rock =
        vec3(0.43, 0.42, 0.38);

    vec3 snow =
        vec3(0.85, 0.89, 0.92);

    vec3 sand =
        vec3(0.62, 0.55, 0.36);


    // Grass variation.

    vec3 ground =
        mix(
            darkGrass,
            lightGrass,
            variation
        );


    // Mountain slope material.

    float slope =
        1.0 - normal.y;

    float rockAmount =
        smoothstep(
            0.12,
            0.55,
            slope
        );

    rockAmount =
        max(
            rockAmount,
            smoothstep(12.0, 22.0, height)
        );

    ground =
        mix(
            ground,
            rock,
            rockAmount
        );


    // Snow on mountain peaks.

    float snowAmount =
        smoothstep(
            24.0,
            33.0,
            height + variation * 2.0
        );

    ground =
        mix(
            ground,
            snow,
            snowAmount
        );


    // Sandy lake shoreline.

    vec2 lakeOffset =
        (
            FragPosition.xz -
            vec2(30.0, 16.0)
        ) / vec2(18.0, 13.0);

    float lakeDistance =
        length(lakeOffset);

    float shoreAmount =
        (
            1.0 - smoothstep(
                0.96,
                1.25,
                lakeDistance
            )
        ) *
        (
            1.0 - smoothstep(
                0.4,
                2.0,
                height
            )
        );

    ground =
        mix(
            ground,
            sand,
            shoreAmount * 0.9
        );


    // ==========================================
    // IMPROVED NATURAL SURFACE DETAIL
    // ==========================================

    // Lower frequency noise removes the obvious
    // repetitive fine pattern from the terrain.

    float broadDetail =
        noise(FragPosition.xz * 2.8);

    float mediumDetail =
        noise(FragPosition.xz * 6.5);

    float detail =
        broadDetail * 0.65 +
        mediumDetail * 0.35;


    // Apply a subtle variation to rocky slopes.

    float mountainVariation =
        noise(FragPosition.xz * 1.8);

    vec3 variedRock =
        rock *
        (0.94 + mountainVariation * 0.12);

    ground =
        mix(
            ground,
            variedRock,
            rockAmount * 0.45
        );


    // ==========================================
    // BURNT GROUND TEXTURE
    // ==========================================

    vec2 burnUV =
        FragPosition.xz / 160.0 +
        vec2(0.5);

    float burnAmount =
        texture(uBurnMap, burnUV).r;

    vec3 burntGround =
        mix(
            vec3(0.055, 0.045, 0.035),
            vec3(0.13, 0.11, 0.09),
            detail
        );

    ground =
        mix(
            ground,
            burntGround,
            burnAmount
        );


    // Subtle final variation.
    // Previously: 0.84 + detail * 0.28

    float finalVariation =
        0.96 + detail * 0.08;

    return ground * finalVariation;
}


// ==============================================
// ANIMATED WATER
// ==============================================

vec3 waterColor()
{
    vec2 p = FragPosition.xz;

    float wave1 =
        p.x * 1.5 + uTime * 1.4;

    float wave2 =
        p.y * 2.0 - uTime * 1.1;

    float wave3 =
        (p.x + p.y) * 2.5 + uTime * 0.8;

    float dx =
        0.075 * cos(wave1) +
        0.025 * cos(wave3);

    float dz =
        0.075 * cos(wave2) +
        0.025 * cos(wave3);

    vec3 normal =
        normalize(vec3(-dx, 1.0, -dz));

    vec3 viewDirection =
        normalize(uCameraPosition - FragPosition);

    vec3 lightDirection =
        normalize(uSunDirection);

    vec3 reflectedLight =
        reflect(-lightDirection, normal);


    // Sunlight reflection.

    float specular =
        pow(
            max(
                dot(viewDirection, reflectedLight),
                0.0
            ),
            90.0
        );


    // Fresnel effect.

    float fresnel =
        pow(
            1.0 - clamp(
                dot(normal, viewDirection),
                0.0,
                1.0
            ),
            4.0
        );

    vec3 deepWater =
        vec3(0.025, 0.19, 0.27);

    vec3 shallowWater =
        vec3(0.09, 0.40, 0.43);

    vec2 offset =
        (
            p - vec2(30.0, 16.0)
        ) / vec2(18.0, 13.0);

    float shore =
        smoothstep(0.55, 1.0, length(offset));

    vec3 water =
        mix(deepWater, shallowWater, shore);

    water =
        mix(water, uSkyColor, fresnel * 0.75);


    // Animated ripples.

    water +=
        vec3(
            sin(wave1 + sin(wave2)) * 0.015
        );


    // Shadows on water.

    float shadow =
        calculateShadow(normal);

    water *=
        1.0 - shadow * 0.25;

    water +=
        uSunColor *
        specular *
        0.8 *
        (1.0 - shadow);


    // Local fire illumination on water.

    water +=
        calculateFireLight(
            normal,
            vec3(0.15, 0.25, 0.30)
        );

    return water;
}


// ==============================================
// ATMOSPHERIC FOG
// ==============================================

vec3 applyFog(vec3 color)
{
    float distanceToCamera =
        length(uCameraPosition - FragPosition);

    float fogAmount =
        smoothstep(65.0, 180.0, distanceToCamera);

    return mix(
        color,
        uSkyColor,
        fogAmount * 0.90
    );
}


// ==============================================
// MAIN FRAGMENT SHADER
// ==============================================

void main()
{
    vec3 normal =
        normalize(Normal);

    vec3 baseColor =
        uColor;


    // Material 0: Standard objects
    // Material 1: Terrain
    // Material 2: Water
    // Material 3: Road


    // Water material.

    if (
        uMaterial > 1.5 &&
        uMaterial < 2.5
    )
    {
        FragColor =
            vec4(
                applyFog(waterColor()),
                1.0
            );

        return;
    }


    // Terrain material.

    if (
        uMaterial > 0.5 &&
        uMaterial < 1.5
    )
    {
        baseColor =
            terrainColor(normal);
    }


    // Road material.

    if (uMaterial > 2.5)
    {
        baseColor *=
            0.78 +
            fbm(FragPosition.xz * 5.0) * 0.36;
    }


    // Ambient illumination.

    vec3 ambient =
        baseColor * 0.38;


    // Directional sunlight.

    float diffuseStrength =
        max(
            dot(normal, normalize(uSunDirection)),
            0.0
        );

    vec3 diffuse =
        baseColor *
        diffuseStrength *
        uSunColor *
        0.85;


    // Real-time shadows.

    float shadow = 0.0;

    if (diffuseStrength > 0.001)
    {
        shadow =
            calculateShadow(normal);
    }


    // Final lighting.

    vec3 result =
        ambient +
        (1.0 - shadow) * diffuse +
        calculateFireLight(normal, baseColor);

    FragColor =
        vec4(
            applyFog(result),
            1.0
        );
}
