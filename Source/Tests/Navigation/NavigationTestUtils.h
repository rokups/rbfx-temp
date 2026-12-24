// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../CommonUtils.h"

#include <Urho3D/Navigation/Navigable.h>
#include <Urho3D/Navigation/NavigationMesh.h>
#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Scene/Scene.h>

namespace Tests
{

/// Add a static box for the navigation geometry.
inline Node* CreateNavBox(Node* parent, const Vector3& position, const Vector3& size)
{
    Node* node = parent->CreateChild("Box");
    node->SetPosition(position);
    node->CreateComponent<CollisionShape>()->SetBox(size);
    return node;
}

/// Set up a navigation mesh with small tiles (6.4 units) on a new "Mesh" node with a 20x20 floor. Do not build.
template <class T> T* CreateNavMesh(Scene* scene)
{
    Node* node = scene->CreateChild("Mesh");
    node->CreateComponent<Navigable>();
    auto* mesh = node->CreateComponent<T>();
    mesh->SetTileSize(32);
    mesh->SetCellSize(0.2f);
    mesh->SetCellHeight(0.1f);
    mesh->SetAgentRadius(0.3f);
    mesh->SetPadding(Vector3(0.0f, 4.0f, 0.0f));
    CreateNavBox(node, {0.0f, -0.1f, 0.0f}, {20.0f, 0.2f, 20.0f});
    return mesh;
}

/// Return length of the path.
inline float GetPathLength(const ea::vector<Vector3>& path)
{
    float length = 0.0f;
    for (unsigned i = 1; i < path.size(); ++i)
        length += (path[i] - path[i - 1]).Length();
    return length;
}

/// Return whether the navigation mesh has a surface below the point.
inline bool IsWalkable(NavigationMesh* mesh, const Vector3& point)
{
    const Vector3 nearest = mesh->FindNearestPoint(point, {1.5f, 1.0f, 1.5f});
    return (nearest - point).ToXZ().Length() < 0.5f;
}

} // namespace Tests
