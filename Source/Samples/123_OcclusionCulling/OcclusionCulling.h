// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Sample.h"

namespace Urho3D
{

class Text;

}

/// Software occlusion culling in a dense city.
/// The view in the corner shows the same scene from above, but it is culled by the main camera:
/// it has only the buildings that the main view renders.
class OcclusionCulling : public Sample
{
    URHO3D_OBJECT(OcclusionCulling, Sample);

public:
    explicit OcclusionCulling(Context* context);

    void Start() override;

private:
    void CreateScene();
    void CreateStatisticsText();
    void SetupViewports();
    void Update(float timeStep) override;

    SharedPtr<Node> topCameraNode_;
    SharedPtr<Text> statisticsText_;
    float elapsedTime_{};
    unsigned numFrames_{};
    unsigned numObjects_{};
};
