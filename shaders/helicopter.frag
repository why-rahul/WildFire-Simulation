#version 330 core

in vec3 FragPosition;
in vec3 Normal;
in vec2 TexCoord;
in vec4 VertexColor;

out vec4 FragColor;

uniform sampler2D uTexture;
uniform sampler2D uShadowMap;

uniform bool uHasTexture;
uniform bool uGlass;
uniform bool uShadowsEnabled;
uniform bool uSoftShadows;

uniform vec4 uBaseColor;
uniform vec3 uEmission;

uniform vec3 uCameraPosition;
uniform vec3 uSunDirection;
uniform vec3 uSunColor;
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

    vec3 p = lightPosition.xyz / lightPosition.w;

    p = p * 0.5 + 0.5;

    if (any(lessThan(p, vec3(0.0))) ||
        any(greaterThan(p, vec3(1.0))))
    {
        return 0.0;
    }

    float bias = max(
        0.0015 * (
            1.0 - max(
                dot(normal, normalize(uSunDirection)),
                0.0
            )
        ),
        0.0005
    );

    if (!uSoftShadows)
    {
        float depth = texture(uShadowMap, p.xy).r;

        return p.z - bias > depth ? 1.0 : 0.0;
    }

    vec2 texel =
        1.0 / vec2(textureSize(uShadowMap, 0));

    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float depth = texture(
                uShadowMap,
                p.xy + vec2(x, y) * texel
            ).r;

            shadow += p.z - bias > depth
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
    vec3 result = vec3(0.0);

    int count = clamp(
        uFireCount, 0, MAX_FIRE_LIGHTS
    );

    for (int i = 0; i < count; ++i)
    {
        vec3 difference =
            uFirePositions[i] - FragPosition;

        float distanceSquared =
            dot(difference, difference);

        if (distanceSquared > 144.0)
            continue;

        vec3 direction =
            difference /
            sqrt(max(distanceSquared, 0.0001));

        float diffuse =
            max(dot(normal, direction), 0.0);

        float attenuation =
            1.0 / (1.0 + 0.22 * distanceSquared);

        float fade =
            1.0 - smoothstep(
                64.0, 144.0, distanceSquared
            );

        result +=
            baseColor *
            vec3(1.0, 0.34, 0.055) *
            uFirePowers[i] *
            attenuation *
            fade *
            (0.12 + diffuse);
    }

    return result;
}


// ==============================================
// ATMOSPHERIC FOG
// ==============================================

vec3 applyFog(vec3 color)
{
    float distanceToCamera =
        length(uCameraPosition - FragPosition);

    float fog = smoothstep(
        65.0, 180.0, distanceToCamera
    );

    return mix(color, uSkyColor, fog * 0.90);
}


// ==============================================
// TRANSPARENT GLASS
// ==============================================

vec4 renderGlass(
    vec3 normal,
    vec3 viewDirection,
    vec3 lightDirection)
{
    float fresnel = pow(
        1.0 - clamp(
            abs(dot(normal, viewDirection)),
            0.0, 1.0
        ),
        4.0
    );

    vec3 reflected =
        reflect(-lightDirection, normal);

    float specular = pow(
        max(dot(viewDirection, reflected), 0.0),
        96.0
    );

    vec3 color = mix(
        vec3(0.30, 0.53, 0.62),
        uSkyColor,
        fresnel * 0.75
    );

    color += uSunColor * specular * 0.65;

    color += calculateFireLight(
        normal,
        vec3(0.25)
    ) * 0.5;

    float opacity =
        0.12 +
        fresnel * 0.35 +
        specular * 0.20;

    return vec4(
        applyFog(clamp(color, 0.0, 1.0)),
        clamp(opacity, 0.12, 0.70)
    );
}


// ==============================================
// MAIN SHADER
// ==============================================

void main()
{
    vec3 normal = normalize(Normal);

    if (!gl_FrontFacing)
        normal = -normal;

    vec3 viewDirection =
        normalize(uCameraPosition - FragPosition);

    vec3 lightDirection =
        normalize(uSunDirection);

    if (uGlass)
    {
        FragColor = renderGlass(
            normal,
            viewDirection,
            lightDirection
        );

        return;
    }

    vec4 baseColor =
        uBaseColor * VertexColor;

    if (uHasTexture)
    {
        baseColor *= texture(
            uTexture, TexCoord
        );
    }

    vec3 ambient =
        baseColor.rgb * 0.30;

    float diffuseStrength =
        max(dot(normal, lightDirection), 0.0);

    vec3 diffuse =
        baseColor.rgb *
        uSunColor *
        diffuseStrength *
        0.85;

    vec3 halfway =
        normalize(lightDirection + viewDirection);

    float specularStrength = pow(
        max(dot(normal, halfway), 0.0),
        48.0
    );

    vec3 specular =
        uSunColor *
        specularStrength *
        0.18 *
        diffuseStrength;

    float shadow = 0.0;

    if (diffuseStrength > 0.001)
        shadow = calculateShadow(normal);

    vec3 result =
        ambient +
        (1.0 - shadow) * (diffuse + specular) +
        calculateFireLight(normal, baseColor.rgb) +
        uEmission;

    result = pow(
        max(result, vec3(0.0)),
        vec3(1.0 / 2.2)
    );

    FragColor = vec4(
        applyFog(clamp(result, 0.0, 1.0)),
        1.0
    );
}