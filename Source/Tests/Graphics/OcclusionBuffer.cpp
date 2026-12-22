// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/OcclusionBuffer.h>
#include <Urho3D/Scene/Scene.h>

#include <EASTL/optional.h>

TEST_CASE("OcclusionBuffer hides a box behind an occluder")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();

    const Vector3 quad[] = {
        {-2.0f, -2.0f, 10.0f}, {-2.0f, 2.0f, 10.0f}, {2.0f, 2.0f, 10.0f},
        {-2.0f, -2.0f, 10.0f}, {2.0f, 2.0f, 10.0f}, {2.0f, -2.0f, 10.0f},
    };

    // The threaded buffer also covers the merge of the thread buffers
    const bool threaded = GENERATE(false, true);
    OcclusionBuffer buffer(context);
    REQUIRE(buffer.SetSize(256, 256, threaded));
    buffer.SetView(camera);
    buffer.SetCullMode(CULL_NONE);
    buffer.Clear();
    buffer.AddTriangles(Matrix3x4::IDENTITY, quad, sizeof(Vector3), 0, 6);
    buffer.DrawTriangles();

    // Without the depth hierarchy, IsVisible() scans the pixels
    if (GENERATE(false, true))
        buffer.BuildDepthHierarchy();

    const auto isVisible = [&](const Vector3& center, float halfSize)
    {
        return buffer.IsVisible(BoundingBox(center - Vector3::ONE * halfSize, center + Vector3::ONE * halfSize));
    };

    // Small and large boxes give narrow and wide pixel rects
    for (const float halfSize : {0.01f, 0.5f})
    {
        CHECK_FALSE(isVisible({0.0f, 0.0f, 20.0f}, halfSize));
        CHECK(isVisible({6.0f, 0.0f, 20.0f}, halfSize));
        CHECK(isVisible({0.0f, 0.0f, 5.0f}, halfSize));
    }
}

TEST_CASE("OcclusionBuffer writes a linear depth ramp for a tilted triangle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();

    const Vector3 triangle[] = {{-3.0f, -2.0f, 8.0f}, {-2.0f, 3.0f, 9.0f}, {3.0f, 0.0f, 12.0f}};

    OcclusionBuffer buffer(context);
    REQUIRE(buffer.SetSize(256, 256, false));
    buffer.SetView(camera);
    buffer.SetCullMode(CULL_NONE);
    buffer.Clear();
    const int emptyDepth = buffer.GetBuffer()[0];
    buffer.AddTriangles(Matrix3x4::IDENTITY, triangle, sizeof(Vector3), 0, 3);
    buffer.DrawTriangles();

    // The depth step between two pixels is the same integer in the full triangle
    ea::optional<int> step;
    unsigned numSteps = 0;
    unsigned numWrongSteps = 0;
    for (int y = 0; y < buffer.GetHeight(); ++y)
    {
        const int* row = buffer.GetBuffer() + y * buffer.GetWidth();
        for (int x = 1; x < buffer.GetWidth(); ++x)
        {
            if (row[x - 1] == emptyDepth || row[x] == emptyDepth)
                continue;
            if (!step)
                step = row[x] - row[x - 1];
            ++numSteps;
            numWrongSteps += row[x] - row[x - 1] != *step;
        }
    }

    CHECK(numSteps > 1000);
    CHECK(step.value_or(0) != 0);
    CHECK(numWrongSteps == 0);
}
