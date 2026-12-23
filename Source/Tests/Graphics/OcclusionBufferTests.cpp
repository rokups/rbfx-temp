// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/OcclusionBuffer.h>
#include <Urho3D/Math/RandomEngine.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("OcclusionBuffer hides only boxes behind occluders")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild("Camera")->CreateComponent<Camera>();
    camera->SetNearClip(1.0f);
    camera->SetFarClip(4000.0f);
    camera->SetAspectRatio(1.6f);

    auto buffer = MakeShared<OcclusionBuffer>(context);
    REQUIRE(buffer->SetSize(1024, 640));
    buffer->SetView(camera);
    buffer->SetMaxTriangles(1000);

    const auto draw = [&](const ea::vector<Vector3>& points)
    {
        buffer->Clear();
        buffer->SetCullMode(CULL_NONE);
        buffer->AddTriangles(Matrix3x4::IDENTITY, points.data(), sizeof(Vector3), 0, points.size());
        buffer->DrawTriangles();
    };

    // A box in front of a triangle is visible, also at a grazing angle and in front of a sliver.
    RandomEngine random(1);
    unsigned hidden = 0;
    for (unsigned i = 0; i < 20000; ++i)
    {
        const float distance = random.GetFloat(20.0f, 600.0f);
        const float size = random.GetFloat(1.0f, 200.0f);
        const Vector3 center{random.GetFloat(-0.4f, 0.4f) * distance, random.GetFloat(-0.3f, 0.3f) * distance, distance};
        ea::vector<Vector3> points;
        for (unsigned j = 0; j < 3; ++j)
            points.push_back(center + random.GetDirectionVector3() * size);

        // The box center is on the ray to a point of the triangle, in front of the triangle plane.
        const Vector3 target = (points[0] + points[1] + points[2]) / 3.0f;
        Vector3 normal = (points[1] - points[0]).CrossProduct(points[2] - points[0]).Normalized();
        if (normal.DotProduct(target) > 0.0f)
            normal = -normal;
        const BoundingBox box{target + normal - Vector3::ONE * 0.4f, target + normal + Vector3::ONE * 0.4f};

        draw(points);
        // A box outside of the screen can be hidden, because frustum culling removes it
        const Vector2 screenPosition = camera->WorldToScreenPoint(target + normal);
        if (Rect(Vector2::ZERO, Vector2::ONE).IsInside(screenPosition) == INSIDE)
            hidden += !buffer->IsVisible(box);
    }
    CHECK(hidden == 0);

    // A wall still hides a box behind it.
    draw({{-50, -50, 100}, {-50, 50, 100}, {50, 50, 100}, {-50, -50, 100}, {50, 50, 100}, {50, -50, 100}});
    CHECK_FALSE(buffer->IsVisible(BoundingBox(Vector3(-5, -5, 102), Vector3(5, 5, 110))));
    CHECK(buffer->IsVisible(BoundingBox(Vector3(-5, -5, 90), Vector3(5, 5, 98))));
}

TEST_CASE("OcclusionBuffer hides no box with a free pixel")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto camera = scene->CreateChild("Camera")->CreateComponent<Camera>();
    camera->SetFarClip(1000.0f);
    camera->SetAspectRatio(1.6f);
    camera->SetOrthographic(GENERATE(false, true));
    camera->SetOrthoSize(100.0f);

    const int width = GENERATE(16, 256, 512);
    auto buffer = MakeShared<OcclusionBuffer>(context);
    REQUIRE(buffer->SetSize(width, width * 10 / 16));
    buffer->SetView(camera);
    buffer->SetMaxTriangles(1000);

    RandomEngine random(1);
    unsigned hidden = 0, wronglyHidden = 0, free = 0;
    for (const unsigned numTriangles : {1, 3, 10, 30, 100})
    {
        for (unsigned repeat = 0; repeat < 10; ++repeat)
        {
            ea::vector<Vector3> points;
            for (unsigned i = 0; i < numTriangles; ++i)
            {
                const Vector3 center{random.GetFloat(-60.0f, 60.0f), random.GetFloat(-40.0f, 40.0f), random.GetFloat(10.0f, 200.0f)};
                const float size = random.GetFloat(5.0f, 100.0f);
                for (unsigned j = 0; j < 3; ++j)
                    points.push_back(center + random.GetDirectionVector3() * size);
            }

            buffer->Clear();
            buffer->SetCullMode(CULL_NONE);
            for (unsigned i = 0; i < numTriangles; ++i)
            {
                buffer->AddTriangles(Matrix3x4::IDENTITY, points.data(), sizeof(Vector3), i * 3, 3);
                buffer->DrawTriangles();
            }

            for (unsigned i = 0; i < 1000; ++i)
            {
                const Vector3 center{random.GetFloat(-80.0f, 80.0f), random.GetFloat(-60.0f, 60.0f), random.GetFloat(5.0f, 400.0f)};
                const float halfSize = random.GetFloat(0.1f, 4.0f);
                const BoundingBox box{center - Vector3::ONE * halfSize, center + Vector3::ONE * halfSize};
                const Vector2 position = camera->WorldToScreenPoint(center);
                if (Rect(Vector2::ZERO, Vector2::ONE).IsInside(position) == OUTSIDE)
                    continue;

                // Exact test: a triangle hides the pixel if it covers the pixel center in front of the box
                const Vector2 bufferSize(buffer->GetWidth(), buffer->GetHeight());
                const Vector2 pixel = VectorFloor(position * bufferSize) + Vector2::ONE * 0.5f;
                const Ray ray = camera->GetScreenRay(pixel.x_ / bufferSize.x_, pixel.y_ / bufferSize.y_);
                bool isFree = true;
                for (unsigned j = 0; j < points.size(); j += 3)
                {
                    // The ray hits only one side of a triangle
                    const float distance = Min(ray.HitDistance(points[j], points[j + 1], points[j + 2]),
                        ray.HitDistance(points[j], points[j + 2], points[j + 1]));
                    if (distance < M_LARGE_VALUE && (ray.origin_ + ray.direction_ * distance).z_ < box.min_.z_)
                        isFree = false;
                }

                const bool isVisible = buffer->IsVisible(box);
                free += isFree;
                hidden += !isVisible;
                wronglyHidden += isFree && !isVisible;
            }
        }
    }
    CHECK(wronglyHidden == 0);
    CHECK(free > 1000);
    CHECK(hidden > (width == 16 ? 100 : 1000));
}
