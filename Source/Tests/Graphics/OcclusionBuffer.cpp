// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/OcclusionBuffer.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("OcclusionBuffer hides a box behind an occluder")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild()->CreateComponent<Camera>();

    const Vector3 quad[] = {
        {-2.0f, -2.0f, 10.0f}, {-2.0f, 2.0f, 10.0f}, {2.0f, 2.0f, 10.0f},
        {-2.0f, -2.0f, 10.0f}, {2.0f, 2.0f, 10.0f}, {2.0f, -2.0f, 10.0f},
    };

    OcclusionBuffer buffer(context);
    REQUIRE(buffer.SetSize(256, 256));
    buffer.SetView(camera);
    buffer.SetCullMode(CULL_NONE);
    buffer.Clear();
    buffer.AddTriangles(Matrix3x4::IDENTITY, quad, sizeof(Vector3), 0, 6);
    buffer.DrawTriangles();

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
