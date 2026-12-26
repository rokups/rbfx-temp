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

#if (defined(URHO3D_CLUSTERED_LIGHTS) || defined(URHO3D_CLUSTERED_DECALS)) && defined(URHO3D_PIXEL_SHADER)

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

    /// Return the light or decal index in the slot of the cluster, or -1 at the end of the list.
    int GetClusterLight(ivec2 texel, int slot)
    {
        highp vec4 data = texelFetch(sClusterIndices, texel + ivec2(slot / 4, 0), 0);
        return int(data[slot % 4] * 255.0 + 0.5) - 1;
    }

#endif // (URHO3D_CLUSTERED_LIGHTS || URHO3D_CLUSTERED_DECALS) && URHO3D_PIXEL_SHADER

#if defined(URHO3D_CLUSTERED_LIGHTS) && defined(URHO3D_PIXEL_SHADER)

#ifdef URHO3D_CLUSTERED_SHADOWS
    /// Return the shadow factor of point or spot light. Texels 4-7 hold the shadow parameters.
    half GetClusterLightShadow(int index, highp vec3 worldPos, highp vec3 lightPos, half shadowType, half intensity)
    {
        highp vec4 data0 = texelFetch(sClusterLights, ivec2(4, index), 0);
        highp vec4 data1 = texelFetch(sClusterLights, ivec2(5, index), 0);
        highp vec3 shadowUV;
        if (shadowType > 1.5)
        {
            // Point light, the same as PointShadowCoordToUV
            shadowUV = DirectionToUV(worldPos - lightPos, data1.xy);
            shadowUV.xy = shadowUV.xy * data0.xy + data0.zw;
            shadowUV.z = data1.z + data1.w * shadowUV.z;
        }
        else
        {
            // Spot light, the same as worldPos * cLightMatrices[0]
            highp vec4 data2 = texelFetch(sClusterLights, ivec2(6, index), 0);
            highp vec4 data3 = texelFetch(sClusterLights, ivec2(7, index), 0);
            highp vec4 pos = vec4(worldPos, 1.0);
            highp vec4 coord = vec4(dot(pos, data0), dot(pos, data1), dot(pos, data2), dot(pos, data3));
            // Behind the light the attenuation is 0 already
            if (coord.w <= 0.0)
                return 1.0;
            shadowUV = coord.xyz / coord.w;
        }
        // Explicit LOD: implicit derivatives are not valid in the light loop
        return intensity + (1.0 - intensity) * textureLod(sClusterShadowMap, shadowUV, 0.0);
    }
#endif

    /// Return data of point or spot light. Point lights have cutoff -2 and inverse cutoff 1.
    /// Ramp and cookie are layers of sClusterLightTextures. dpdx and dpdy are derivatives of worldPos.
    /// Attenuation and color are the same as in the additive light pass.
    void GetClusterLightData(int index, highp vec3 worldPos, highp vec3 dpdx, highp vec3 dpdy,
        out half3 color, out half3 lightVec, out half specularIntensity, out half attenuation)
    {
        highp vec4 positionData = texelFetch(sClusterLights, ivec2(0, index), 0);
        half4 colorData = texelFetch(sClusterLights, ivec2(1, index), 0);
        half4 directionData = texelFetch(sClusterLights, ivec2(2, index), 0);
        half4 extraData = texelFetch(sClusterLights, ivec2(3, index), 0);

        specularIntensity = colorData.a;
        // Directional light
        if (positionData.w == 0.0)
        {
            color = colorData.rgb;
            lightVec = directionData.xyz;
            attenuation = 1.0;
            return;
        }

        highp vec3 delta = (positionData.xyz - worldPos) * positionData.w;
        half3 scaledDelta = delta;
        half lightDist = max(0.001, length(scaledDelta));
        half invDistance = max(0.0, 1.0 - lightDist);

        lightVec = scaledDelta / lightDist;
        // Explicit LOD and gradients: implicit derivatives are not valid in the light loop
        if (extraData.x < 0.0)
        {
            // Cookie, the same as GetLightColorFromShape
            highp vec3 axisX = texelFetch(sClusterLights, ivec2(8, index), 0).xyz;
            highp vec3 axisY = texelFetch(sClusterLights, ivec2(9, index), 0).xyz;
            highp vec3 p = worldPos - positionData.xyz;
            highp float w = -dot(directionData.xyz, p);
            color = vec3(0.0);
            if (w > 0.0)
            {
                highp vec2 c = vec2(dot(axisX, p), dot(axisY, p)) / w;
                if (all(lessThanEqual(abs(c), vec2(0.5))))
                {
                    highp vec2 gradX =
                        (vec2(dot(axisX, dpdx), dot(axisY, dpdx)) + c * dot(directionData.xyz, dpdx)) / w;
                    highp vec2 gradY =
                        (vec2(dot(axisX, dpdy), dot(axisY, dpdy)) + c * dot(directionData.xyz, dpdy)) / w;
                    highp vec3 uv = vec3(c + 0.5, -extraData.x - 1.0);
                    color = colorData.rgb * textureGrad(sClusterLightTextures, uv, gradX, gradY).rgb;
                }
            }
        }
        else
            color = colorData.rgb * clamp((dot(lightVec, directionData.xyz) - directionData.w) * extraData.x, 0.0, 1.0);

        if (extraData.w > 0.5)
        {
            attenuation = lightDist < 1.0
                ? textureLod(sClusterLightTextures, vec3(lightDist, 0.0, extraData.w - 1.0), 0.0).r : 0.0;
        }
        else
            attenuation = invDistance * invDistance;
    #ifdef URHO3D_CLUSTERED_SHADOWS
        if (extraData.y > 0.5)
            attenuation *= GetClusterLightShadow(index, worldPos, positionData.xyz, extraData.y, extraData.z);
    #endif
    }

#endif // URHO3D_CLUSTERED_LIGHTS && URHO3D_PIXEL_SHADER

#endif // _DIRECT_LIGHTING_GLSL_
