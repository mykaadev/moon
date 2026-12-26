#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "EditorFramework/EditorSettings/Types/FContentBrowserSettings.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"

#include <doctest/doctest.h>

// Files that the editor wrote when each tool registered its own settings
static constexpr FStringView OldFile = "# Settings of the User layer. Each table is an area: [r] VSync = false sets r.VSync\n"
                                       "\n[editor.ContentBrowser]\nDetailsWidth = 312.0\nFoldersWidth = 204.0\nTiles = \"Large\"\n"
                                       "\n[editor]\nFlySpeed = 2500.0\nViewportPanes = 4\nViewportShown = \"Grid,Bounds\"\n";
static constexpr FStringView OldBuildFile = "# Settings of the User layer. Each table is an area: [r] VSync = false sets r.VSync\n"
                                            "\n[editor]\nBuildConfiguration = \"Shipping\"\n";

// Loads a user's file of the text Text into Settings before the editor's settings register, and gives the text they save
static FString LoadAndSave(MSettingRegistry& Settings, FStringView Text)
{
    const FString File = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EditorSettings-{}.ini", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, Text).IsOk());
    REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
    Settings.Register<FEditorSettings>();
    Settings.Register<FContentBrowserSettings>();
    REQUIRE(Settings.SaveFile(ESettingLayer::User).IsOk());
    const TResult<FString> Saved = LFileSystemLibrary::ReadTextFile(File);
    REQUIRE(LFileSystemLibrary::DeleteFile(File).IsOk());
    REQUIRE(Saved.IsOk());
    return *Saved;
}

TEST_CASE("The editor's settings read a user's file from before they were structs, and write it the same")
{
    MSettingRegistry Settings;
    CHECK(LoadAndSave(Settings, OldFile) == OldFile);
    const FEditorSettings& Editor = Settings.GetSettings<FEditorSettings>();
    CHECK(Editor.FlySpeed == 2500.0f);
    CHECK(Editor.ViewportPanes == 4);
    CHECK(Editor.ViewportShown == "Grid,Bounds");
    const FContentBrowserSettings& Content = Settings.GetSettings<FContentBrowserSettings>();
    CHECK(Content.DetailsWidth == 312.0f);
    CHECK(Content.FoldersWidth == 204.0f);
    CHECK(Content.Tiles == "Large");

    MSettingRegistry BuildSettings;
    CHECK(LoadAndSave(BuildSettings, OldBuildFile) == OldBuildFile);
    CHECK(BuildSettings.GetSettings<FEditorSettings>().BuildConfiguration == EBuildConfiguration::Shipping);
}

TEST_CASE("Each setting of the editor keeps its name, its default and its options, and is the person's own")
{
    MSettingRegistry Settings;
    Settings.Register<FEditorSettings>();
    Settings.Register<FContentBrowserSettings>();
    static constexpr FStringView Expected[][2] = {
        {"editor.BuildConfiguration", "Development"},
        {"editor.ContentBrowser.DetailsWidth", "270"},
        {"editor.ContentBrowser.FoldersWidth", "170"},
        {"editor.ContentBrowser.Tiles", "Medium"},
        {"editor.FlySpeed", "1000"},
        {"editor.ViewportPanes", "1"},
        {"editor.ViewportShown", "Grid,Sprites,Icons,CameraFrames"},
    };
    const TArray<FSettingInfo> Infos = Settings.GetSettings();
    REQUIRE(Infos.Num() == 7);
    for (int32 Index = 0; Index < Infos.Num(); ++Index)
    {
        const FSettingInfo& Info = Infos[Index];
        CHECK(Info.Name == Expected[Index][0]);
        CHECK(Info.DefaultValue == Expected[Index][1]);
        CHECK(Info.Section == "Editor");
        CHECK(Info.bPreference);
        CHECK(Info.Options == (Index == 0 ? TArray<FString>{"Debug", "Development", "Shipping"} : TArray<FString>()));
    }
}
