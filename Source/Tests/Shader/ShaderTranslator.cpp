// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Shader/ShaderTranslator.h>

#ifdef URHO3D_SHADER_TRANSLATOR

TEST_CASE("TranslateSpirVShader reports a construct that the target does not support")
{
    static const char* source =
        "layout(local_size_x = 1) in;\n"
        "void main() {}\n";

    SpirVShader spirv;
    ParseUniversalShader(spirv, CS, source, {}, TargetShaderLanguage::GLSL_ES_3_0);
    REQUIRE(spirv);

    TargetShader target;
    TranslateSpirVShader(target, spirv, TargetShaderLanguage::GLSL_ES_3_0);
    CHECK_FALSE(target);
    CHECK_FALSE(target.compilerOutput_.empty());
}

// The uniform name parser of the shader reflection depends on this form
TEST_CASE("TranslateSpirVShader prefixes HLSL uniform names with the block id")
{
    static const char* source =
        "layout(binding = 0) uniform Object { mat4 cModel; };\n"
        "void main() { gl_Position = cModel[0]; }\n";

    SpirVShader spirv;
    ParseUniversalShader(spirv, VS, source, {}, TargetShaderLanguage::HLSL_5_0);
    REQUIRE(spirv);

    TargetShader target;
    TranslateSpirVShader(target, spirv, TargetShaderLanguage::HLSL_5_0);
    REQUIRE(target);
    const unsigned pos = target.sourceCode_.find("_cModel");
    REQUIRE(pos != ea::string::npos);
    const unsigned start = target.sourceCode_.find_last_of(' ', pos) + 1;
    CHECK(target.sourceCode_[start] == '_');
    CHECK(target.sourceCode_.substr(start + 1, pos - start - 1).find('_') == ea::string::npos);
}

#endif
