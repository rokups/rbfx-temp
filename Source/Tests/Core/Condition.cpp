// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Condition.h>
#include <Urho3D/Core/EnumIterator.h>

TEST_CASE("Condition keeps a signal that comes before the wait")
{
    Condition condition;
    condition.Set();
    condition.Wait(); // Hangs if the signal is lost.
    SUCCEED();
}

TEST_CASE("Enum range excludes the end value")
{
    enum class Color { Red, Green, Blue, Count };

    ea::vector<Color> values;
    for (Color value : MakeEnumRange<Color>())
        values.push_back(value);
    CHECK(values == ea::vector<Color>{Color::Red, Color::Green, Color::Blue});

    values.clear();
    for (Color value : MakeEnumRange(Color::Green, Color::Blue))
        values.push_back(value);
    CHECK(values == ea::vector<Color>{Color::Green});
}
