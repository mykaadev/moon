#include "Platform/Library/FCodeEditor.h"
#include "Settings/MSettings.h"

#include <doctest/doctest.h>

TEST_CASE("The code editor is picked from a list, and Command names the program its command line starts")
{
    MSettings Settings;
    FCodeEditor::Register(Settings);
    CHECK(Settings.Find<FString>(FCodeEditor::EditorSetting).Get() == FCodeEditor::Automatic);
    CHECK(Settings.SetValue(FCodeEditor::EditorSetting, "rider", ESettingLayer::Console).IsOk());
    CHECK(FCodeEditor::GetName(Settings) == "Rider");
    CHECK(Settings.SetValue(FCodeEditor::EditorSetting, "Notepad", ESettingLayer::Console).IsError());

    REQUIRE(Settings.SetValue(FCodeEditor::EditorSetting, "Command", ESettingLayer::Console).IsOk());
    REQUIRE(Settings.SetValue(FCodeEditor::CommandSetting, "\"C:/My Tools/edit.exe\" -n{Line} {File}", ESettingLayer::Console).IsOk());
    CHECK(FCodeEditor::GetName(Settings) == "edit.exe");
    const TArray<FString> Words = FCodeEditor::GetWords("\"C:/My Tools/edit.exe\" -n{Line}  {File}");
    REQUIRE(Words.Num() == 3);
    CHECK(Words[0] == "C:/My Tools/edit.exe");
    CHECK(Words[2] == "{File}");
}
