/// _Material_Pixel_Evaluate.glsl
/// Don't include!

#ifdef URHO3D_IS_LIT

#ifdef URHO3D_AMBIENT_PASS
    /// Calculate ambient lighting.
    half3 CalculateAmbientLighting(SurfaceData surfaceData)
    {
    #ifdef URHO3D_PHYSICAL_MATERIAL

        #ifdef URHO3D_BLEND_REFLECTIONS
            half3 linearReflectionColor0 = surfaceData.reflectionColor[0].rgb;
            half3 linearReflectionColor1 = surfaceData.reflectionColor[1].rgb;

            half3 linearReflectionColor = mix(
                linearReflectionColor0, linearReflectionColor1, cReflectionBlendFactor);
        #else
            half3 linearReflectionColor = surfaceData.reflectionColor[0].rgb;
        #endif

        half NoV = abs(dot(surfaceData.normal, surfaceData.eyeVec)) + 1e-5;
        half3 diffuseAndSpecularColor = Indirect_PBR(
            surfaceData.ambientLighting, linearReflectionColor,
            surfaceData.albedo.rgb, surfaceData.specular,
            surfaceData.roughness, NoV);

    #elif defined(URHO3D_REFLECTION_MAPPING)

        #ifdef URHO3D_BLEND_REFLECTIONS
            half3 linearReflectionColor = mix(
                surfaceData.reflectionColor[0].rgb, surfaceData.reflectionColor[1].rgb, cReflectionBlendFactor);
        #else
            half3 linearReflectionColor = surfaceData.reflectionColor[0].rgb;
        #endif

        half3 diffuseAndSpecularColor = Indirect_SimpleReflection(
            surfaceData.ambientLighting, linearReflectionColor, surfaceData.albedo.rgb, surfaceData.reflectionTint);

    #else

        half3 diffuseAndSpecularColor = Indirect_Simple(surfaceData.ambientLighting, surfaceData.albedo.rgb);

    #endif
        return diffuseAndSpecularColor * surfaceData.occlusion + surfaceData.emission;
    }
#endif

#if defined(URHO3D_LIGHT_PASS) || defined(URHO3D_CLUSTERED_LIGHTS)
    /// Evaluate BRDF for one light. Light attenuation is not applied.
    half3 EvaluateDirectLight(SurfaceData surfaceData, half3 lightColor, half3 lightVec, half specularIntensity)
    {
    #if defined(URHO3D_PHYSICAL_MATERIAL) || URHO3D_SPECULAR > 0
        half3 halfVec = normalize(surfaceData.eyeVec + lightVec);
    #endif

    #if defined(URHO3D_SURFACE_VOLUMETRIC)
        return Direct_Volumetric(lightColor, surfaceData.albedo.rgb);
    #elif defined(URHO3D_PHYSICAL_MATERIAL)
        return Direct_PBR(lightColor, surfaceData.albedo.rgb,
            surfaceData.specular, surfaceData.roughness,
            lightVec, surfaceData.normal, surfaceData.eyeVec, halfVec);
    #elif URHO3D_SPECULAR > 0
        return Direct_SimpleSpecular(lightColor,
            surfaceData.albedo.rgb, surfaceData.specular,
            lightVec, surfaceData.normal, halfVec,
            RoughnessToSpecularPower(surfaceData.roughness), specularIntensity);
    #else
        return Direct_Simple(lightColor,
            surfaceData.albedo.rgb, lightVec, surfaceData.normal);
    #endif
    }
#endif

#ifdef URHO3D_LIGHT_PASS
    /// Return pixel lighting data for forward rendering.
    DirectLightData GetForwardDirectLightData()
    {
        DirectLightData result;
        result.lightVec = NormalizeLightVector(vLightVec);
    #ifdef URHO3D_LIGHT_CUSTOM_SHAPE
        result.lightColor = GetLightColorFromShape(vShapePos);
    #else
        result.lightColor = GetLightColor(result.lightVec.xyz);
    #endif
    #ifdef URHO3D_HAS_SHADOW
        vec4 shadowUV = ShadowCoordToUV(vShadowPos, vWorldDepth);
        result.shadow = FadeShadow(SampleShadowFiltered(shadowUV), vWorldDepth);
    #endif
        return result;
    }

    /// Calculate lighting from per-pixel light source.
    half3 CalculateDirectLighting(SurfaceData surfaceData)
    {
        DirectLightData lightData = GetForwardDirectLightData();
        half3 lightColor = EvaluateDirectLight(
            surfaceData, lightData.lightColor, lightData.lightVec.xyz, cLightColor.a);
        return lightColor * GetDirectLightAttenuation(lightData);
    }
#endif

#ifdef URHO3D_CLUSTERED_LIGHTS
    /// Calculate lighting from all lights of the cluster of the pixel.
    half3 CalculateClusteredLighting(SurfaceData surfaceData)
    {
        ivec2 texel = GetClusterTexel(vWorldPos);
        half3 result = vec3(0.0);
        // For cookies. Derivatives are not valid in the light loop.
        highp vec3 dpdx = dFdx(vWorldPos);
        highp vec3 dpdy = dFdy(vWorldPos);
        for (int slot = 0; slot < 64; ++slot)
        {
            int index = GetClusterLight(texel, slot);
            if (index < 0)
                break;

            half3 color;
            half3 lightVec;
            half specularIntensity;
            half attenuation;
            GetClusterLightData(index, vWorldPos, dpdx, dpdy, color, lightVec, specularIntensity, attenuation);
            result += EvaluateDirectLight(surfaceData, color, lightVec, specularIntensity) * attenuation;
        }
        return result;
    }
#endif

/// Return color with applied lighting, but without fog.
/// Fills all channels of geometry buffer except destination color.
half3 GetSurfaceColor(SurfaceData surfaceData)
{
#ifdef URHO3D_AMBIENT_PASS
    half3 surfaceColor = CalculateAmbientLighting(surfaceData);
#else
    half3 surfaceColor = vec3(0.0);
#endif

#ifdef URHO3D_GBUFFER_PASS
    gl_FragData[1] = vec4(surfaceData.fogFactor * surfaceData.albedo.rgb, 0.0);
    gl_FragData[2] = vec4(surfaceData.fogFactor * surfaceData.specular, surfaceData.roughness);
    gl_FragData[3] = vec4(surfaceData.normal * 0.5 + 0.5, 0.0);
#elif defined(URHO3D_LIGHT_PASS)
    surfaceColor += CalculateDirectLighting(surfaceData);
#endif
#ifdef URHO3D_CLUSTERED_LIGHTS
    // Negative lights must not make the color negative
    surfaceColor = max(surfaceColor + CalculateClusteredLighting(surfaceData), vec3(0.0));
#endif
    return surfaceColor;
}

#else // URHO3D_IS_LIT

/// Return color with optionally applied reflection, but without fog.
half3 GetSurfaceColor(SurfaceData surfaceData)
{
    half3 surfaceColor = surfaceData.albedo.rgb;
#ifdef URHO3D_REFLECTION_MAPPING
    surfaceColor += GammaToLightSpace(surfaceData.reflectionTint * surfaceData.reflectionColor.rgb);
#endif

#ifdef URHO3D_GBUFFER_PASS
    gl_FragData[1] = vec4(0.0, 0.0, 0.0, 0.0);
    gl_FragData[2] = vec4(0.0, 0.0, 0.0, 0.0);
    gl_FragData[3] = vec4(0.5, 0.5, 0.5, 0.0);
#endif

    return surfaceColor;
}

#endif // URHO3D_IS_LIT
