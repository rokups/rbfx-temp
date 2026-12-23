// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/CustomGeometry.h>
#include <Urho3D/Graphics/OcclusionBuffer.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("CustomGeometry rejects out of bounds geometry index")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto geometry = MakeShared<CustomGeometry>(context);

    geometry->BeginGeometry(1, TRIANGLE_LIST);
    geometry->DefineGeometry(1, TRIANGLE_LIST, 3, false, false, false, false);
    CHECK(geometry->GetNumGeometries() == 1);
    CHECK(geometry->GetNumVertices(0) == 0);

    geometry->Clear();
    geometry->DefineVertex(Vector3::ONE);
    geometry->DefineNormal(Vector3::ONE);
    geometry->DefineColor(Color::WHITE);
    geometry->DefineTexCoord(Vector2::ONE);
    geometry->DefineTangent(Vector4::ONE);
    CHECK(geometry->GetNumGeometries() == 0);
}

TEST_CASE("CustomGeometry occludes only with triangle lists")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();
    auto geometry = scene->CreateChild()->CreateComponent<CustomGeometry>();

    for (const PrimitiveType type : {TRIANGLE_LIST, TRIANGLE_STRIP})
    {
        geometry->BeginGeometry(0, type);
        for (unsigned i = 0; i < 6; ++i)
            geometry->DefineVertex(Vector3::ONE * i);
        geometry->Commit();

        auto buffer = MakeShared<OcclusionBuffer>(context);
        REQUIRE(buffer->SetSize(256, 128, false));
        buffer->SetView(camera);
        geometry->DrawOcclusion(buffer);

        CHECK(buffer->GetNumTriangles() == (type == TRIANGLE_LIST ? 2 : 0));
    }
}
