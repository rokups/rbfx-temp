// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#ifdef URHO3D_SHADER_TRANSLATOR

    #include "../CommonUtils.h"

    #include <Urho3D/IO/FileSystem.h>
    #include <Urho3D/Resource/ResourceCache.h>
    #include <Urho3D/Shader/ShaderTranslator.h>

namespace
{

/// Append the shader file with resolved includes. Shader resource cannot load without Graphics.
void AppendSource(ea::string& code, ResourceCache* cache, const ea::string& fileName)
{
    const AbstractFilePtr file = cache->GetFile(fileName);
    REQUIRE(file);

    while (!file->IsEof())
    {
        const ea::string line = file->ReadLine();
        if (line.starts_with("#include"))
            AppendSource(code, cache, GetPath(fileName) + line.substr(9).replaced("\"", "").trimmed());
        else
            code += line + "\n";
    }
}

} // namespace

TEST_CASE("Lit shader with clustered lighting translates for all target languages", "[ClusteredShader]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    ea::string shaderCode;
    AppendSource(shaderCode, context->GetSubsystem<ResourceCache>(), "Shaders/GLSL/v2/M_Default.glsl");

    const ea::string commonDefines =
        "URHO3D_VERTEX_HAS_NORMAL URHO3D_VERTEX_NORMAL_AVAILABLE URHO3D_VERTEX_HAS_TANGENT "
        "URHO3D_VERTEX_TANGENT_AVAILABLE URHO3D_VERTEX_HAS_TEXCOORD0 URHO3D_GEOMETRY_STATIC URHO3D_AMBIENT_PASS "
        "URHO3D_AMBIENT_FLAT URHO3D_NUM_RENDER_TARGETS=1 URHO3D_MAX_SHADOW_CASCADES=4 URHO3D_CLUSTERED_LIGHTS";
    const ea::string materialDefines[] = {
        "PBR NORMALMAP ENVCUBEMAP URHO3D_PHYSICAL_MATERIAL",
        "URHO3D_SPECULAR=1",
        "VOLUMETRIC URHO3D_SPECULAR=1",
    };
    const ea::string lightDefines[] = {
        "",
        "URHO3D_LIGHT_DIRECTIONAL URHO3D_HAS_SHADOW URHO3D_SHADOW_PCF_SIZE=3",
    };
    const ea::string shadowDefines[] = {"", "URHO3D_CLUSTERED_SHADOWS", "URHO3D_CLUSTERED_SHADOWS URHO3D_XR",
        "URHO3D_CLUSTERED_SHADOWS URHO3D_CLUSTERED_DECALS", "URHO3D_CLUSTERED_SHADOWS URHO3D_CLUSTERED_DECALS NODECALS"};
    const ea::pair<TargetShaderLanguage, ea::string> targets[] = {
        {TargetShaderLanguage::GLSL_ES_3_0, "URHO3D_GLES3"},
        {TargetShaderLanguage::GLSL_4_1, "URHO3D_OPENGL"},
        {TargetShaderLanguage::HLSL_5_0, "URHO3D_D3D11"},
    };

    for (const ea::string& shadow : shadowDefines)
    {
        for (const ea::string& material : materialDefines)
        {
            for (const ea::string& light : lightDefines)
            {
                for (const auto& [language, backendDefine] : targets)
                {
                    for (const ShaderType shaderType : {VS, PS})
                    {
                        // Prepend the defines as ShaderVariation does.
                        const ea::string defines = Format("{} {} {} {} {} {}",
                            shaderType == VS ? "COMPILEVS" : "COMPILEPS", backendDefine, commonDefines, material, light,
                            shadow);
                        ea::string source;
                        for (const ea::string& define : defines.split(' '))
                            source += "#define " + define.replaced('=', ' ') + " \n";
                        source += shaderCode;
                        INFO(defines.c_str());

                        SpirVShader spirv;
                        ParseUniversalShader(spirv, shaderType, source, {}, language);
                        INFO(spirv.compilerOutput_.c_str());
                        REQUIRE(spirv);

                        TargetShader target;
                        TranslateSpirVShader(target, spirv, language);
                        INFO(target.compilerOutput_.c_str());
                        REQUIRE(target);
                        REQUIRE(target.compilerOutput_.empty());

                        if (shaderType != PS)
                            continue;

                        const ea::string& output = target.sourceCode_;
                        INFO(output.c_str());
                        const bool hasDecals = shadow.contains("DECALS") && !shadow.contains("NODECALS");
                        CHECK(output.contains("sClusterDecalTextures") == hasDecals);
                        if (language == TargetShaderLanguage::GLSL_ES_3_0)
                        {
                            CHECK(output.contains("#version 300 es"));
                            CHECK(output.contains("uniform highp sampler2D sClusterLights"));
                            CHECK(output.contains("uniform highp sampler2D sClusterIndices"));
                            CHECK(output.contains("texelFetch"));
                            CHECK(output.contains("sampler2DArray sClusterLightTextures"));
                            CHECK(output.contains("textureGrad"));
                            CHECK_FALSE(output.contains("image2D"));
                            // OpenGL ES guarantees only 16 samplers
                            const auto lines = output.split('\n');
                            CHECK(ea::count_if(lines.begin(), lines.end(), [](const ea::string& line)
                            {
                                return line.starts_with("uniform") && line.contains("sampler");
                            }) <= 16);
                            CHECK_FALSE(output.contains("usampler"));
                            CHECK_FALSE(output.contains(" buffer "));
                            if (!shadow.empty())
                            {
                                CHECK(output.contains("sampler2DShadow sClusterShadowMap"));
                                CHECK(output.contains("textureLod"));
                            }
                        }
                        else if (language == TargetShaderLanguage::HLSL_5_0)
                        {
                            CHECK(output.contains("sClusterLights"));
                            CHECK(output.contains("SampleGrad"));
                            if (!shadow.empty())
                                CHECK(output.contains("SampleCmpLevelZero"));
                        }
                    }
                }
            }
        }
    }
}

#endif
