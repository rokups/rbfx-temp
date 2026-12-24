// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Engine/EngineEvents.h>
#include <Urho3D/Graphics/Graphics.h>
#include <Urho3D/IO/IOEvents.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/SystemUI/Console.h>
#include <Urho3D/SystemUI/SystemUIEvents.h>

namespace
{

/// Console needs the Graphics subsystem. No window is opened.
struct ConsoleFixture
{
    SharedPtr<Context> context_ = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    ConsoleFixture() { context_->RegisterSubsystem<Graphics>(); }
    ~ConsoleFixture() { context_->RemoveSubsystem<Graphics>(); }
};

} // namespace

TEST_CASE_METHOD(ConsoleFixture, "Console keeps the selected interpreter on refresh")
{
    auto first = MakeShared<Node>(context_);
    auto second = MakeShared<Scene>(context_);
    first->SubscribeToEvent(E_CONSOLECOMMAND, [] {});
    second->SubscribeToEvent(E_CONSOLECOMMAND, [] {});
    auto console = MakeShared<Console>(context_);

    console->SetCommandInterpreter("Scene");
    console->RefreshInterpreters();

    CHECK(console->GetCommandInterpreter() == "Scene");
}

TEST_CASE_METHOD(ConsoleFixture, "Console without interpreters returns an empty name")
{
    auto console = MakeShared<Console>(context_);
    CHECK(console->GetCommandInterpreter().empty());
}
