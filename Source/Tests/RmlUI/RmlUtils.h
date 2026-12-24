// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../CommonUtils.h"

#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/IO/VirtualFileSystem.h>

namespace Tests
{

/// RML files in memory for the lifetime of a test. Names have the "rmltest://" scheme.
struct ScopedRmlFiles
{
    explicit ScopedRmlFiles(Context* context)
        : context_(context)
        , files_(MakeShared<MountedExternalMemory>(context, "rmltest"))
    {
        files_->LinkMemory("test.rml", "<rml><head><style>body { display: block; width: 50px; height: 50px; }"
            "</style></head><body></body></rml>");
        files_->LinkMemory("moved.rml", "<rml><head><style>body { display: block; position: absolute; left: 100px;"
            "top: 100px; width: 50px; height: 50px; }</style></head><body></body></rml>");
        context->GetSubsystem<VirtualFileSystem>()->Mount(files_);
    }
    ~ScopedRmlFiles() { context_->GetSubsystem<VirtualFileSystem>()->Unmount(files_); }

    Context* context_{};
    SharedPtr<MountedExternalMemory> files_;
};

} // namespace Tests
