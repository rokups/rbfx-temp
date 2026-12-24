/// Screen-space light shafts.
/// MASK finds the sky around the sun, BLUR smears it away from the sun, COMBINE adds the result to the scene.
#include "_Config.glsl"
#include "_Uniforms.glsl"
#include "_VertexLayout.glsl"
#include "_VertexTransform.glsl"
#include "_VertexScreenPos.glsl"
#include "_DefaultSamplers.glsl"

/// Position in the depth buffer.
VERTEX_OUTPUT_HIGHP(vec2 vScreenPos)
/// Position in the small buffers.
VERTEX_OUTPUT_HIGHP(vec2 vTexCoord)
VERTEX_OUTPUT_HIGHP(vec2 vSunTexCoord)

UNIFORM_BUFFER_BEGIN(6, Custom)
    /// xy: Sun position in clip space.
    /// z: Viewport aspect ratio.
    /// w: Size of the glow around the sun relative to viewport height.
    UNIFORM_HIGHP(vec4 cSunParams)
    /// Ray color in current color space.
    UNIFORM_HIGHP(vec3 cRayColor)
    /// Distance between samples of the blur, as logarithm of the distance to the sun.
    UNIFORM_HIGHP(float cRayStep)
UNIFORM_BUFFER_END(6, Custom)

#ifdef URHO3D_VERTEX_SHADER
void main()
{
    VertexTransform vertexTransform = GetVertexTransform();
    gl_Position = WorldToClipSpace(vertexTransform.position.xyz);
    vScreenPos = GetScreenPosPreDiv(gl_Position);
    vTexCoord = GetQuadTexCoord(gl_Position);
    vSunTexCoord = GetQuadTexCoord(vec4(cSunParams.xy, 0.0, 1.0));
}
#endif

#ifdef URHO3D_PIXEL_SHADER
const int NUM_BLUR_SAMPLES = 8;
const float BRIGHTNESS = 1.6;

float IsSky(vec2 offset)
{
    return step(0.99999, textureLod(sDepthBuffer, vScreenPos + offset * cGBufferInvSize, 0.0).r);
}

void main()
{
#if defined(MASK)
    float sky = 0.25 * (IsSky(vec2(-1.0, -1.0)) + IsSky(vec2(1.0, -1.0)) + IsSky(vec2(-1.0, 1.0)) + IsSky(vec2(1.0, 1.0)));
    vec2 offset = (vSunTexCoord - vTexCoord) * vec2(cSunParams.z, 1.0) / cSunParams.w;
    gl_FragColor = vec4(sky / (1.0 + dot(offset, offset)), 0.0, 0.0, 0.0);
#elif defined(BLUR)
    vec2 fromSun = vTexCoord - vSunTexCoord;
    float light = 0.0;
    float totalWeight = 0.0;
    for (int i = 0; i < NUM_BLUR_SAMPLES; ++i)
    {
        // Exponential steps, so that consecutive blurs combine without gaps
        float ratio = exp(-cRayStep * float(i));
        light += ratio * textureLod(sAlbedo, vSunTexCoord + fromSun * ratio, 0.0).r;
        totalWeight += ratio;
    }
    gl_FragColor = vec4(light / totalWeight, 0.0, 0.0, 0.0);
#else
    float light = textureLod(sAlbedo, vTexCoord, 0.0).r;
    // Small noise removes the bands of the 8-bit output
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    gl_FragColor = vec4(cRayColor * BRIGHTNESS * light * (1.0 + (noise - 0.5) * 0.03), 0.0);
#endif
}
#endif
