// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/WorkQueue.h>
#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/OcclusionBuffer.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Occlusion buffer counts each triangle one time")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();

    const Vector3 quad[] = {{-2.0f, -2.0f, 5.0f}, {-2.0f, 2.0f, 5.0f}, {0.0f, 2.0f, 5.0f}, //
        {-2.0f, -2.0f, 5.0f}, {0.0f, 2.0f, 5.0f}, {0.0f, -2.0f, 5.0f}};

    for (const bool threaded : {false, true})
    {
        auto buffer = MakeShared<OcclusionBuffer>(context);
        REQUIRE(buffer->SetSize(256, 128, threaded));
        buffer->SetView(camera);
        buffer->Clear();

        buffer->AddTriangles(Matrix3x4::IDENTITY, quad, sizeof(Vector3), 0, 6);
        buffer->DrawTriangles();
        buffer->BuildDepthHierarchy();

        CHECK(buffer->GetNumTriangles() == 2);
        CHECK_FALSE(buffer->IsVisible({Vector3(-2.5f, -0.5f, 10.0f), Vector3(-1.5f, 0.5f, 11.0f)}));
        CHECK(buffer->IsVisible({Vector3(1.5f, -0.5f, 10.0f), Vector3(2.5f, 0.5f, 11.0f)}));
    }
}

TEST_CASE("Occlusion batch keeps its cull mode")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();

    const Vector3 quad[] = {{-2.0f, -2.0f, 5.0f}, {-2.0f, 2.0f, 5.0f}, {0.0f, 2.0f, 5.0f}, //
        {-2.0f, -2.0f, 5.0f}, {0.0f, 2.0f, 5.0f}, {0.0f, -2.0f, 5.0f}};

    for (const bool threaded : {false, true})
    {
        auto buffer = MakeShared<OcclusionBuffer>(context);
        REQUIRE(buffer->SetSize(256, 128, threaded));
        buffer->SetView(camera);
        buffer->Clear();

        // The same quad is a front face for the first batch and a back face for the second one
        buffer->SetCullMode(CULL_CCW);
        buffer->AddTriangles(Matrix3x4::IDENTITY, quad, sizeof(Vector3), 0, 6);
        buffer->SetCullMode(CULL_CW);
        buffer->AddTriangles(Matrix3x4(Vector3(2.0f, 0.0f, 0.0f), Quaternion::IDENTITY, 1.0f), quad, sizeof(Vector3), 0, 6);
        buffer->DrawTriangles();
        buffer->BuildDepthHierarchy();

        CHECK_FALSE(buffer->IsVisible({Vector3(-2.5f, -0.5f, 10.0f), Vector3(-1.5f, 0.5f, 11.0f)}));
        CHECK(buffer->IsVisible({Vector3(1.5f, -0.5f, 10.0f), Vector3(2.5f, 0.5f, 11.0f)}));
    }
}

TEST_CASE("Occlusion buffer applies the threaded setting at the same size")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto buffer = MakeShared<OcclusionBuffer>(context);
    const bool multithreaded = context->GetSubsystem<WorkQueue>()->IsMultithreaded();

    for (const bool threaded : {false, true, false})
    {
        REQUIRE(buffer->SetSize(256, 128, threaded));
        CHECK(buffer->IsThreaded() == (threaded && multithreaded));
    }
}
