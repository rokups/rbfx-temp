// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Graphics.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/UI/Font.h>
#include <Urho3D/UI/FontFace.h>

namespace Tests
{

/// Fonts load only if a Graphics subsystem exists. A headless context has none, so add one for the test.
struct ScopedGraphics
{
    explicit ScopedGraphics(Context* context)
        : context_(context)
    {
        context_->RegisterSubsystem(new Graphics(context_));
    }
    ~ScopedGraphics() { context_->RemoveSubsystem<Graphics>(); }

    Context* context_{};
};

/// Return a new font that is not in the resource cache.
inline SharedPtr<Font> LoadFont(Context* context, const ea::string& name)
{
    return context->GetSubsystem<ResourceCache>()->GetTempResource<Font>(name);
}

/// Load a font from memory.
inline SharedPtr<Font> LoadFontData(Context* context, const ea::string& name, const void* data, unsigned size)
{
    auto font = MakeShared<Font>(context);
    font->SetName(name);
    MemoryBuffer buffer(data, size);
    REQUIRE(font->Load(buffer));
    return font;
}

} // namespace Tests
