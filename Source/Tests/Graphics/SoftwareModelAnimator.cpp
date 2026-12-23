// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/SoftwareModelAnimator.h>
#include <Urho3D/Graphics/VertexBuffer.h>

TEST_CASE("Software skinning keeps the largest bone weights and normalizes them")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    struct Vertex
    {
        Vector3 position_;
        float weights_[4];
        unsigned char indices_[4];
    };
    const Vertex vertex{Vector3::ZERO, {0.1f, 0.4f, 0.2f, 0.3f}, {0, 1, 2, 3}};
    auto vb = MakeShared<VertexBuffer>(context);
    vb->SetShadowed(true);
    vb->SetSize(1, {{TYPE_VECTOR3, SEM_POSITION}, {TYPE_VECTOR4, SEM_BLENDWEIGHTS}, {TYPE_UBYTE4, SEM_BLENDINDICES}});
    vb->Update(&vertex);
    auto model = MakeShared<Model>(context);
    REQUIRE(model->SetVertexBuffers({vb}, {}, {}));

    auto animator = MakeShared<SoftwareModelAnimator>(context);
    animator->Initialize(model, true, 2);
    const Matrix3x4 bones[] = {
        Matrix3x4(Vector3(0, 0, 100), Quaternion::IDENTITY, 1.0f),
        Matrix3x4(Vector3(7, 0, 0), Quaternion::IDENTITY, 1.0f),
        Matrix3x4(Vector3(0, 0, 100), Quaternion::IDENTITY, 1.0f),
        Matrix3x4(Vector3(0, 7, 0), Quaternion::IDENTITY, 1.0f),
    };
    animator->ApplySkinning(bones);

    REQUIRE(animator->GetVertexBuffers()[0]);
    const auto& position = *reinterpret_cast<const Vector3*>(animator->GetVertexBuffers()[0]->GetShadowData());
    CHECK(position.Equals(Vector3(4, 3, 0)));
}
