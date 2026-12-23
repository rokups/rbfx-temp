// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/LineEdit.h>
#include <Urho3D/UI/Text.h>
#include <Urho3D/UI/UI.h>
#include <Urho3D/UI/UIEvents.h>

namespace
{

SharedPtr<LineEdit> CreateLineEdit(const ea::string& text)
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto edit = MakeShared<LineEdit>(context);
    edit->SetText(text);
    return edit;
}

void Press(LineEdit* edit, Key key, QualifierFlags qualifiers = QUAL_NONE)
{
    edit->OnKey(key, MOUSEB_NONE, qualifiers);
}

void Paste(LineEdit* edit, const ea::string& text)
{
    edit->GetSubsystem<UI>()->SetClipboardText(text);
    Press(edit, KEY_V, QUAL_CTRL);
}

} // namespace

TEST_CASE("LineEdit keeps a password when the attributes are applied")
{
    auto edit = CreateLineEdit("abc");
    edit->SetEchoCharacter('*');
    edit->ApplyAttributes();
    CHECK(edit->GetText() == "abc");

    // A layout sets the preset text and the echo character without the setters
    auto loaded = CreateLineEdit("");
    loaded->GetTextElement()->SetText("xyz");
    loaded->SetAttribute("Echo Character", static_cast<int>('*'));
    loaded->ApplyAttributes();
    CHECK(loaded->GetText() == "xyz");
    CHECK(loaded->GetTextElement()->GetText() == "***");
}

TEST_CASE("Full LineEdit accepts typing over a selection")
{
    auto edit = CreateLineEdit("abc");
    edit->SetMaxLength(3);
    edit->GetTextElement()->SetSelection(0);

    edit->OnTextInput("x");

    CHECK(edit->GetText() == "x");
}

TEST_CASE("LineEdit cut without a selection does nothing")
{
    auto edit = CreateLineEdit("abc");
    edit->SetCursorPosition(2);

    Press(edit, KEY_X, QUAL_CTRL);

    CHECK(edit->GetText() == "abc");
    CHECK(edit->GetCursorPosition() == 2);
}

TEST_CASE("LineEdit extends a select-all selection with Shift and arrows")
{
    auto edit = CreateLineEdit("abcd");
    edit->SetCursorPosition(1);
    Press(edit, KEY_RIGHT, QUAL_SHIFT);
    Press(edit, KEY_RIGHT);

    edit->OnDoubleClick({}, {}, MOUSEB_LEFT, MOUSEB_NONE, QUAL_NONE, nullptr);
    Press(edit, KEY_LEFT, QUAL_SHIFT);

    CHECK(edit->GetTextElement()->GetSelectionStart() == 0);
    CHECK(edit->GetTextElement()->GetSelectionLength() == 3);
}

TEST_CASE("LineEdit paste does not cut the old text")
{
    auto edit = CreateLineEdit("abc");
    edit->SetMaxLength(5);
    edit->SetCursorPosition(0);

    Paste(edit, "\xc3\xa4yz");
    CHECK(edit->GetText() == "\xc3\xa4yabc");
    CHECK(edit->GetCursorPosition() == 2);

    Paste(edit, "q");
    CHECK(edit->GetText() == "\xc3\xa4yabc");
    CHECK(edit->GetCursorPosition() == 2);
}

TEST_CASE("LineEdit paste removes line breaks")
{
    auto edit = CreateLineEdit("");

    Paste(edit, "a\r\nb\n");

    CHECK(edit->GetText() == "ab");
    CHECK(edit->GetCursorPosition() == 2);
}

TEST_CASE("LineEdit SetText clears the selection")
{
    auto edit = CreateLineEdit("abcdef");
    edit->GetTextElement()->SetSelection(0);

    edit->SetText("xyz");

    CHECK(edit->GetTextElement()->GetSelectionLength() == 0);
}
