// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../Project/Project.h"

#include <Urho3D/Utility/AssetTransformer.h>

#include <regex>

namespace Urho3D
{

void Assets_CompressTextureTransformer(Context* context, Project* project);

/// Asset transformer that compresses textures into KTX2 files with basis_universal.
/// The output has the resource name of the source with the ".ktx2" extension.
class CompressTextureTransformer : public AssetTransformer
{
    URHO3D_OBJECT(CompressTextureTransformer, AssetTransformer);

public:
    enum class Codec
    {
        UASTC,
        ETC1S,
    };

    explicit CompressTextureTransformer(Context* context);

    static void RegisterObject(Context* context);

    bool IsApplicable(const AssetTransformerInput& input) override;
    bool Execute(const AssetTransformerInput& input, AssetTransformerOutput& output,
        const AssetTransformerVector& transformers) override;
    bool IsSingleInstanced() override { return false; }
    bool IsExecutedOnOutput() override { return true; }

private:
    void MarkRegexesDirty();
    void EnsureInitialized();
    /// Return the sibling file with the same stem that makes the compression unnecessary or ambiguous, or empty.
    ea::string FindSibling(const AssetTransformerInput& input, const ea::string& outputFileName) const;

private:
    StringVector fileNamePatterns_;
    ea::vector<std::regex> fileNamePatternsRegex_;
    Codec codec_{Codec::UASTC};
    bool sRGB_{true};
};

} // namespace Urho3D
