// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/GlobalIllumination.h>
#include <Urho3D/Graphics/LightProbeGroup.h>
#include <Urho3D/IO/ArchiveSerialization.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Math/TetrahedralMesh.h>
#include <Urho3D/Resource/BinaryFile.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Translated light probe mesh samples the same values outside of the hull")
{
    const ea::vector<Vector3> positions{
        {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};

    TetrahedralMesh mesh;
    mesh.Define(positions);

    const Vector3 offset{10.0f, -20.0f, 30.0f};
    TetrahedralMesh movedMesh = mesh;
    movedMesh.Translate(offset);

    for (const Vector3& position : {Vector3{2.0f, 0.2f, 0.3f}, Vector3{-1.0f, -0.5f, 0.1f}, Vector3{0.2f, 3.0f, 0.4f}})
    {
        unsigned hint{};
        unsigned movedHint{};
        const Vector4 expected = mesh.GetInterpolationFactors(position, hint);
        const Vector4 actual = movedMesh.GetInterpolationFactors(position + offset, movedHint);
        CHECK(movedHint == hint);
        CHECK(actual.Equals(expected, 0.001f));
    }
}

TEST_CASE("Compiled light probe file does not contain the world origin offset")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fileSystem = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fileSystem->GetTemporaryDir() + "rbfx_test_light_probes.bin";
    auto file = MakeShared<BinaryFile>(context);
    REQUIRE(file->SaveFile(FileIdentifier::FromUri(fileName)));

    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateChild()->CreateComponent<LightProbeGroup>();
    group->SetLightProbes({LightProbe{Vector3{1.0f, 2.0f, 3.0f}}});

    auto globalIllumination = scene->CreateComponent<GlobalIllumination>();
    globalIllumination->SetFileRef({BinaryFile::GetTypeStatic(), fileName});
    globalIllumination->SetOffset({100.0f, 0.0f, 0.0f});
    globalIllumination->CompileLightProbes();

    TetrahedralMesh mesh;
    REQUIRE(file->LoadFile(FileIdentifier::FromUri(fileName)));
    REQUIRE(file->LoadObjectCallback(
        [&](Archive& archive)
    {
        const ArchiveBlock block = archive.OpenUnorderedBlock("lightProbes");
        archive.SerializeVersion(2);
        SerializeValue(archive, "mesh", mesh);
    }));
    fileSystem->Delete(fileName);

    CHECK(ea::find(mesh.vertices_.begin(), mesh.vertices_.end(), Vector3{-99.0f, 2.0f, 3.0f}) != mesh.vertices_.end());
}
