#ifndef _DIRECT_LIGHTING_GLSL_
#define _DIRECT_LIGHTING_GLSL_

#ifndef _UNIFORMS_GLSL_
    #error Include _Uniforms.glsl before _DirectLighting.glsl
#endif

#ifdef URHO3D_LIGHT_PASS

/// Return light vector normalized to light range.
#ifdef URHO3D_LIGHT_DIRECTIONAL
    #define GetLightVector(worldPos) cLightDir
#else
    #define GetLightVector(worldPos) ((cLightPos.xyz - (worldPos)) * cLightPos.w)
#endif

#ifdef URHO3D_PIXEL_SHADER
    /// Pixel light input independent of surface.
    struct DirectLightData
    {
        /// Light color, with optional shape texture applied.
        half3 lightColor;
        /// Normalized light vector. w component is normalized distance to light.
        half4 lightVec;
    #ifdef URHO3D_HAS_SHADOW
        /// Shadow factor. 0 is fully shadowed.
        fixed shadow;
    #endif
    };

    /// Normalize light vector, return normalized vector and distance
    #ifdef URHO3D_LIGHT_DIRECTIONAL
        #define NormalizeLightVector(lightVec) vec4(lightVec, 0.0)
    #else
        half4 NormalizeLightVector(half3 lightVec)
        {
            half lightDist = max(0.001, length(lightVec));
            return vec4(lightVec / lightDist, lightDist);
        }
    #endif

    /// Return light ramp value.
    #ifdef URHO3D_LIGHT_DIRECTIONAL
        #define GetLightDistanceAttenuation(normalizedDistance) 1.0
    #elif defined(URHO3D_LIGHT_CUSTOM_RAMP)
        #define GetLightDistanceAttenuation(normalizedDistance) texture(sLightRamp, vec2((normalizedDistance), 0.0)).r
    #else
        half GetLightDistanceAttenuation(half normalizedDistance)
        {
            half invDistance = max(0.0, 1.0 - normalizedDistance);
            return invDistance * invDistance;
        }
    #endif

    /// Return light color at given direction.
    #ifdef URHO3D_LIGHT_CUSTOM_SHAPE
        #ifdef URHO3D_LIGHT_GRAYSCALE_SHAPE
            #define LIGHT_SHAPE_CHANNELS rrr
        #else
            #define LIGHT_SHAPE_CHANNELS rgb
        #endif

        #if defined(URHO3D_LIGHT_SPOT)
            half3 GetLightColorFromShape(vec4 shapePos)
            {
                vec2 c = vec2(0.0, shapePos.w);
                bvec3 binEnough = greaterThanEqual(shapePos.xyw, c.xxx);
                bvec2 smallEnough = lessThanEqual(shapePos.xy, c.yy);
                return all(binEnough) && all(smallEnough)
                    ? textureProj(sLightShape, shapePos).LIGHT_SHAPE_CHANNELS * cLightColor.rgb
                    : vec3(0.0, 0.0, 0.0);
            }
        #elif defined(URHO3D_LIGHT_POINT)
            half3 GetLightColorFromShape(vec4 shapePos)
            {
                return texture(sLightShape, shapePos.xyz).LIGHT_SHAPE_CHANNELS * cLightColor.rgb;
            }
        #elif defined(URHO3D_LIGHT_DIRECTIONALPOINT)
            #define GetLightColorFromShape(shapePos) (cLightColor.rgb)
        #endif
    #else
        #ifdef URHO3D_LIGHT_SPOT
            #define GetLightColor(lightVec) \
                (cLightColor.rgb * clamp((dot(lightVec, cLightDir) - cSpotAngle.x) * cSpotAngle.y, 0.0, 1.0))
        #else
            #define GetLightColor(lightVec) (cLightColor.rgb)
        #endif
    #endif

    /// Calculate light attenuation. Includes shadow and distance attenuation.
    half GetDirectLightAttenuation(DirectLightData lightData)
    {
        half attenuation = GetLightDistanceAttenuation(lightData.lightVec.w);
    #ifdef URHO3D_HAS_SHADOW
        attenuation *= lightData.shadow;
    #endif
        return attenuation;
    }

#endif // URHO3D_PIXEL_SHADER
#endif // URHO3D_LIGHT_PASS

#if defined(URHO3D_CLUSTERED_LIGHTS) && defined(URHO3D_PIXEL_SHADER)

    /// Return the first texel of the light list of the cluster.
    /// The grid is 16x8 tiles and 24 depth slices, with 16 texels (64 light slots) per cluster.
    ivec2 GetClusterTexel(highp vec3 worldPos)
    {
        highp vec4 p = vec4(worldPos, 1.0) * cClusterMatrix;
        ivec2 tile = clamp(ivec2(floor(p.xy / p.w)), ivec2(0, 0), ivec2(15, 7));
        highp float t = cClusterDepth.z > 0.5 ? p.z : log2(max(p.z, 1e-6));
        int slice = int(clamp(floor(t * cClusterDepth.x + cClusterDepth.y), 0.0, 23.0));
        return ivec2(tile.x * 16, slice * 8 + tile.y);
    }

    /// Return the light index in the slot of the cluster, or -1 at the end of the list.
    int GetClusterLight(ivec2 texel, int slot)
    {
        highp vec4 data = texelFetch(sClusterIndices, texel + ivec2(slot / 4, 0), 0);
        return int(data[slot % 4] * 255.0 + 0.5) - 1;
    }

    /// Return data of point or spot light. Point lights have cutoff -2 and inverse cutoff 1.
    /// Attenuation is the same as in the additive light pass without custom ramp and shape.
    void GetClusterLightData(int index, highp vec3 worldPos,
        out half3 color, out half3 lightVec, out half specularIntensity, out half attenuation)
    {
        highp vec4 positionData = texelFetch(sClusterLights, ivec2(0, index), 0);
        half4 colorData = texelFetch(sClusterLights, ivec2(1, index), 0);
        half4 directionData = texelFetch(sClusterLights, ivec2(2, index), 0);
        half inverseCutoff = texelFetch(sClusterLights, ivec2(3, index), 0).x;

        highp vec3 delta = (positionData.xyz - worldPos) * positionData.w;
        half3 scaledDelta = delta;
        half lightDist = max(0.001, length(scaledDelta));
        half invDistance = max(0.0, 1.0 - lightDist);

        lightVec = scaledDelta / lightDist;
        color = colorData.rgb * clamp((dot(lightVec, directionData.xyz) - directionData.w) * inverseCutoff, 0.0, 1.0);
        specularIntensity = colorData.a;
        attenuation = invDistance * invDistance;
    }

#endif // URHO3D_CLUSTERED_LIGHTS && URHO3D_PIXEL_SHADER

#endif // _DIRECT_LIGHTING_GLSL_
