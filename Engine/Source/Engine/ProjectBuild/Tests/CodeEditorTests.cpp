#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Libraries/LCodeEditorLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("The code editor is picked from a list, and Command names the program its command line starts")
{
    MSettingRegistry Settings;
    LCodeEditorLibrary::Register(Settings);
    CHECK(Settings.Find<FString>(LCodeEditorLibrary::EditorSetting).Get() == LCodeEditorLibrary::Automatic);
    CHECK(Settings.SetValue(LCodeEditorLibrary::EditorSetting, "rider", ESettingLayer::Console).IsOk());
    CHECK(LCodeEditorLibrary::GetName(Settings) == "Rider");
    CHECK(Settings.SetValue(LCodeEditorLibrary::EditorSetting, "Notepad", ESettingLayer::Console).IsError());

    REQUIRE(Settings.SetValue(LCodeEditorLibrary::EditorSetting, "Command", ESettingLayer::Console).IsOk());
    REQUIRE(Settings.SetValue(LCodeEditorLibrary::CommandSetting, "\"C:/My Tools/edit.exe\" -n{Line} {File}", ESettingLayer::Console).IsOk());
    CHECK(LCodeEditorLibrary::GetName(Settings) == "edit.exe");
    const TArray<FString> Words = LCodeEditorLibrary::GetWords("\"C:/My Tools/edit.exe\" -n{Line}  {File}");
    REQUIRE(Words.Num() == 3);
    CHECK(Words[0] == "C:/My Tools/edit.exe");
    CHECK(Words[2] == "{File}");
}
