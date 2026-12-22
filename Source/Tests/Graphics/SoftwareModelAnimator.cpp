// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/ModelView.h>
#include <Urho3D/Graphics/SoftwareModelAnimator.h>
#include <Urho3D/Graphics/VertexBuffer.h>

TEST_CASE("Software skinning transforms only position, normal and tangent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);

    // The first quad blends the bones 1 and 2, the second quad uses only the bone 2
    auto& vertices = modelView->GetGeometries()[0].lods_[0].vertices_;
    for (unsigned i = 0; i < vertices.size() / 2; ++i)
    {
        vertices[i].blendIndices_ = {1.0f, 2.0f, 0.0f, 0.0f};
        vertices[i].blendWeights_ = {0.6f, 0.4f, 0.0f, 0.0f};
    }
    auto model = modelView->ExportModel();

    auto animator = MakeShared<SoftwareModelAnimator>(context);
    animator->Initialize(model, true, SoftwareModelAnimator::MaxBones);

    const ea::array<Matrix3x4, 3> transforms{Matrix3x4::IDENTITY,
        Matrix3x4{Vector3{1.0f, 2.0f, 3.0f}, Quaternion{30.0f, 45.0f, 60.0f}, 2.0f},
        Matrix3x4{Vector3{-1.0f, 0.5f, 0.0f}, Quaternion{-20.0f, Vector3::RIGHT}, 1.0f}};
    animator->ResetAnimation();
    animator->ApplySkinning(transforms);

    VertexBuffer* source = model->GetVertexBuffers()[0];
    VertexBuffer* result = animator->GetVertexBuffers()[0];
    const unsigned numVertices = source->GetVertexCount();
    const auto sourceData = source->GetUnpackedData();
    const auto resultData = result->GetUnpackedData();
    const auto& sourceElements = source->GetElements();
    const auto& resultElements = result->GetElements();

    for (unsigned i = 0; i < numVertices; ++i)
    {
        const Matrix3x4 transform =
            i < numVertices / 2 ? transforms[1] * 0.6f + transforms[2] * 0.4f : transforms[2];
        for (unsigned j = 0; j < resultElements.size(); ++j)
        {
            const VertexElement& element = resultElements[j];
            const unsigned sourceIndex = ea::find_if(sourceElements.begin(), sourceElements.end(),
                [&](const VertexElement& other) { return other.semantic_ == element.semantic_; }) - sourceElements.begin();
            const Vector4& in = sourceData[i * sourceElements.size() + sourceIndex];
            const Vector4& out = resultData[i * resultElements.size() + j];

            Vector3 expected = in.ToVector3();
            if (element.semantic_ == SEM_POSITION)
                expected = transform * expected;
            else if (element.semantic_ == SEM_NORMAL || element.semantic_ == SEM_TANGENT)
                expected = transform * Vector4{expected, 0.0f};

            CHECK(out.ToVector3().Equals(expected, 0.001f));
            CHECK(out.w_ == in.w_);
        }
    }
}
