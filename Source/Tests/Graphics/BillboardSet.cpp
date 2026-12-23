// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/BillboardSet.h>
#include <Urho3D/Scene/Node.h>

TEST_CASE("BillboardSet ignores a truncated billboard record")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto billboardSet = node->CreateComponent<BillboardSet>();

    // Two billboards are declared, but the second record stops after the position
    const VariantVector value{2, Vector3::ONE, Vector2::ONE, Vector4::ONE, Color::RED, 1.0f, Vector3::UP, true, Vector3::ONE};
    billboardSet->SetAttribute("Billboards", value);

    REQUIRE(billboardSet->GetNumBillboards() == 2);
    CHECK(billboardSet->GetBillboard(0)->enabled_);
    CHECK(billboardSet->GetBillboard(1)->position_ == Vector3::ZERO);
}
