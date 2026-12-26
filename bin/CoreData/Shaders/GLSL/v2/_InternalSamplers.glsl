#ifndef _INTERNAL_SAMPLERS_GLSL_
#define _INTERNAL_SAMPLERS_GLSL_

#ifndef _CONFIG_GLSL_
    #error Include _Config.glsl before _InternalSamplers.glsl
#endif

#ifdef URHO3D_PIXEL_SHADER

SAMPLER(0, sampler2D sLightRamp)
#ifndef URHO3D_LIGHT_POINT
    SAMPLER(1, sampler2D sLightShape)
#else
    SAMPLER(1, samplerCube sLightShape)
#endif
#if defined(URHO3D_VARIANCE_SHADOW_MAP)
    SAMPLER_HIGHP(2, sampler2D sShadowMap)
#else
    SAMPLER_HIGHP(2, sampler2DShadow sShadowMap)
#endif

#if defined(URHO3D_CLUSTERED_LIGHTS) || defined(URHO3D_CLUSTERED_DECALS)
    SAMPLER_HIGHP(11, sampler2D sClusterLights)
    SAMPLER_HIGHP(12, sampler2D sClusterIndices)
#endif
#if defined(URHO3D_CLUSTERED_DECALS) && !defined(NODECALS)
    SAMPLER_HIGHP(15, sampler2DArray sClusterDecalTextures)
#endif
#ifdef URHO3D_CLUSTERED_LIGHTS
    SAMPLER_HIGHP(14, sampler2DArray sClusterLightTextures)
    #ifdef URHO3D_CLUSTERED_SHADOWS
        SAMPLER_HIGHP(13, sampler2DShadow sClusterShadowMap)
    #endif
#endif

#endif // URHO3D_PIXEL_SHADER
#endif // _INTERNAL_SAMPLERS_GLSL_
