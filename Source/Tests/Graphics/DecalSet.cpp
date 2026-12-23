// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/DecalSet.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Scene/Node.h>

namespace
{

/// Skinned decal data with one vertex per decal. Each decal uses one bone.
ea::vector<unsigned char> MakeDecalData(const ea::vector<unsigned char>& blendIndices, const StringVector& boneNames)
{
    VectorBuffer data;
    data.WriteBool(true);
    data.WriteVLE(blendIndices.size());
    for (unsigned char blendIndex : blendIndices)
    {
        data.WriteFloat(0.0f); // timer
        data.WriteFloat(0.0f); // time to live
        data.WriteVLE(1);
        data.WriteVLE(0);
        data.WriteVector3(Vector3::ZERO);
        data.WriteVector3(Vector3::UP);
        data.WriteVector2(Vector2::ZERO);
        data.WriteVector4(Vector4::ZERO);
        for (float weight : {1.0f, 0.0f, 0.0f, 0.0f})
            data.WriteFloat(weight);
        for (unsigned char index : {blendIndex, {}, {}, {}})
            data.WriteUByte(index);
    }

    data.WriteVLE(boneNames.size());
    for (const ea::string& name : boneNames)
    {
        data.WriteString(name);
        data.WriteUByte(0);
        data.Write(Matrix3x4::IDENTITY.Data(), sizeof(Matrix3x4));
    }
    return data.GetBuffer();
}

} // namespace

TEST_CASE("DecalSet removes the bones of a removed skinned decal")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto decalSet = node->CreateComponent<DecalSet>();

    decalSet->SetAttribute("Decals", MakeDecalData({0, 1}, {"First", "Second"}));
    decalSet->RemoveDecals(1);

    CHECK(decalSet->GetAttribute("Decals").GetBuffer() == MakeDecalData({0}, {"Second"}));
}
