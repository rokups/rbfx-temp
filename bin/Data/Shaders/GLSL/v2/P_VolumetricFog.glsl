/// Fog that fills an axis-aligned box, drawn in small buffers. Needs readable depth and perspective camera.
/// AMBIENT finds the opacity of the fog and its ambient light.
/// URHO3D_LIGHT_* adds the light of one light source, with the same shadow map that lights the surfaces.
/// BLUR removes the dither pattern, COMBINE adds the fog to the scene.
/// Variance shadow maps, light ramps and light shapes are not supported.
#define URHO3D_CUSTOM_LIGHT_UNIFORMS

#include "_Config.glsl"
// Lights request normals for the surface shaders, but the quad has no normals
#undef URHO3D_VERTEX_NEED_NORMAL
#include "_Uniforms.glsl"
#include "_InternalSamplers.glsl"
#include "_VertexLayout.glsl"
#include "_VertexTransform.glsl"
#include "_VertexScreenPos.glsl"

#ifdef URHO3D_PIXEL_SHADER
    SAMPLER(3, sampler2D sAlbedo)
    SAMPLER_HIGHP(4, sampler3D sNoise)
    SAMPLER_HIGHP(9, sampler2D sDepthBuffer)
#endif

UNIFORM_BUFFER_BEGIN(6, Custom)
    UNIFORM_HIGHP(vec4 cFogCameraPos)
    /// Vectors from the camera to the center, right and top of the far plane.
    UNIFORM_HIGHP(vec4 cFarCenter)
    UNIFORM_HIGHP(vec4 cFarRight)
    UNIFORM_HIGHP(vec4 cFarUp)
    /// xy: Factors used to convert value from depth buffer to linear depth.
    /// zw: Size of a texel in the small buffers.
    UNIFORM_HIGHP(vec4 cFogParams1)
    /// xyz: Smallest corner of the box.
    /// w: Amount of light that is lost per unit at the bottom of the box.
    UNIFORM_HIGHP(vec4 cBoxMin)
    UNIFORM_HIGHP(vec4 cBoxMax)
    UNIFORM_HIGHP(vec4 cNoiseOffset)
    UNIFORM_HIGHP(vec4 cFogAmbient)

    /// Same as in the standard Light uniforms, except that there is one matrix per uniform.
    UNIFORM_HIGHP(vec4 cLightPos)
    UNIFORM_HIGHP(vec4 cLightColor)
    UNIFORM_HIGHP(vec4 cShadowCubeAdjust)
    UNIFORM_HIGHP(vec4 cShadowDepthFade)
    UNIFORM_HIGHP(vec4 cShadowSplits)
    UNIFORM_HIGHP(mat4 cLightMatrices[1])
    UNIFORM_HIGHP(mat4 cLightMatrix1)
    UNIFORM_HIGHP(mat4 cLightMatrix2)
    UNIFORM_HIGHP(mat4 cLightMatrix3)
    UNIFORM_HIGHP(vec3 cLightDir)
    UNIFORM_HIGHP(vec2 cShadowCubeUVBias)
    UNIFORM_HIGHP(vec2 cShadowIntensity)
    UNIFORM_HIGHP(vec2 cSpotAngle)
UNIFORM_BUFFER_END(6, Custom)

#include "_DirectLighting.glsl"
#include "_Shadow.glsl"

/// Position in the depth buffer.
VERTEX_OUTPUT_HIGHP(vec2 vScreenPos)
/// Position in the small buffers.
VERTEX_OUTPUT_HIGHP(vec2 vTexCoord)
/// Ray from the camera to the far plane, so position on the ray is the linear depth.
VERTEX_OUTPUT_HIGHP(vec3 vRay)

#ifdef URHO3D_VERTEX_SHADER
void main()
{
    VertexTransform vertexTransform = GetVertexTransform();
    gl_Position = WorldToClipSpace(vertexTransform.position.xyz);
    vScreenPos = GetScreenPosPreDiv(gl_Position);
    vTexCoord = GetQuadTexCoord(gl_Position);
    vRay = cFarCenter.xyz + cFarRight.xyz * (vTexCoord.x * 2.0 - 1.0) + cFarUp.xyz * (1.0 - vTexCoord.y * 2.0);
}
#endif

#ifdef URHO3D_PIXEL_SHADER
const int NUM_STEPS = 16;
/// 0 to scatter equally in all directions, up to 1 to scatter only forward.
const float ANISOTROPY = 0.3;
/// How fast the density decreases with height.
const float HEIGHT_FALLOFF = 0.08;
/// Repetitions of the noise texture per unit.
const float NOISE_SCALE = 0.35 / 8.0;

/// Linear depth of the pixel that is next to the center of the given texel of the small buffers.
float GetSceneDepth(vec2 screenPos)
{
    return cFogParams1.y / (textureLod(sDepthBuffer, screenPos + 0.5 * cGBufferInvSize, 0.0).r - cFogParams1.x);
}

#if defined(URHO3D_LIGHT_PASS) || defined(AMBIENT)

float GetSmoothDensity(float height)
{
    return cBoxMin.w * exp(-HEIGHT_FALLOFF * (height - cBoxMin.y));
}

float GetDensity(vec3 worldPos)
{
    return GetSmoothDensity(worldPos.y) * 2.0 * textureLod(sNoise, worldPos * NOISE_SCALE - cNoiseOffset.xyz, 0.0).r;
}

/// Offset of the samples. Each group of 4x4 pixels has 16 different offsets, and the blur has the same size.
float GetDither()
{
    ivec2 pos = ivec2(gl_FragCoord.xy) & 3;
    int x = pos.x ^ pos.y;
    int index = ((x & 1) << 3) | ((pos.y & 1) << 2) | (x & 2) | (pos.y >> 1);
    return (float(index) + 0.5) / 16.0;
}

#ifdef URHO3D_LIGHT_PASS
/// Cut the ray to the part that the light can reach.
void ClipToLight(vec3 ray, inout float begin, inout float end)
{
#ifndef URHO3D_LIGHT_DIRECTIONAL
    vec3 origin = cFogCameraPos.xyz - cLightPos.xyz;
    float a = dot(ray, ray);
    float b = dot(ray, origin);
    float c = dot(origin, origin) - 1.0 / (cLightPos.w * cLightPos.w);
    float discriminant = b * b - a * c;
    if (discriminant <= 0.0)
        discard;
    float root = sqrt(discriminant);
    begin = max(begin, (-b - root) / a);
    end = min(end, (-b + root) / a);
#endif

#ifdef URHO3D_LIGHT_SPOT
    // Cone for angle less than 180 degrees
    float cos2 = cSpotAngle.x * cSpotAngle.x;
    float rayDir = -dot(ray, cLightDir);
    float originDir = -dot(origin, cLightDir);
    float ca = rayDir * rayDir - cos2 * a;
    float cb = rayDir * originDir - cos2 * b;
    float cc = originDir * originDir - cos2 * dot(origin, origin);
    float coneDiscriminant = cb * cb - ca * cc;
    if (abs(ca) > 0.000001 * a && coneDiscriminant > 0.0)
    {
        float coneRoot = sqrt(coneDiscriminant);
        float t0 = (-cb - coneRoot) / ca;
        float t1 = (-cb + coneRoot) / ca;
        float nearHit = min(t0, t1);
        float farHit = max(t0, t1);
        if (ca < 0.0)
        {
            // The ray goes through the cone, or through its mirror image behind the light
            if (originDir + rayDir * 0.5 * (nearHit + farHit) <= 0.0)
                discard;
            begin = max(begin, nearHit);
            end = min(end, farHit);
        }
        else if (rayDir > 0.0)
            begin = max(begin, farHit);
        else
            end = min(end, nearHit);
    }
    else if (coneDiscriminant <= 0.0 && ca < 0.0)
        discard;
#endif
}

vec3 GetScatteredLight(vec3 worldPos, vec3 viewDir, float depth)
{
    vec4 lightVec = NormalizeLightVector(GetLightVector(worldPos));
    float attenuation = GetLightDistanceAttenuation(lightVec.w);

#ifdef URHO3D_HAS_SHADOW
    #if defined(URHO3D_LIGHT_POINT)
        vec4 shadowPos = PointShadowCoordToUV(worldPos - cLightPos.xyz);
    #elif defined(URHO3D_LIGHT_SPOT)
        vec4 shadowPos = vec4(worldPos, 1.0) * cLightMatrices[0];
    #else
        vec4 shadowPos;
        if (depth < cShadowSplits.x)
            shadowPos = vec4(worldPos, 1.0) * cLightMatrices[0];
        else if (depth < cShadowSplits.y)
            shadowPos = vec4(worldPos, 1.0) * cLightMatrix1;
        else if (depth < cShadowSplits.z)
            shadowPos = vec4(worldPos, 1.0) * cLightMatrix2;
        else
            shadowPos = vec4(worldPos, 1.0) * cLightMatrix3;
    #endif
    // Many samples along the ray replace the filter of the shadow
    float shadow = textureLod(sShadowMap, shadowPos.xyz / shadowPos.w, 0.0);
    attenuation *= FadeShadow(mix(cShadowIntensity.y, 1.0, shadow), depth);
#endif

    // Henyey-Greenstein phase function, normalized to 1 for equal scattering
    float g = ANISOTROPY;
    float phase = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * dot(viewDir, lightVec.xyz), 1.5);
    return GetLightColor(lightVec.xyz) * attenuation * phase;
}
#endif

/// Return light that reaches the camera from the given part of the ray, without noise.
float GetSmoothTransmittance(vec3 ray, float begin, float end)
{
    float rayLength = (end - begin) * length(ray);
    float k = HEIGHT_FALLOFF * ray.y * (end - begin);
    float average = abs(k) < 0.001 ? 1.0 : (1.0 - exp(-k)) / k;
    return exp(-GetSmoothDensity(cFogCameraPos.y + ray.y * begin) * average * rayLength);
}

void main()
{
    vec3 cameraPos = cFogCameraPos.xyz;
    vec3 ray = vRay;

    vec3 toMin = (cBoxMin.xyz - cameraPos) / ray;
    vec3 toMax = (cBoxMax.xyz - cameraPos) / ray;
    vec3 enter = min(toMin, toMax);
    vec3 leave = max(toMin, toMax);
    float begin = max(max(enter.x, enter.y), max(enter.z, 0.0));
    float end = min(min(min(leave.x, leave.y), leave.z), GetSceneDepth(vScreenPos));

    float transmittance = 1.0;
#ifdef URHO3D_LIGHT_PASS
    float fogBegin = begin;
    ClipToLight(ray, begin, end);
    if (begin >= end)
        discard;
    transmittance = GetSmoothTransmittance(ray, fogBegin, begin);
#endif

    float stepDepth = max(end - begin, 0.0) / float(NUM_STEPS);
    float stepLength = stepDepth * length(ray);
    float dither = GetDither();
    vec3 viewDir = normalize(ray);

    vec3 scatteredLight = vec3(0.0, 0.0, 0.0);
    for (int i = 0; i < NUM_STEPS; ++i)
    {
        float depth = begin + (float(i) + dither) * stepDepth;
        vec3 worldPos = cameraPos + ray * depth;
        float stepTransmittance = exp(-GetDensity(worldPos) * stepLength);
    #ifdef URHO3D_LIGHT_PASS
        scatteredLight += transmittance * (1.0 - stepTransmittance) * GetScatteredLight(worldPos, viewDir, depth);
    #endif
        transmittance *= stepTransmittance;
    }

#ifdef URHO3D_LIGHT_PASS
    gl_FragColor = vec4(scatteredLight, 0.0);
#else
    gl_FragColor = vec4(cFogAmbient.rgb, 1.0) * (1.0 - transmittance);
#endif
}

#else

/// Weight of a texel of the small buffers. Texels of other surfaces must not leak over the edges.
float GetWeight(vec2 offset, float sceneDepth)
{
    float depth = GetSceneDepth(vScreenPos + offset);
    return 1.0 / (0.02 + abs(depth - sceneDepth) / sceneDepth);
}

void main()
{
    vec2 texelSize = cFogParams1.zw;
    vec4 fog = vec4(0.0, 0.0, 0.0, 0.0);
    float totalWeight = 0.0;

#ifdef BLUR
    float sceneDepth = GetSceneDepth(vScreenPos);
    for (int y = -2; y < 2; ++y)
    {
        for (int x = -2; x < 2; ++x)
        {
            vec2 offset = vec2(float(x), float(y)) * texelSize;
            float weight = GetWeight(offset, sceneDepth);
            fog += weight * textureLod(sAlbedo, vTexCoord + offset, 0.0);
            totalWeight += weight;
        }
    }
    gl_FragColor = fog / totalWeight;
#else
    float sceneDepth = cFogParams1.y / (textureLod(sDepthBuffer, vScreenPos, 0.0).r - cFogParams1.x);
    // The blur is centered between texels, so its result is half a texel away
    vec2 texelPos = vTexCoord / texelSize;
    vec2 base = floor(texelPos);
    vec2 fraction = texelPos - base;
    for (int i = 0; i < 4; ++i)
    {
        vec2 corner = vec2(float(i & 1), float(i >> 1));
        vec2 offset = (base + corner + 0.5) * texelSize - vTexCoord;
        vec2 bilinear = mix(1.0 - fraction, fraction, corner);
        float weight = GetWeight(offset, sceneDepth) * (bilinear.x * bilinear.y + 0.0001);
        fog += weight * textureLod(sAlbedo, vTexCoord + offset, 0.0);
        totalWeight += weight;
    }
    fog /= totalWeight;
    // Small noise removes the bands of the 8-bit output
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    gl_FragColor = vec4(fog.rgb * (1.0 + (noise - 0.5) * 0.03), fog.a);
#endif
}
#endif
#endif
